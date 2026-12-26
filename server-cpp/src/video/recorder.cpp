#include "video/recorder.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"
#include "storage/internal.hpp"
#include "storage/unpack.hpp"
#include "system/failsafe.hpp"
#include "video/clip_store.hpp"
#include "video/hdmi.hpp"
#include "video/mp4.hpp"
#include "video/saved_recordings.hpp"
#include "video/screen_text.hpp"
#include "video/screen_watch.hpp"
#include "video/source.hpp"
#include "video/videogate.hpp"
#include "video/vision.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <ctime>
#include <format>
#include <fstream>
#include <future>
#include <memory>
#include <optional>
#include <sstream>
#include <unistd.h>

namespace nkos::video::recorder {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

const std::string settings_file = "/etc/nkos/recorder.json";

constexpr std::size_t mib = 1u << 20;
constexpr std::int64_t large_memory_kib = 512 * 1024;
constexpr auto check_interval = 1s;
// Without a signal for this long the encoder is let go until the signal is back.
constexpr auto signal_patience = 10s;
// The encoder gives no pictures though there is a signal: after this long (a changed input takes some seconds) the
// ring makes room for it.
constexpr auto starving_patience = 8s;
// What the ring keeps at least, and how much it gives up or takes back at a time.
constexpr std::size_t least_blocks = 8, step_blocks = 8;
constexpr auto regrow_after = 60s;
// While the text on the screen is read and a crash is saved, less memory is left to everything else, and for this
// long after: the reading takes about 70 MiB for some seconds, and the ring would give up what is about to be saved.
// A held recording, which takes no more memory, gives way as late.
constexpr std::int64_t busy_reserve_kib = 16 * 1024;
constexpr auto busy_after = 10s;
// A download without progress for this long ends.
constexpr auto download_patience = 60s;
constexpr std::size_t download_window = 1u << 20, download_piece = 128u << 10;

// What is saved of a crash: this long before the screen changed to it, and after.
constexpr std::int64_t saved_before_us = 180'000'000, saved_after_us = 60'000'000;
// How much goes to the card at a time.
constexpr std::size_t save_piece = 512u << 10;

struct Settings {
	bool enabled = false;
	bool save_crashes = false;
};

Settings load_settings()
{
	Settings s;
	std::ifstream in(settings_file);
	if (!in) return s;
	std::stringstream text;
	text << in.rdbuf();
	if (auto e = glz::read<glz::opts{.error_on_unknown_keys = false}>(s, text.str())) {
		log::error("recorder: {} is not valid; the recorder stays off", settings_file);
		return Settings{};
	}
	return s;
}

bool save_settings(const Settings &s)
{
	std::string json;
	(void)glz::write_json(s, json);
	return config::atomic_write(settings_file, json, 0600);
}

std::int64_t meminfo_kib(std::string_view name)
{
	std::ifstream in("/proc/meminfo");
	std::string line;
	while (std::getline(in, line))
		if (line.starts_with(name) && line.size() > name.size() && line[name.size()] == ':')
			return std::strtoll(line.c_str() + name.size() + 1, nullptr, 10);
	return -1;
}

std::int64_t now_us() { return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now().time_since_epoch()).count(); }

// The wall clock at a time of the steady one, by today's difference: a clock set after the recording began corrects
// the times shown for it.
std::int64_t wall_ms(std::int64_t steady_us)
{
	auto wall = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	return (wall - now_us() + steady_us) / 1000;
}

struct Download;
struct Save;

struct Recorder : Subscriber {
	Settings settings;
	bool held = false, running = false, subscribed = false;
	std::size_t full_blocks = 64;       // the size of the ring for this device
	std::int64_t reserve_kib = 48 * 1024;  // memory left to everything else
	std::unique_ptr<ClipStore> store;
	Codec codec = Codec::h265;
	std::string error;
	Clock::time_point signal_at{}, picture_at{}, shrunk_at{}, key_asked{}, busy_until{};
	std::vector<std::weak_ptr<Download>> downloads;
	std::shared_ptr<Save> save;           // the crash being saved
	std::vector<saved::Recording> saved;  // on the card, as last read
	std::string save_error;               // why the last crash was not saved

