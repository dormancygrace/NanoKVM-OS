#include "video/hdmi.hpp"

#include "system/oled_state.hpp"
#include "system/startpriority.hpp"
#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "device/soc.hpp"
#include "system/failsafe.hpp"
#include "video/screen.hpp"
#include "video/videogate.hpp"
#include "video/vision.hpp"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <fstream>
#include <map>
#include <optional>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace nkos::video::hdmi {

namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr const char *disable_file = "/etc/nkos/hdmi_disable";
constexpr const char *output_disable_file = "/etc/nkos/hdmi_output_disable";
constexpr const char *idle_timeout_file = "/etc/nkos/hdmi_idle_timeout";
constexpr int max_idle_timeout_minutes = 7 * 24 * 60;
constexpr auto warmup = 1s;
// Without viewers the outputs park after this, so a page reload does not park and resume them; before the first
// demand of this run there is no page to reload: at once.
constexpr auto park_delay = 20s;
constexpr auto first_park_delay = 0s;
// Disabled pools can stay busy until the last VPSS job returns its frame.
constexpr auto reclaim_delay = 1s;

// A receiver that was without power gives its first picture this much later (measured: 3 s in all).
constexpr auto receiver_start = 2500ms;
// After its power came on, at boot or with a new EDID, the receiver keeps it this long, so that the computer sees the
// monitor and reads the EDID.
constexpr auto receiver_settle = 10s;

// A computer without a picture (it restarts, its screen sleeps) finds the monitor only with the receiver on. It stays on
// until the picture has been back this long: a starting computer changes modes several times.
constexpr auto receiver_hold = 60s;
constexpr auto picture_check = 5s;
constexpr auto monitor_check = 1s;

bool (*receiver_power)(bool on) = soc::chip.video.receiver_power;
// The receiver has no power, may lose it to a switch still queued for the device thread, or was left by the server
// before: the next picture takes the whole start.
bool receiver_cold = true;
std::atomic<std::uint64_t> receiver_order = 0;  // a switch-off that is no longer the last order does nothing
Clock::time_point receiver_settled_at{};   // device thread
bool receiver_off = false;                 // device thread; switched off by this server
Clock::time_point receiver_waking_until{};
// The size of the input when the capture stopped for idling.
std::pair<int, int> input_before_idle{};

std::map<std::string, int> viewers;
int viewer_total = 0;
int leases = 0;
Clock::time_point capture_ready_at{};
bool had_demand = false, parked = false, stopped_for_idle = false;
std::uint64_t generation = 0;  // timers of an older generation do nothing
bool park_timer = false, idle_timer = false;
// After the capture came on, the first picture a reader gets is the one from before (hdmi_state.NeedsFreshFrame).
bool needs_fresh = false;
std::uint64_t switches = 0;
// Reads nobody watches (BackgroundRead) and whether a watch keeps the capture from the idle stop.
int background_reads = 0;
std::vector<std::function<bool()>> keep_capture;
// The video gate held while there are viewers, and the viewer updates waiting for it.
std::unique_ptr<videogate::Hold> viewer_gate;
std::deque<std::pair<std::string, int>> gated_updates;

bool has_demand() { return viewer_total > 0 || leases > 0; }

int idle_timeout_minutes()
{
	std::ifstream in(idle_timeout_file);
	if (!in) return soc::chip.video.idle_timeout;
	std::string text;
	std::getline(in, text);
	char *end = nullptr;
	long v = std::strtol(text.c_str(), &end, 10);
	while (end && (*end == ' ' || *end == '\n' || *end == '\r' || *end == '\t')) end++;
	if (text.empty() || (end && *end) || v < 0 || v > max_idle_timeout_minutes) {
		log::error("invalid hdmi idle timeout");
		return 0;
	}
	return static_cast<int>(v);
}

void park();

void schedule_park()
{
	if (has_demand() || disabled() || stopped_for_idle) return;
	auto delay = had_demand ? park_delay : first_park_delay;
	if (parked) {
		if (!vision::capture_reclaim_pending()) return;
		delay = reclaim_delay;
	}
	park_timer = true;
	loop::after(std::chrono::duration_cast<std::chrono::milliseconds>(delay), [g = generation] {
		if (g != generation) return;
		park_timer = false;
		if (has_demand() || disabled() || stopped_for_idle) return;
		// A background read parks it again when it ends.
		if (background_reads > 0) return;
		park();
	});
}

