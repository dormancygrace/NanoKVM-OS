#include "video/recorder.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"
#include "storage/go.hpp"
#include "system/failsafe.hpp"
#include "video/clip_store.hpp"
#include "video/hdmi.hpp"
#include "video/mp4.hpp"
#include "video/source.hpp"
#include "video/videogate.hpp"
#include "video/vision.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <ctime>
#include <format>
#include <fstream>
#include <optional>
#include <sstream>

namespace nkos::video::recorder {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

const std::string settings_file = "/etc/kvm/recorder.json";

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
// A download without progress for this long ends.
constexpr auto download_patience = 60s;
constexpr std::size_t download_window = 1u << 20, download_piece = 128u << 10;

struct Settings {
	bool enabled = false;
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

struct Recorder : Subscriber {
	Settings settings;
	bool held = false, running = false, subscribed = false;
	std::size_t full_blocks = 64;       // the size of the ring for this device
	std::int64_t reserve_kib = 48 * 1024;  // memory left to everything else
	std::unique_ptr<ClipStore> store;
	Codec codec = Codec::h265;
	std::string error;
	Clock::time_point signal_at{}, picture_at{}, shrunk_at{}, key_asked{};
	std::vector<std::weak_ptr<Download>> downloads;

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
	void apply();
	void end_downloads();
};

Recorder recorder;

// --- downloads ---

// One MP4 on its way to a browser. The ring keeps what it has yet to read; the recording goes on beside it.
struct Download : std::enable_shared_from_this<Download> {
	std::shared_ptr<http::Stream> stream = std::make_shared<http::Stream>();
	std::shared_ptr<ClipStore::Pin> pin;
	std::vector<ClipStore::Gop> gops;
	std::size_t gop = 0;
	std::uint64_t at = 0;  // the next sample's header in the ring
	std::uint64_t queued = 0, progress = 0;
	Clock::time_point progress_at = Clock::now();

	bool finished() const { return gop == gops.size(); }