	// It takes part in no lag, holds no H.264 profile down and refuses none.
	bool reports_lag() const override { return true; }
	bool background() const override { return true; }
	bool takes_h264(StreamProfile) const override { return true; }

	void frame(const Frame &frame) override;
	void ended() override
	{
		subscribed = false;
		if (store) store->interrupt();
	}

	void ask_key()
	{
		if (Clock::now() - key_asked < 1s) return;
		key_asked = Clock::now();
		request_keyframe();
	}
	void join();
	void leave()
	{
		if (!subscribed) return;
		subscribed = false;
		unsubscribe(this);
		if (store) store->interrupt();
	}
	void check();
	void give_up(std::uint64_t bytes);
	void apply();
	// The downloads and the save under way: what they read is about to go.
	void end_readers();
};

Recorder recorder;

// --- MP4 files from the ring ---

// Reads the samples of some GOPs in order. The ring keeps what is yet to be read; the recording goes on beside it.
struct Reading {
	std::shared_ptr<ClipStore::Pin> pin;
	std::vector<ClipStore::Gop> gops;
	std::size_t gop = 0;
	std::uint64_t at = 0;  // the next sample's header in the ring

	bool finished() const { return gop == gops.size(); }
	// Not after the recording was deleted.
	bool possible() const { return recorder.store && recorder.store->holds(at); }

	// Up to about a piece of samples, without their headers.
	std::string next(std::size_t piece)
	{
		std::string out;
		while (!finished() && out.size() < piece) {
			ClipStore::Header header;
			recorder.store->read(at, reinterpret_cast<unsigned char *>(&header), sizeof header);
			std::size_t had = out.size();
			out.resize(had + header.size);
			recorder.store->read(at + sizeof header, reinterpret_cast<unsigned char *>(out.data()) + had, header.size);
			at += sizeof header + header.size;
			if (at >= gops[gop].end && ++gop < gops.size()) at = gops[gop].begin;
			pin->from = at;
		}
		if (finished()) pin.reset();
		return out;
	}
};

// One MP4 file: its beginning and the samples that follow.
struct File {
	std::string head;
	Reading samples;
	std::uint64_t size = 0;
	std::int64_t created = 0;  // seconds since 1970
};

// The GOPs, of one clip and with pictures, as a file.
std::optional<File> make_file(const ClipFormat &format, std::vector<ClipStore::Gop> gops)
{
	mp4::Track track;
	track.format = format;
	std::uint64_t bytes = 0;
	for (const auto &gop : gops) {
		track.gop_samples.push_back(gop.samples);
		recorder.store->samples(gop, [&](const ClipStore::Sample &s) { track.samples.push_back({s.size, s.at_us}); });
		bytes += gop.bytes;
	}
	track.end_us = gops.back().end_us;
	track.created = wall_ms(gops.front().start_us) / 1000;
	auto head = mp4::file_head(track);
	if (!head) return std::nullopt;
	File file;
	file.size = head->size() + bytes;
	file.head = std::move(*head);
	file.created = track.created;
	file.samples.at = gops.front().begin;
	file.samples.pin = recorder.store->pin(file.samples.at);
	file.samples.gops = std::move(gops);
	return file;
}

// --- downloads ---

// One MP4 on its way to a browser.
struct Download : std::enable_shared_from_this<Download> {
	std::shared_ptr<http::Stream> stream = std::make_shared<http::Stream>();
	Reading samples;
	std::uint64_t queued = 0, progress = 0;
	Clock::time_point progress_at = Clock::now();