void unpark();

void park()
{
	vision::set_capture_parked(true, [](bool ok) {
		if (!ok) {
			if (parked) schedule_park();
			else log::info("video capture not parked; it keeps converting frames without viewers");
			return;
		}
		if (!parked) {
			parked = true;
			log::debug("parked video capture without viewers");
		}
		// A viewer that came while it parked: the device thread resumes the outputs after this.
		if (has_demand()) return unpark();
		schedule_park();
	});
}

// A frame read resumes parked outputs by itself; resuming here first keeps the first read of a viewer from paying.
void unpark()
{
	if (!parked) return;
	parked = false;
	vision::set_capture_parked(false, [](bool ok) {
		if (!ok) log::warn("failed to resume parked video capture; the next read retries");
	});
}

// Before the capture comes on. A start under way goes on.
void wake_receiver()
{
	if (!receiver_power) return;
	auto order = ++receiver_order;
	bool cold = std::exchange(receiver_cold, false);
	if (cold) receiver_waking_until = Clock::now() + receiver_start + warmup + 500ms;
	loop::device([order, cold] {
		bool on = receiver_power(true);
		if (on) receiver_off = false;
		if (!on) log::error("failed to switch on the HDMI receiver");
		loop::post([order, cold, on] {
			if (order != receiver_order) return;
			if (!on) receiver_cold = true;
			else if (cold) receiver_waking_until = Clock::now() + receiver_start + warmup;
		});
	});
}

void rest_receiver();

// While the receiver rests: the computer that stopped sending a picture gets its monitor back.
void watch_monitor(std::uint64_t order)
{
	if (!soc::chip.video.monitor_present) return;
	loop::after(std::chrono::duration_cast<std::chrono::milliseconds>(monitor_check), [order] {
		if (order != receiver_order) return;
		if (soc::chip.video.monitor_present()) return watch_monitor(order);
		log::info("the computer lost the monitor; switching the HDMI receiver on");
		loop::device([order = ++receiver_order] {
			if (order != receiver_order) return;
			if (receiver_power(true)) receiver_off = false;
			else log::error("failed to switch on the HDMI receiver");
			receiver_settled_at = Clock::now() + receiver_hold;
			loop::post([order] {
				if (order == receiver_order) rest_receiver();
			});
		});
	});
}

// While the capture is off or stopped, once the receiver has settled and the computer sends a picture.
void rest_receiver()
{
	if (!receiver_power || !(disabled() || stopped_for_idle)) return;
	receiver_cold = true;
	receiver_waking_until = {};
	loop::device([order = ++receiver_order] {
		if (order != receiver_order) return;
		// Off, the receiver reports no picture whatever the computer sends.
		if (receiver_off) return loop::post([order] { watch_monitor(order); });
		auto check = soc::chip.video.receiver_signal;
		if (check && !check()) {
			if (!receiver_power(true)) log::error("failed to switch on the HDMI receiver");
			receiver_settled_at = Clock::now() + receiver_hold;
		}
		Clock::duration left = receiver_settled_at - Clock::now();
		if (left > Clock::duration::zero()) {
			if (check) left = std::min<Clock::duration>(left, picture_check);
			return loop::post([order, left] {
				loop::after(std::chrono::duration_cast<std::chrono::milliseconds>(left) + 1ms, [order] {
					if (order == receiver_order) rest_receiver();
				});
			});
		}
		if (receiver_power(false)) receiver_off = true;
		else log::error("failed to switch off the HDMI receiver");
		loop::post([order] { watch_monitor(order); });
	});
}

// Ready a warm-up after the capture is on; until then the estimate covers turning it on (about 0.3 s).
void mark_warming()
{
	capture_ready_at = std::max(Clock::now() + warmup + 500ms, receiver_waking_until);
	needs_fresh = true;
}

std::function<void(bool)> warmed(std::function<void(bool)> done)
{
	return [done = std::move(done)](bool ok) {
		if (capture_ready_at != Clock::time_point{}) capture_ready_at = std::max(Clock::now() + warmup, receiver_waking_until);
		if (done) done(ok);
	};
}

