#include "video/screen_watch.hpp"

#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "device/soc.hpp"
#include "input/attention.hpp"
#include "notify/gostd.hpp"
#include "notify/notify.hpp"
#include "system/computer_log.hpp"
#include "video/hdmi.hpp"
#include "video/recorder.hpp"
#include "video/screen_text.hpp"
#include "video/screen_watch_core.hpp"
#include "video/videogate.hpp"
#include "video/vision.hpp"

#include <format>
#include <sys/stat.h>

namespace nkos::video::screen_watch {

namespace {

using namespace std::chrono_literals;

const std::string helper = std::string(soc::chip.vision.root) + "/bin/nanokvm-screen";
const std::string model = std::string(soc::chip.vision.root) + "/models/" + soc::chip.vision.screen_model.c_str();

constexpr auto planes_limit = 5s;
constexpr auto classify_limit = 20s;

bool exists(const std::string &path)
{
	struct stat st{};
	return ::stat(path.c_str(), &st) == 0;
}

struct Picture {
	Planes planes;
	int width = 0, height = 0;
};

// The last failure logged: a failure is logged once, not every look.
std::string planes_failure;

// screenPlanes: the screen at the input's size (the native read takes no other) while capture runs; nullopt without a
// signal or capture, and for an input over Full HD, which VPSS cannot hand out as planes.
struct PlanesRead : std::enable_shared_from_this<PlanesRead> {
	std::function<void(std::optional<Picture>)> done;
	std::unique_ptr<hdmi::BackgroundRead> read;
	Clock::time_point deadline;
	int attempt = 0;
	std::string error;

	void start()
	{
		deadline = Clock::now() + planes_limit;
		// Resume idle capture before checking its signal: the watch may have been enabled after capture stopped. This
		// read does not extend parking.
		read = hdmi::BackgroundRead::acquire();
		if (!read) return finish(std::nullopt);
		deadline += hdmi::start_wait();
		auto wait = read->ready_at() - Clock::now();
		if (wait <= Clock::duration::zero()) return check_signal();
		if (Clock::now() + wait >= deadline) return finish(std::nullopt);
		loop::after(std::chrono::duration_cast<std::chrono::milliseconds>(wait) + 1ms,
		            [self = shared_from_this()] { self->check_signal(); });
	}

	// notifyHDMISignal: switched off or stopped for idling, capture reads no signal whatever the host sends.
	void check_signal()
	{
		if (hdmi::disabled() || hdmi::idle_stopped() || !vision::hdmi_signal_active()) return finish(std::nullopt);
		try_read();
	}

	void try_read()
	{
		int width = 0, height = 0;
		if (!screen_text::input_size(width, height, error)) return failed();
		vision::read_bgr_planar(static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height),
		                        [self = shared_from_this(), width, height](int r, std::vector<unsigned char> planes) {
			                        self->read_done(r, std::move(planes), width, height);
		                        });
	}

	void read_done(int r, Planes planes, int width, int height)
	{
		if (r == 0) {
			planes_failure.clear();
			return finish(Picture{std::move(planes), width, height});
		}
		error = vision::planar_error(r);
		// Only a frame late or a size being detected is worth another try.
		if (r != -3 && r != -11 && r != -13) return failed();
		if (Clock::now() + 300ms >= deadline) return failed();
		loop::after(300ms, [self = shared_from_this()] {
			if (++self->attempt >= 3) return self->failed();
			self->try_read();
		});
	}

	void failed()
	{
		if (error != planes_failure) {
			planes_failure = error;
			log::warn("screen watch: no picture of the screen: {}", error);
		}
		finish(std::nullopt);
	}