	void pump()
	{
		if (stream->closed()) return;
		auto now = Clock::now();
		if (auto written = stream->written(); written != progress) {
			progress = written;
			progress_at = now;
		} else if (now - progress_at > download_patience) {
			return stream->abort();
		}
		while (!samples.finished() && queued - std::min(queued, stream->written()) < download_window) {
			if (!samples.possible()) return stream->abort();
			auto piece = samples.next(download_piece);
			queued += piece.size();
			stream->write(std::move(piece));
		}
		if (samples.finished()) return stream->end();
		loop::after(10ms, [self = shared_from_this()] { self->pump(); });
	}
};

// --- saving a crash ---

void list_saved()
{
	loop::blocking([] {
		auto list = saved::list({});
		loop::post([list = std::move(list)]() mutable { recorder.saved = std::move(list); });
	});
}

// The files of one crash on their way to the card, a piece at a time: read on the loop, written on the blocking pool.
struct Save : std::enable_shared_from_this<Save> {
	std::string id;
	std::vector<File> files;
	std::size_t file = 0;
	std::unique_ptr<saved::Writer> writer;  // of the blocking pool while it works
	bool cancelled = false;

	// Runs work, which gives "" or an error, on the blocking pool, then `then` on the loop.
	void run(std::function<std::string(Save &)> work, void (Save::*then)())
	{
		loop::blocking([self = shared_from_this(), work = std::move(work), then] {
			auto error = work(*self);
			loop::post([self, error = std::move(error), then] {
				if (!error.empty()) return self->end(error);
				if (self->cancelled) return self->end("the recording was deleted");
				((*self).*then)();
			});
		});
	}

	void start()
	{
		std::uint64_t bytes = 0;
		for (const auto &f : files) bytes += f.size;
		run([bytes](Save &) { return saved::make_room({}, bytes); }, &Save::begin_file);
	}

	void begin_file()
	{
		if (file == files.size()) return end({});
		run(
			[](Save &s) {
				std::string error;
				s.writer = saved::Writer::create({}, s.id, s.file + 1, error);
				return s.writer ? s.writer->write(s.files[s.file].head) : error;
			},
			&Save::go_on);
	}

	void go_on()
	{
		auto &samples = files[file].samples;
		if (samples.finished()) {
			run(
				[](Save &s) {
					auto error = s.writer->commit();
					s.writer.reset();
					return error;
				},
				&Save::file_done);
			return;
		}
		if (!samples.possible()) return end("the recording was deleted");
		run([piece = samples.next(save_piece)](Save &s) { return s.writer->write(piece); }, &Save::go_on);
	}

	void file_done()
	{
		file++;
		begin_file();
	}

	void end(const std::string &error)
	{
		for (auto &f : files) f.samples.pin.reset();
		if (error.empty()) log::info("recorder: the crash is saved as {}", id);
		else log::warn("recorder: the crash is not saved{}: {}", file > 0 ? " whole" : "", error);
		if (recorder.save.get() == this) {
			recorder.save_error = error;
			recorder.save.reset();
		}
		// The unfinished file is removed off the loop.
		loop::blocking([self = shared_from_this()] { self->writer.reset(); });
		list_saved();
	}
};

void Recorder::end_readers()
{
	for (auto &weak : downloads)
		if (auto d = weak.lock(); d && !d->samples.finished()) d->stream->abort();
	downloads.clear();
	if (save) save->cancelled = true;
}

// --- recording ---

void Recorder::frame(const Frame &frame)
{
	if (!store || frame.result < 0 || frame.size == 0) {
		// A picture is missing: the next ones refer to it. Not with -1 and -5: there was no picture to encode, or the
		// encoder starts anew, with a key picture.
		if (store && frame.result < 0 && frame.result != -1 && frame.result != -5 && !store->wants_key()) store->interrupt();
		return;
	}
	auto now = Clock::now();
	picture_at = now;
	auto us = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count();
	auto units = mp4::nal_units(frame.data(), frame.size);
	if (frame.key()) {
		std::vector<Nal> sample;
		if (auto format = mp4::key_picture(codec, units, sample)) {
			if (!store->key(*format, us, frame.duration.count(), sample)) ask_key();
			return;
		}
	}
	if (store->wants_key() || !store->delta(us, frame.duration.count(), mp4::delta_picture(codec, units))) ask_key();
}