void resume_capture()
{
	wake_receiver();
	mark_warming();
	vision::set_hdmi(true, warmed({}));
	log::debug("resumed hdmi capture after the idle stop");
}

} // namespace

bool idle_stopped() { return stopped_for_idle; }

bool receiver_sleeps() { return receiver_power != nullptr; }

bool receiver_waking() { return Clock::now() < receiver_waking_until; }

Clock::duration start_wait() { return std::max(receiver_waking_until - Clock::now(), Clock::duration::zero()); }

std::pair<int, int> input_size()
{
	auto size = capture_input_size();
	return size.first <= 0 && (stopped_for_idle || receiver_waking()) ? input_before_idle : size;
}

void stop()
{
	if (receiver_power && !receiver_power(true)) log::error("failed to switch on the HDMI receiver");
}

void receiver_powered()
{
	receiver_off = false;
	receiver_settled_at = Clock::now() + receiver_settle;
	loop::post(rest_receiver);
}

namespace {

void schedule_idle()
{
	if (has_demand() || stopped_for_idle || disabled()) return;
	int minutes = idle_timeout_minutes();
	if (minutes == 0) return;
	idle_timer = true;
	loop::after(std::chrono::minutes(minutes), [g = generation, minutes] {
		if (g != generation) return;
		idle_timer = false;
		if (has_demand() || disabled()) return;
		if (std::ranges::any_of(keep_capture, [](const auto &keep) { return keep(); })) {
			// Checked again after another timeout, in case the watch is turned off.
			schedule_idle();
			return;
		}
		input_before_idle = capture_input_size();
		vision::set_hdmi(false);
		capture_ready_at = {};
		stopped_for_idle = true;
		rest_receiver();
		log::debug("disabled hdmi capture after {} minutes without viewers", minutes);
	});
}

void reconcile()
{
	generation++;
	park_timer = idle_timer = false;
	if (has_demand()) {
		had_demand = true;
		unpark();
		if (stopped_for_idle && !disabled()) resume_capture();
		stopped_for_idle = false;
		return;
	}
	schedule_park();
	schedule_idle();
}

void enable_capture(std::function<void(bool)> done = {})
{
	switches++;
	wake_receiver();
	mark_warming();
	vision::set_hdmi(true, warmed(std::move(done)));
	stopped_for_idle = false;
	generation++;
	park_timer = idle_timer = false;
	schedule_park();
	schedule_idle();
}

void disable_capture(std::function<void(bool)> done = {})
{
	switches++;
	vision::set_hdmi(false, std::move(done));
	capture_ready_at = {};
	needs_fresh = false;
	stopped_for_idle = false;
	generation++;
	park_timer = idle_timer = false;
	rest_receiver();
}

struct HdmiState {
	int viewerCount = 0;
	bool enabled = false;
	bool signal = false;
	int idleTimeout = 0;
	bool receiverSleeps = false;  // the receiver has no power while the capture is off or stopped
	std::optional<bool> output;   // the HDMI output is on; left out without one that can be switched
};

bool output_enabled()
{
	struct stat st{};
	return ::stat(output_disable_file, &st) != 0;
}

// "" or why the choice is not saved.
std::string save_output(bool on)
{
	if (on) {
		if (::unlink(output_disable_file) == 0 || errno == ENOENT) return {};
	} else if (int fd = ::open(output_disable_file, O_CREAT | O_RDONLY | O_CLOEXEC, 0644); fd >= 0) {
		::close(fd);
		return {};
	}
	return std::string("the HDMI output was switched, but the setting could not be saved: ") + std::strerror(errno);
}

// Device thread. The restarted splitter needs the receiver until the computer has the monitor again.
bool switch_output(bool on)
{
	bool ok = soc::chip.video.hdmi_output(on);
	if (!ok) log::error("failed to switch the HDMI output {}", on ? "on" : "off");
	receiver_powered();
	return ok;
}

} // namespace

bool disabled()
{
	struct stat st{};
	if (::stat(disable_file, &st) == 0) return true;
	if (errno != ENOENT) log::error("failed to check hdmi disable file: {}", std::strerror(errno));
	return false;
}