	// Up to about a piece of samples, without their headers.
	std::string next()
	{
		std::string out;
		while (!finished() && out.size() < download_piece) {
			ClipStore::Header header;
			recorder.store->read(at, reinterpret_cast<unsigned char *>(&header), sizeof header);
			std::size_t had = out.size();
			out.resize(had + header.size);
			recorder.store->read(at + sizeof header, reinterpret_cast<unsigned char *>(out.data()) + had, header.size);
			at += sizeof header + header.size;
			if (at >= gops[gop].end && ++gop < gops.size()) at = gops[gop].begin;
			pin->from = at;
		}
		return out;
	}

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
		while (!finished() && queued - std::min(queued, stream->written()) < download_window) {
			// The recording was deleted meanwhile.
			if (!recorder.store || !recorder.store->holds(at)) return stream->abort();
			auto piece = next();
			queued += piece.size();
			stream->write(std::move(piece));
		}
		if (finished()) {
			pin.reset();
			return stream->end();
		}
		loop::after(10ms, [self = shared_from_this()] { self->pump(); });
	}
};

void Recorder::end_downloads()
{
	for (auto &weak : downloads)
		if (auto d = weak.lock(); d && !d->finished()) d->stream->abort();
	downloads.clear();
}

// --- recording ---

void Recorder::frame(const Frame &frame)
{
	if (!store || frame.result < 0 || frame.size == 0) {
		// A picture is missing: the next ones refer to it.
		if (store && frame.result < 0 && !store->wants_key()) store->interrupt();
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

	auto available = meminfo_kib("MemAvailable");
	bool starving = subscribed && vision::hdmi_signal_active() && now - picture_at > starving_patience;
	if (((available >= 0 && available < reserve_kib) || starving) && store->allocated() > least_blocks) {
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
	end_downloads();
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
	return std::format(R"({{"enabled":{},"held":{},"state":"{}","error":{},"capacity":{},"limit":{},"used":{},"bytes":{},"clips":[{}]}})",
	                   recorder.settings.enabled, recorder.held, state, api::quote(recorder.error), recorder.full_blocks * mib,
	                   recorder.store ? recorder.store->blocks() * mib : 0, recorder.store ? recorder.store->allocated() * mib : 0,
	                   bytes, clips);
}

struct Change {
	std::optional<bool> enabled, held, clear;
};

void change(http::Request &req, http::Response &res)
{
	Change c;
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(c, req.body)) return api::err(res, -1, "invalid arguments");
	if (c.enabled && *c.enabled != recorder.settings.enabled) {
		Settings next = recorder.settings;
		next.enabled = *c.enabled;
		if (!save_settings(next)) return api::err(res, -2, "the setting could not be saved");
		recorder.settings = next;
		recorder.apply();
	}
	if (recorder.settings.enabled) {
		if (c.clear.value_or(false)) {
			recorder.end_downloads();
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

// GET /api/stream/recorder/download?clip=ID[&last=SECONDS]: the clip, or its end, from a key picture on.
void download(http::Request &req, http::Response &res)
{
	auto id = number(req, "clip");
	auto last = number(req, "last");
	const auto *clip = id && recorder.store ? recorder.store->clip(static_cast<std::uint64_t>(*id)) : nullptr;
	if (!clip) return res.text(404, "the recording is no longer there");
	auto d = std::make_shared<Download>();
	for (const auto &gop : recorder.store->gops())
		if (gop.clip == clip->id && gop.samples > 0) d->gops.push_back(gop);
	if (last && *last > 0 && *last < 1'000'000 && !d->gops.empty()) {
		std::int64_t from = d->gops.back().end_us - *last * 1'000'000;
		std::erase_if(d->gops, [from](const auto &gop) { return gop.end_us <= from; });
	}
	if (d->gops.empty()) return res.text(404, "the recording is no longer there");

	mp4::Track track;
	track.format = clip->format;
	std::uint64_t bytes = 0;
	for (const auto &gop : d->gops) {
		track.gop_samples.push_back(gop.samples);
		recorder.store->samples(gop, [&](const ClipStore::Sample &s) { track.samples.push_back({s.size, s.at_us}); });
		bytes += gop.bytes;
	}
	track.end_us = d->gops.back().end_us;
	track.created = wall_ms(d->gops.front().start_us) / 1000;
	auto head = mp4::file_head(track);
	if (!head) return res.text(500, "the recording cannot be written as MP4");

	d->at = d->gops.front().begin;
	d->pin = recorder.store->pin(d->at);
	std::erase_if(recorder.downloads, [](const auto &w) { return w.expired(); });
	recorder.downloads.push_back(d);
	std::time_t at = track.created;
	std::tm local{};
	::localtime_r(&at, &local);
	char name[64];
	std::strftime(name, sizeof name, "nanokvm-%Y%m%d-%H%M%S.mp4", &local);
	res.content_type = "video/mp4";
	res.set_header("Content-Disposition", storage::go::format_media_type("attachment", "filename", name));
	res.set_header("X-Content-Type-Options", "nosniff");
	res.set_header("Cache-Control", "no-store");
	res.set_header("Content-Length", std::to_string(head->size() + bytes));
	res.done = true;
	if (req.method == "HEAD") return;
	res.stream = d->stream;
	auto session = auth::join_session(req, [weak = std::weak_ptr(d)] {
		if (auto d = weak.lock()) d->stream->abort();
	});
	d->stream->on_close = [session] { auth::leave_session(session); };
	d->queued = head->size();
	d->stream->write(std::move(*head));
	loop::after(1ms, [d] { d->pump(); });
}

} // namespace

void start()
{
	auto total = meminfo_kib("MemTotal");
	if (total >= large_memory_kib) {
		recorder.full_blocks = 128;
		recorder.reserve_kib = 128 * 1024;
	}
	recorder.settings = load_settings();
	recorder.signal_at = Clock::now();
	recorder.running = true;
	recorder.apply();
	hdmi::add_keep_capture([] { return recorder.settings.enabled && !recorder.held; });
	recorder.check();
}

void give_way()
{
	if (recorder.subscribed && !active_codec() && hdmi::viewer_count() == 0) recorder.leave();
}

void stop()
{
	recorder.running = false;
	recorder.leave();
	recorder.end_downloads();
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
}

} // namespace nkos::video::recorder