void Recorder::join()
{
	if (subscribed) return;
	if (auto e = subscribe(this, std::nullopt)) {
		if (error != e->message) log::info("recorder: no video: {}", e->message);
		error = e->message;
		return;
	}
	error.clear();
	subscribed = true;
	codec = running_codec().value_or(default_codec);
	picture_at = Clock::now();
}

// Once a second: joins and leaves the stream, and fits the ring into the memory.
void Recorder::check()
{
	if (!running) return;
	loop::after(check_interval, [] { recorder.check(); });
	auto now = Clock::now();
	bool possible = settings.enabled && !held && !system::failsafe::video_disabled() && !hdmi::disabled();
	// A capture stopped for idling sees no signal; joining the stream wakes it.
	bool signal = vision::hdmi_signal_active() || (!subscribed && hdmi::idle_stopped());
	if (signal) signal_at = now;
	if (!possible || now - signal_at > signal_patience) leave();
	else if (signal && !videogate::working()) join();
	if (!store) return;

	if (videogate::working() || screen_text::reading() || save) busy_until = now + busy_after;
	auto available = meminfo_kib("MemAvailable");
	auto least = held || now < busy_until ? busy_reserve_kib : reserve_kib;
	bool starving = subscribed && vision::hdmi_signal_active() && now - picture_at > starving_patience;
	if (((available >= 0 && available < least) || starving) && store->allocated() > least_blocks) {
		auto size = std::max(least_blocks, store->allocated() - std::min(store->allocated(), step_blocks));
		if (now - shrunk_at > regrow_after)
			log::info("recorder: {}; the recording is cut to {} MiB", starving ? "the encoder gets no memory" : "the device is short of memory", size);
		store->set_blocks(size);
		shrunk_at = now;
	} else if (store->blocks() < full_blocks && now - shrunk_at > regrow_after &&
	           available > reserve_kib + static_cast<std::int64_t>(2 * step_blocks * 1024)) {
		store->set_blocks(std::min(full_blocks, store->blocks() + step_blocks));
		shrunk_at = now;
	}
}

// An image being unpacked needs this much more memory: all of it or nothing, and nothing of a held recording.
void Recorder::give_up(std::uint64_t bytes)
{
	if (!store || held) return;
	auto blocks = static_cast<std::size_t>((bytes + ClipStore::block_size - 1) / ClipStore::block_size);
	if (!store->release(blocks, least_blocks)) return;
	log::info("recorder: an image is being unpacked; the recording is cut to {} MiB", store->allocated());
	shrunk_at = Clock::now();
}

// The settings changed.
void Recorder::apply()
{
	if (settings.enabled) {
		if (!store)
			store = std::make_unique<ClipStore>(full_blocks, [this] {
				auto available = meminfo_kib("MemAvailable");
				return available < 0 || available > reserve_kib + 1024;
			});
		return;
	}
	leave();
	end_readers();
	store.reset();
	held = false;
	error.clear();
}

// --- API ---