	void finish(std::optional<Picture> picture)
	{
		read.reset();
		auto d = std::move(done);
		d(std::move(picture));
	}
};

void screen_planes(std::function<void(std::optional<Picture>)> done)
{
	auto r = std::make_shared<PlanesRead>();
	r->done = std::move(done);
	r->start();
}

void offload(std::function<void()> work, std::function<void()> then)
{
	loop::blocking([work = std::move(work), then = std::move(then)]() mutable {
		work();
		loop::post(std::move(then));
	});
}

void thumb(std::function<void(std::optional<Planes>)> done)
{
	screen_planes([done = std::move(done)](std::optional<Picture> picture) mutable {
		if (!picture) return done(std::nullopt);
		auto out = std::make_shared<Planes>();
		auto p = std::make_shared<Picture>(std::move(*picture));
		offload([out, p] { *out = shrink_planes(p->planes, p->width, p->height, thumb_width, thumb_height); },
		        [out, done = std::move(done)] { done(std::move(*out)); });
	});
}

// screenShot: a screenshot only while it still matches the verdict's frame; a later desktop must not be sent as a
// crash.
void shot(const Planes &judged, std::function<void(std::optional<std::string>)> done)
{
	screen_planes([judged, done = std::move(done)](std::optional<Picture> picture) mutable {
		if (!picture) return done(std::nullopt);
		auto out = std::make_shared<std::optional<std::string>>();
		auto p = std::make_shared<Picture>(std::move(*picture));
		offload(
			[out, p, judged = std::move(judged)] {
				auto small = shrink_planes(p->planes, p->width, p->height, thumb_width, thumb_height);
				if (mean_difference(small, judged) > change_level) return;
				auto jpeg = screen_jpeg(p->planes, p->width, p->height);
				if (!jpeg.empty()) *out = std::move(jpeg);
			},
			[out, done = std::move(done)] { done(std::move(*out)); });
	});
}

// classifyScreen: the helper reads "P width height\n" and the planes, and writes its verdict as JSON.
void classify(const Planes &planes, std::function<void(std::optional<Verdict>, std::string)> done)
{
	// The TPU takes one model at a time here: never beside an OCR read.
	if (!screen_text::tpu_try_lock()) return done(std::nullopt, "the screen is being read");
	std::string input = std::format("P {} {}\n", thumb_width, thumb_height);
	input.append(reinterpret_cast<const char *>(planes.data()), planes.size());
	loop::blocking([input = std::move(input), done = std::move(done)]() mutable {
		auto deadline = Clock::now() + classify_limit;
		auto remaining = [&] {
			return std::max(1ms, std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()));
		};
		std::optional<Verdict> verdict;
		std::string error = screen_text::load_tpu_driver(remaining());
		if (error.empty()) {
			process::Options o;
			o.timeout = remaining();
			o.input = std::move(input);
			auto r = process::run({helper, model}, o);
			if (!r.ok()) {
				std::string why = r.timed_out ? "signal: killed"
				                  : !r.error.empty() ? r.error
				                  : r.signal         ? std::format("signal {}", r.signal)
				                                     : std::format("exit status {}", r.exit_code);
				error = std::format("{}: {}", why, notify::gostd::trim_space(r.output));
			} else {
				verdict = parse_verdict(r.output, error);
			}
		}
		loop::post([verdict = std::move(verdict), error = std::move(error), done = std::move(done)]() mutable {
			screen_text::tpu_unlock();
			done(std::move(verdict), std::move(error));
		});
	});
}

// readScreenLines: the OCR of the whole screen with the frame it read; cancelled when video holds the gate.
void read(const std::shared_ptr<videogate::Work> &work, std::function<void(ReadOutcome)> done)
{
	screen_text::Request request;
	request.keep_planes = true;
	request.cancel = work->cancel_flag();
	screen_text::read(std::move(request), [done = std::move(done)](screen_text::Reply reply) mutable {
		ReadOutcome out;
		out.code = reply.code;
		out.message = std::move(reply.message);
		if (reply.code == 0) {
			out.text = screen_text::lines(reply.boxes);
			out.planes = std::move(reply.planes);
			out.width = reply.width;
			out.height = reply.height;
		}
		done(std::move(out));
	});
}

// watchingViewers: the video viewers when somebody is actually looking at them, else 0: a crash then goes to the
// notifications.
int watching_viewers()
{
	int viewers = hdmi::viewer_count();
	if (viewers > 0 && input::attention::watching(Clock::now(), attention_window)) return viewers;
	return 0;
}

Watch *watch = nullptr;
// The ticks of Go's ticker: every interval from the start; one tick that came during a look is kept and starts the
// next look at once, others are dropped.
Clock::time_point first_tick;

Clock::time_point tick_after(Clock::time_point t)
{
	auto n = (t - first_tick) / interval + 1;
	return first_tick + n * interval;
}

void tick();

void looked(Clock::time_point started)
{
	auto now = Clock::now();
	auto next = tick_after(started);
	if (next <= now) return loop::post(tick);
	loop::after(std::chrono::duration_cast<std::chrono::milliseconds>(next - now) + 1ms, tick);
}

void tick()
{
	auto started = Clock::now();
	watch->step([started] { looked(started); });
}

} // namespace

bool available() { return screen_text::available() && exists(helper) && exists(model); }

bool classifier_installed() { return exists(helper) && exists(model); }

namespace {

const char *const gave_up = "the read was given up";

// One read of the screen at the classifier's size, tried again while the capture has no picture yet.
struct ThumbRead : std::enable_shared_from_this<ThumbRead> {
	std::unique_ptr<hdmi::Lease> lease;
	bool fresh_claim = false;  // the first picture after the capture came on is from before
	Clock::time_point deadline;                    // no further try is scheduled past it
	std::optional<Clock::time_point> until;        // the caller's own deadline, when it has one
	std::shared_ptr<std::atomic<bool>> given_up;   // set by a caller that no longer waits
	std::shared_ptr<std::atomic<bool>> out_of_time;  // told when the caller's limits ended the read
	std::function<void(std::optional<Planes>, std::string)> done;

	// The caller is gone: nothing more is read for it. (The reader's own deadline only stops further tries after
	// a read without a picture, as it always did; it does not cut the second read of a capture that just came on.)
	bool left() const { return (given_up && given_up->load()) || (until && Clock::now() >= *until); }