void start()
{
	system::oled::publish_viewers(viewer_total);
	// The device may have just booted, with the output on.
	if (soc::chip.video.hdmi_output) loop::device([on = output_enabled()] { switch_output(on); });
	else loop::device(receiver_powered);
	if (disabled()) disable_capture();
	else enable_capture();
	set_viewers("legacy", 0);
}

namespace {

// On the Pro an open descriptor requests the CPU floor for interactive video.
// The kernel releases it even if the server exits without draining its clients.
void viewer_clock(bool watching)
{
	static int fd = -1;
	if (watching && fd < 0) {
		fd = ::open("/dev/ax-viewer", O_RDONLY | O_CLOEXEC);
		if (fd < 0 && errno != ENOENT)
			log::error("failed to request viewer CPU frequency: {}", std::strerror(errno));
	} else if (!watching && fd >= 0) {
		::close(fd);
		fd = -1;
	}
}

void update_viewers(const std::string &source, int count)
{
	if (count < 0) count = 0;
	auto &current = viewers[source];
	if (current == count) return;
	current = count;
	if (count > 0) system::startpriority::viewer_connected();
	viewer_total = 0;
	for (auto &[name, n] : viewers) viewer_total += n;
	viewer_clock(viewer_total > 0);
	reconcile();
}

// withViewerGate: the updates in order, each with the gate held when it brings viewers.
void apply_gated_updates()
{
	while (!gated_updates.empty()) {
		if (viewer_gate && !viewer_gate->granted()) return;
		auto [source, count] = gated_updates.front();
		if (count > 0 && !viewer_gate) {
			viewer_gate = videogate::hold(apply_gated_updates);
			if (!viewer_gate->granted()) return;
		}
		gated_updates.pop_front();
		update_viewers(source, count);
		system::oled::publish_viewers(viewer_total);
		if (viewer_total == 0) viewer_gate.reset();
	}
}

} // namespace

void set_viewers(const std::string &source, int count)
{
	gated_updates.emplace_back(source, count);
	if (gated_updates.size() == 1) apply_gated_updates();
}

int viewer_count() { return viewer_total; }

int viewers_of(const std::string &source)
{
	auto it = viewers.find(source);
	return it == viewers.end() ? 0 : it->second;
}

bool needs_fresh_frame() { return needs_fresh; }

bool claim_fresh_frame()
{
	if (!needs_fresh) return false;
	needs_fresh = false;
	return true;
}

std::uint64_t capture_switches() { return switches; }

void resume_idle()
{
	if (!stopped_for_idle || disabled()) return;
	resume_capture();
	stopped_for_idle = false;
	schedule_idle();
}

std::unique_ptr<BackgroundRead> BackgroundRead::acquire()
{
	if (disabled()) return nullptr;
	// The watch was turned on after the idle timeout stopped capture.
	resume_idle();
	background_reads++;
	if (parked && !has_demand()) unpark();
	std::unique_ptr<BackgroundRead> read(new BackgroundRead());
	read->ready_at_ = capture_ready_at;
	return read;
}

BackgroundRead::~BackgroundRead() { release(); }

void BackgroundRead::release()
{
	if (!held_) return;
	held_ = false;
	background_reads--;
	// Unparked for the read, or its park deadline passed during it (the timer left that to this release): park now.
	if (background_reads == 0 && !has_demand() && !park_timer && !stopped_for_idle && !disabled()) park();
}

void add_keep_capture(std::function<bool()> keep) { keep_capture.push_back(std::move(keep)); }

Lease::Lease()
{
	leases++;
	reconcile();
	ready_at_ = capture_ready_at;
}

Lease::~Lease() { release(); }

void Lease::release()
{
	if (!held_) return;
	held_ = false;
	if (leases > 0) leases--;
	reconcile();
}

std::string set_capture(bool on)
{
	if (on) {
		if (system::failsafe::video_disabled()) return "the video is off while the device recovers";
		// The saved setting first: a capture switched without it would read as the opposite everywhere else.
		if (::unlink(disable_file) != 0 && errno != ENOENT) return std::string("the capture setting could not be saved: ") + std::strerror(errno);
		enable_capture();
		return {};
	}
	int fd = ::open(disable_file, O_CREAT | O_RDONLY | O_CLOEXEC, 0644);
	if (fd < 0) return std::string("the capture setting could not be saved: ") + std::strerror(errno);
	::close(fd);
	disable_capture();
	return {};
}