std::string status_json()
{
	std::string clips;
	std::uint64_t bytes = 0;
	if (recorder.store) {
		const auto &gops = recorder.store->gops();
		for (std::size_t i = 0; i < gops.size();) {
			std::size_t last = i;
			std::uint64_t size = 0;
			for (; last < gops.size() && gops[last].clip == gops[i].clip; last++) size += gops[last].bytes;
			const auto *clip = recorder.store->clip(gops[i].clip);
			if (clip) {
				if (!clips.empty()) clips += ',';
				clips += std::format(R"({{"id":{},"codec":"{}","width":{},"height":{},"start":{},"end":{},"bytes":{}}})", clip->id,
				                     codec_name(clip->format.codec), clip->format.width, clip->format.height,
				                     wall_ms(gops[i].start_us), wall_ms(gops[last - 1].end_us), size);
			}
			bytes += size;
			i = last;
		}
	}
	const char *state = !recorder.settings.enabled ? "off"
	                    : recorder.held            ? "held"
	                    : recorder.subscribed && Clock::now() - recorder.picture_at < 3s ? "recording"
	                                                                                      : "waiting";
	std::string saved;
	for (const auto &r : recorder.saved) {
		if (recorder.save && r.id == recorder.save->id) continue;  // not whole yet
		std::string parts;
		for (auto size : r.parts) parts += (parts.empty() ? "" : ",") + std::to_string(size);
		if (!saved.empty()) saved += ',';
		saved += std::format(R"({{"id":"{}","kind":"{}","time":{},"parts":[{}]}})", r.id, r.kind, r.at * 1000, parts);
	}
	return std::format(R"({{"enabled":{},"held":{},"state":"{}","error":{},"capacity":{},"limit":{},"used":{},"bytes":{},"clips":[{}],)"
	                   R"("save_crashes":{},"can_detect":{},"saving":{},"save_error":{},"saved":[{}]}})",
	                   recorder.settings.enabled, recorder.held, state, api::quote(recorder.error), recorder.full_blocks * mib,
	                   recorder.store ? recorder.store->blocks() * mib : 0, recorder.store ? recorder.store->allocated() * mib : 0,
	                   bytes, clips, recorder.settings.save_crashes, screen_watch::available(), recorder.save != nullptr,
	                   api::quote(recorder.save_error), saved);
}

struct Change {
	std::optional<bool> enabled, held, clear, save_crashes;
};

void change(http::Request &req, http::Response &res)
{
	Change c;
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(c, req.body)) return api::err(res, -1, "invalid arguments");
	Settings next = recorder.settings;
	next.enabled = c.enabled.value_or(next.enabled);
	next.save_crashes = c.save_crashes.value_or(next.save_crashes);
	if (next.enabled != recorder.settings.enabled || next.save_crashes != recorder.settings.save_crashes) {
		if (!save_settings(next)) return api::err(res, -2, "the setting could not be saved");
		recorder.settings = next;
		recorder.apply();
	}
	if (recorder.settings.enabled) {
		if (c.clear.value_or(false)) {
			recorder.end_readers();
			recorder.store->clear();
			recorder.ask_key();
		}
		if (c.held) {
			recorder.held = *c.held;
			if (recorder.held) recorder.leave();
		}
	}
	api::send(res, 0, "success", status_json());
}

std::optional<std::int64_t> number(const http::Request &req, const char *name)
{
	auto text = req.query_value(name);
	std::int64_t v = 0;
	auto [end, e] = std::from_chars(text.data(), text.data() + text.size(), v);
	if (text.empty() || e != std::errc() || end != text.data() + text.size() || v < 0) return std::nullopt;
	return v;
}

// An MP4 to be saved by the browser, named by its time and what the name ends with.
void set_file_headers(http::Response &res, std::int64_t at, const std::string &end, std::uint64_t size)
{
	std::time_t time = at;
	std::tm local{};
	::localtime_r(&time, &local);
	char name[64];
	std::strftime(name, sizeof name, "nanokvm-%Y%m%d-%H%M%S", &local);
	res.content_type = "video/mp4";
	res.set_header("Content-Disposition", storage::go::format_media_type("attachment", "filename", name + end + ".mp4"));
	res.set_header("X-Content-Type-Options", "nosniff");
	res.set_header("Cache-Control", "no-store");
	res.set_header("Content-Length", std::to_string(size));
}