	// The caller's deadline is the one that counts (it is sooner than the reader's own).
	bool callers_time() const { return until && deadline == *until; }
	// Ends the read for the caller's limits: not a failure of the capture.
	void finish_out_of_time(std::string error)
	{
		if (out_of_time) out_of_time->store(true);
		finish(std::nullopt, std::move(error));
	}
	void finish(std::optional<Planes> thumb, std::string error)
	{
		lease.reset();
		auto d = std::move(done);
		d(std::move(thumb), std::move(error));
	}
	void try_read()
	{
		// Also where a try that was scheduled begins: nothing is read for a caller that has left meanwhile.
		if (left()) return finish_out_of_time(gave_up);
		vision::read_bgr_scaled(thumb_width, thumb_height, [self = shared_from_this()](int r, std::vector<unsigned char> planes) {
			if (r == 0 && planes.size() == std::size_t(thumb_width) * thumb_height * 3) {
				if (self->fresh_claim && hdmi::claim_fresh_frame()) {
					self->fresh_claim = false;
					return self->try_read();
				}
				return self->finish(std::move(planes), {});
			}
			// The computer sends no picture: that is what the screen shows now.
			if (r == -10) return self->finish(Planes{}, {});
			// No picture yet (a timeout, the capture coming back, the input changing): again until the deadline.
			bool again = r == -3 || r == -11 || r == -13;
			bool no_time = self->left() || Clock::now() + 200ms >= self->deadline;
			// (a picture that may still come, and only the caller's time is too short to wait for it)
			if (again && no_time && (self->left() || self->callers_time())) return self->finish_out_of_time(vision::planar_error(r));
			if (!again || no_time) return self->finish(std::nullopt, r == 0 ? "the picture has the wrong size" : vision::planar_error(r));
			loop::after(200ms, [self] { self->try_read(); });
		});
	}
};

} // namespace

void thumb_now(std::function<void(std::optional<Planes>, std::string)> done, ReadLimits limits)
{
	if (hdmi::disabled()) return done(std::nullopt, "the screen capture is turned off");
	auto read = std::make_shared<ThumbRead>();
	read->deadline = Clock::now() + 3s;
	read->until = limits.until;
	read->given_up = std::move(limits.given_up);
	read->out_of_time = std::move(limits.out_of_time);
	read->done = std::move(done);
	// Before the lease: it would switch a parked capture on for a caller that is gone.
	if (read->left()) return read->finish_out_of_time(gave_up);
	read->lease = std::make_unique<hdmi::Lease>();
	read->deadline += hdmi::start_wait();
	if (limits.until && *limits.until < read->deadline) read->deadline = *limits.until;
	read->fresh_claim = hdmi::needs_fresh_frame();
	auto wait = read->lease->ready_at() - Clock::now();
	if (Clock::now() + wait >= read->deadline) {
		if (read->callers_time()) return read->finish_out_of_time("the capture is not ready");
		return read->finish(std::nullopt, "the capture is not ready");
	}
	if (wait > Clock::duration::zero())
		loop::after(std::chrono::duration_cast<std::chrono::milliseconds>(wait) + 1ms, [read] { read->try_read(); });
	else
		read->try_read();
}

void classify_now(std::function<void(std::optional<Verdict>, std::string)> done, ReadLimits limits)
{
	if (!classifier_installed()) return done(std::nullopt, "the screen classifier is not installed");
	thumb_now(
		[done = std::move(done)](std::optional<Planes> thumb, std::string error) mutable {
			if (!thumb) return done(std::nullopt, std::move(error));
			if (thumb->empty()) return done(std::nullopt, vision::planar_error(-10));
			classify(*thumb, std::move(done));
		},
		std::move(limits));
}

void start()
{
	if (watch) return;
	// A crash is looked for when a channel takes it, or the recorder or the computer's log is saved then.
	static constexpr auto wanted = [](std::string_view kind) {
		return notify::wants(kind) || recorder::saves_crashes() || system::computer_log::saves_crashes();
	};
	hdmi::add_keep_capture([] { return wanted(notify::kind_screen) && available(); });
	Hooks hooks;
	hooks.wants = wanted;
	// The crash on the screen, which is saved before it is told of, and maybe more than once.
	static std::string crash;
	hooks.save = [](std::string_view message, Clock::time_point since) {
		static std::optional<Clock::time_point> saved;
		if (saved != since) {
			saved = since;
			crash = system::computer_log::crashed(message == "screen.bsod" ? "bsod" : "panic");
		}
		return recorder::save_crash(message, since);
	};
	hooks.emit = [](notify::Event e) {
		e.crash = crash;
		notify::emit(std::move(e));
	};
	hooks.available = available;
	hooks.thumb = thumb;
	hooks.classify = classify;
	hooks.viewers = watching_viewers;
	hooks.begin = [] {
		recorder::give_way();
		return videogate::begin();
	};
	hooks.shot = shot;
	hooks.read = read;
	hooks.now = Clock::now;
	hooks.offload = offload;
	watch = new Watch(std::move(hooks));
	first_tick = Clock::now();
	loop::after(std::chrono::duration_cast<std::chrono::milliseconds>(interval), tick);
}

} // namespace nkos::video::screen_watch