std::string state_json()
{
	HdmiState s;
	s.enabled = !disabled();
	s.viewerCount = viewer_total;
	s.signal = s.enabled && vision::hdmi_signal_active();
	s.idleTimeout = idle_timeout_minutes();
	s.receiverSleeps = receiver_sleeps();
	if (soc::chip.video.hdmi_output) s.output = output_enabled();
	std::string out;
	(void)glz::write_json(s, out);
	return out;
}

void add_routes(http::Router &router)
{
	router.add("GET", "/api/vm/hdmi", auth::guarded([](http::Request &, http::Response &res) {
		api::send(res, 0, "success", state_json());
	}, auth::viewer_guard()));
	// Any user may restart capture, but never against an administrator's decision to keep it off.
	router.add("POST", "/api/vm/hdmi/reset", auth::guarded([](http::Request &req, http::Response &res) {
		if (!system::failsafe::require_video(res)) return;
		if (disabled()) return api::err(res, -2, "HDMI capture is disabled");
		res.pending = true;
		disable_capture([id = req.id, order = switches + 1](bool stopped) {
			loop::after(1s, [id, order, stopped] {
				auto answer = [id, stopped](bool started) {
					http::Response done;
					if (!stopped) api::err(done, -1, "Failed to stop HDMI capture");
					else if (!started) api::err(done, -1, "Failed to restart HDMI capture");
					else api::ok(done);
					http::complete(id, std::move(done));
				};
				// A failed stop may already have asserted reset. Restore capture
				// unless another switch superseded this request.
				if (disabled() || switches != order) return answer(true);
				enable_capture(answer);
			});
		});
	}));
	router.add("POST", "/api/vm/hdmi/enable", auth::guarded([](http::Request &, http::Response &res) {
		if (!system::failsafe::require_video(res)) return;
		if (auto e = set_capture(true); !e.empty()) return api::err(res, -1, e);
		api::ok(res);
	}, {{"admin"}}));
	router.add("POST", "/api/vm/hdmi/disable", auth::guarded([](http::Request &, http::Response &res) {
		if (auto e = set_capture(false); !e.empty()) return api::err(res, -1, e);
		api::ok(res);
	}, {{"admin"}}));
	router.add("POST", "/api/vm/hdmi/output", auth::guarded([](http::Request &req, http::Response &res) {
		if (!soc::chip.video.hdmi_output) return api::err(res, -2, "this device has no HDMI output to switch");
		bool ok = true;
		auto params = api::Params::bind(req);
		auto enabled = params ? params->boolean("enabled", ok) : std::nullopt;
		if (!enabled || !ok) return api::err(res, -1, "invalid arguments");
		res.pending = true;
		// The restart of the splitter is no lost monitor: a watch under way ends, switch_output starts it anew.
		receiver_order++;
		loop::device([id = req.id, on = *enabled] {
			bool switched = switch_output(on);
			loop::post([id, on, switched] {
				http::Response done;
				auto error = switched ? save_output(on) : std::string("the HDMI output could not be switched");
				if (error.empty()) api::ok(done);
				else api::err(done, -3, error);
				http::complete(id, std::move(done));
			});
		});
	}, {{"admin"}}));
	router.add("POST", "/api/vm/hdmi/timeout", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		std::optional<long long> minutes;
		if (params) {
			minutes = params->integer("minutes", ok);
			if (!minutes && ok) minutes = params->integer("Minutes", ok);
		}
		if (!params || !ok || minutes.value_or(0) < 0 || minutes.value_or(0) > max_idle_timeout_minutes)
			return api::err(res, -1, "invalid arguments");
		int m = static_cast<int>(minutes.value_or(0));
		std::ofstream(idle_timeout_file, std::ios::trunc) << m;
		generation++;
		park_timer = idle_timer = false;
		if (stopped_for_idle && !disabled()) {
			resume_capture();
			stopped_for_idle = false;
		}
		if (!has_demand() && !stopped_for_idle) schedule_idle();
		schedule_park();
		api::ok(res);
	}, {{"admin"}}));
}

} // namespace nkos::video::hdmi