// GET /api/stream/recorder/download?clip=ID[&last=SECONDS]: the clip, or its end, from a key picture on.
void download(http::Request &req, http::Response &res)
{
	auto id = number(req, "clip");
	auto last = number(req, "last");
	const auto *clip = id && recorder.store ? recorder.store->clip(static_cast<std::uint64_t>(*id)) : nullptr;
	if (!clip) return res.text(404, "the recording is no longer there");
	std::vector<ClipStore::Gop> gops;
	for (const auto &gop : recorder.store->gops())
		if (gop.clip == clip->id && gop.samples > 0) gops.push_back(gop);
	if (last && *last > 0 && *last < 1'000'000 && !gops.empty()) {
		std::int64_t from = gops.back().end_us - *last * 1'000'000;
		std::erase_if(gops, [from](const auto &gop) { return gop.end_us <= from; });
	}
	if (gops.empty()) return res.text(404, "the recording is no longer there");

	auto file = make_file(clip->format, std::move(gops));
	if (!file) return res.text(500, "the recording cannot be written as MP4");
	auto d = std::make_shared<Download>();
	d->samples = std::move(file->samples);
	std::erase_if(recorder.downloads, [](const auto &w) { return w.expired(); });
	recorder.downloads.push_back(d);
	set_file_headers(res, file->created, "", file->size);
	res.done = true;
	if (req.method == "HEAD") return;
	res.stream = d->stream;
	auto session = auth::join_session(req, [weak = std::weak_ptr(d)] {
		if (auto d = weak.lock()) d->stream->abort();
	});
	d->stream->on_close = [session] { auth::leave_session(session); };
	d->queued = file->head.size();
	d->stream->write(std::move(file->head));
	loop::after(1ms, [d] { d->pump(); });
}

// GET /api/stream/recorder/saved/download?id=ID&part=N: a file of a saved crash.
void download_saved(http::Request &req, http::Response &res)
{
	auto part = number(req, "part");
	std::string id = req.query_value("id");
	if (!part || !saved::valid_id(id)) return res.text(404, "the recording is no longer there");
	res.pending = true;
	auto stream = std::make_shared<http::Stream>();
	auto revoked = std::make_shared<std::atomic<bool>>(false);
	auto session = auth::join_session(req, [stream, revoked] {
		revoked->store(true);
		stream->abort();
	});
	stream->on_close = [session] { auth::leave_session(session); };
	loop::blocking([request = req.id, head = req.method == "HEAD", headers = res.headers, id, part = *part, stream, revoked, session] {
		http::Response out;
		out.headers = headers;
		std::int64_t size = 0;
		int fd = saved::open_part({}, id, static_cast<std::size_t>(part), size);
		if (fd < 0) {
			out.text(404, "the recording is no longer there");
		} else {
			auto dash = id.find('-');
			std::int64_t at = std::strtoll(id.c_str(), nullptr, 10);
			set_file_headers(out, at, id.substr(dash) + "-" + std::to_string(part), static_cast<std::uint64_t>(size));
			out.done = true;
			if (!head) out.stream = stream;
		}
		bool sends = out.stream != nullptr;
		http::complete(request, std::move(out));
		if (sends)
			if (auto e = storage::pump_file(request, stream, revoked, fd, size, id)) log::warn("recorder: download of {}: {}", id, e.text);
		if (fd >= 0) ::close(fd);
		// A stream that was never attached never closes.
		loop::post([stream, session] {
			if (!stream->wsi_) auth::leave_session(session);
		});
	});
}

struct Deletion {
	std::string id;
};

// POST /api/stream/recorder/saved/delete {"id"}
void delete_saved(http::Request &req, http::Response &res)
{
	Deletion d;
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(d, req.body) || !saved::valid_id(d.id))
		return api::err(res, -1, "invalid arguments");
	if (recorder.save && recorder.save->id == d.id) return api::err(res, -2, "the recording is still being saved");
	res.pending = true;
	loop::blocking([request = req.id, headers = res.headers, id = d.id] {
		auto error = saved::remove({}, id);
		auto list = saved::list({});
		loop::post([request, headers, error, list = std::move(list)]() mutable {
			recorder.saved = std::move(list);
			http::Response out;
			out.headers = headers;
			if (error.empty()) api::send(out, 0, "success", status_json());
			else api::err(out, -3, error);
			http::complete(request, std::move(out));
		});
	});
}

} // namespace

void start()
{
	auto total = meminfo_kib("MemTotal");
	if (total >= large_memory_kib) {
		recorder.full_blocks = 128;
		recorder.reserve_kib = 128 * 1024;
	}
	storage::free_memory = [](std::uint64_t bytes) {
		struct Request {
			std::atomic<bool> claimed{false};
			std::promise<void> done;
		};
		auto request = std::make_shared<Request>();
		auto done = request->done.get_future();
		loop::post([bytes, request] {
			if (request->claimed.exchange(true)) return;
			recorder.give_up(bytes);
			request->done.set_value();
		});
		// The loop may be busy or have stopped. After the wait a request it has not begun is withdrawn: the image was
		// refused by then, and the recording must not be cut for it.
		if (done.wait_for(5s) == std::future_status::timeout && request->claimed.exchange(true)) done.wait();
	};
	recorder.settings = load_settings();
	recorder.signal_at = Clock::now();
	recorder.running = true;
	recorder.apply();
	hdmi::add_keep_capture([] { return recorder.settings.enabled && !recorder.held; });
	recorder.check();
	// What a stop during a save left goes, before a save of this run.
	loop::blocking([] {
		saved::clean({});
		list_saved();
	});
}

bool saves_crashes() { return recorder.settings.enabled && recorder.settings.save_crashes && !recorder.held; }

std::string save_crash(std::string_view message, Clock::time_point since)
{
	if (!saves_crashes() || !recorder.store || recorder.save) return {};
	std::int64_t at = std::chrono::duration_cast<std::chrono::microseconds>(since.time_since_epoch()).count();
	auto save = std::make_shared<Save>();
	save->id = saved::recording_id(wall_ms(at) / 1000, message == "screen.bsod" ? "bsod" : "panic");
	// A file for each clip: a stop screen often comes in another resolution.
	const auto &all = recorder.store->gops();
	for (std::size_t i = 0; i < all.size();) {
		std::vector<ClipStore::Gop> gops;
		auto id = all[i].clip;
		for (; i < all.size() && all[i].clip == id; i++)
			if (all[i].samples > 0 && all[i].end_us > at - saved_before_us && all[i].start_us < at + saved_after_us) gops.push_back(all[i]);
		const auto *clip = recorder.store->clip(id);
		if (gops.empty() || !clip) continue;
		// Recorded again after the screen was read: the crash is in the file before.
		if (!save->files.empty() && gops.front().start_us > at) break;
		if (auto file = make_file(clip->format, std::move(gops))) save->files.push_back(std::move(*file));
	}
	if (save->files.empty()) {
		log::warn("recorder: nothing of the crash was recorded");
		return {};
	}
	recorder.save = save;
	save->start();
	return save->id;
}

void give_way()
{
	recorder.busy_until = Clock::now() + busy_after;
	if (recorder.subscribed && !active_codec() && hdmi::viewer_count() == 0) recorder.leave();
}

void stop()
{
	recorder.running = false;
	recorder.leave();
	recorder.end_readers();
	recorder.store.reset();
}

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	router.add("GET", "/api/stream/recorder", auth::guarded([](http::Request &, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		api::send(res, 0, "success", status_json());
	}, admin));
	router.add("POST", "/api/stream/recorder", auth::guarded(change, admin));
	router.add("GET", "/api/stream/recorder/download", auth::guarded(download, admin));
	router.add("GET", "/api/stream/recorder/saved/download", auth::guarded(download_saved, admin));
	router.add("POST", "/api/stream/recorder/saved/delete", auth::guarded(delete_saved, admin));
}

} // namespace nkos::video::recorder
