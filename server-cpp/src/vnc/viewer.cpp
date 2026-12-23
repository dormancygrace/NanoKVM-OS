#include "vnc/viewer.hpp"

#include "api/response.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "input/control.hpp"
#include "input/hid.hpp"
#include "input/jiggler.hpp"
#include "input/ws.hpp"
#include "rustdesk/bridge_wire.hpp"
#include "system/failsafe.hpp"
#include "video/hdmi.hpp"
#include "video/mjpeg.hpp"
#include "video/parameter_sets.hpp"
#include "video/screen.hpp"
#include "video/source.hpp"

#include <openssl/rand.h>

#include <chrono>
#include <ctime>
#include <format>
#include <map>
#include <optional>

namespace nkos::vnc::viewer {

namespace {

using namespace std::chrono_literals;
namespace control = input::control;
namespace hid = input::hid;

// H.264 pictures waiting for the connection (a second at 60 fps), and their bytes; past either the viewer starts
// again at an IDR.
constexpr std::size_t max_pictures = 60, max_picture_bytes = 8 << 20;
// More than this waiting (about 200 ms at 60 fps) is a viewer that takes the stream late.
constexpr std::size_t lag_pictures = 12;
// Tile messages waiting, as for the page's viewers (video/mjpeg.cpp).
constexpr std::size_t max_tile_messages = 8;
// Mouse reports on their way to the computer; further moves wait, and only the newest of them goes.
constexpr int max_mouse_reports = 2;
// How often a viewer looks whether another way of sending the picture suits it (the codec was changed, the input
// is no longer too large for MJPEG).
constexpr auto choose_period = 2s;

enum class Mode { none, h264, jpeg };

struct Viewer : video::Subscriber, video::mjpeg::Sink, std::enable_shared_from_this<Viewer> {
	std::uint64_t id = 0;
	std::shared_ptr<Link> link;
	std::string address;
	bool encrypted = false, closed = false;
	std::time_t since = std::time(nullptr);

	// --- the picture ---
	rfb::Encodings encodings;
	Mode mode = Mode::none;
	bool want_key = true, lagging = false;
	int width = 0, height = 0;  // of the H.264 stream
	std::string refused;        // why there is no picture, logged once

	void choose();
	void leave();
	void refresh();
	bool reports_lag() const override { return true; }
	void frame(const video::Frame &frame) override;
	void ended() override;
	bool due() const override { return link->due; }
	bool behind() const override { return link->behind; }
	bool picture(const std::shared_ptr<std::vector<unsigned char>> &storage, const unsigned char *message,
	             std::size_t size, bool whole) override;

	// --- input ---
	std::string lease;  // empty: it does not have the input
	std::shared_ptr<control::ManualSession> manual;
	std::unique_ptr<hid::Lane> lane;
	rfb::Keyboard keyboard;
	rfb::Pointer pointer;
	bool relative_only = false;
	rustdesk::wire::RelativePointer relative;
	std::optional<rfb::Pointer::Event> last, waiting;
	int mouse_reports = 0;

	bool take_input();
	void drop_input();
	void events(const std::vector<Input> &list);
	void send_key(rfb::Report report);
	void send_pointer(const rfb::Pointer::Event &e);
	void send_mouse(control::ReportKind kind, rfb::Report report);
	void mouse_written();
};

std::map<std::uint64_t, std::shared_ptr<Viewer>> viewers;
bool ticking = false;
std::string keyboard_layout = "en";

void count_viewers()
{
	int n = 0;
	for (auto &[id, v] : viewers) n += v->mode == Mode::h264;
	video::hdmi::set_viewers("vnc", n);
}

int leds_of(const hid::LedStatus &s)
{
	if (!s.known) return -1;
	return (s.scroll_lock ? 1 : 0) | (s.num_lock ? 2 : 0) | (s.caps_lock ? 4 : 0);
}

void tick()
{
	if (viewers.empty()) {
		ticking = false;
		return;
	}
	auto now = viewers;  // choosing may end one
	for (auto &[id, v] : now) v->choose();
	loop::after(choose_period, tick);
}

// ---------------------------------------------------------------------------------------------------------------
// The picture

// The H.264 stream when the client decodes it and the device sends it (or would, to the next viewer), else JPEG:
// a VNC viewer does not change the codec of the others.
void Viewer::choose()
{
	if (closed) return;
	if (system::failsafe::video_disabled()) return leave();
	const auto codec = video::active_codec() ? video::active_codec() : video::effective_selected_codec();
	const bool h264 = encodings.h264 && codec == video::Codec::h264;
	std::string error;
	if (h264 && mode != Mode::h264) {
		// Joined before the JPEG capture is left, so that a refusal changes nothing.
		want_key = true;
		if (auto e = video::subscribe(this, video::Codec::h264)) {
			error = e->message;
		} else {
			if (mode == Mode::jpeg) video::mjpeg::remove_sink(this);
			mode = Mode::h264;
			lagging = false;
			link->clear();
			count_viewers();
			video::request_keyframe();
		}
	}
	if (mode == Mode::h264 && !h264) leave();
	if (mode == Mode::none && (encodings.tight || encodings.jpeg)) {
		link->clear();
		if (video::mjpeg::add_sink(shared_from_this())) mode = Mode::jpeg;
		else error = "MJPEG is not available for this input";
	}
	if (mode != Mode::none) error.clear();
	if (!error.empty() && error != refused) log::info("vnc: no picture for {} yet: {}", address, error);
	refused = error;
}

void Viewer::leave()
{
	auto was = std::exchange(mode, Mode::none);
	if (was == Mode::h264) {
		video::unsubscribe(this);
		count_viewers();
	} else if (was == Mode::jpeg) {
		video::mjpeg::remove_sink(this);
	}
	link->clear();
}

void Viewer::refresh()
{
	link->paused = false;
	if (link->starts()) return;  // on its way already
	if (mode == Mode::jpeg) {
		video::mjpeg::refresh_sink(this);
	} else if (mode == Mode::h264) {
		want_key = true;
		video::request_keyframe();
	}
}

void Viewer::frame(const video::Frame &f)
{
	if (f.result < 0) {
		// A picture the encoder could not hand over: the next ones refer to it.
		if (!std::exchange(want_key, true)) video::request_keyframe();
		return;
	}
	if (f.size == 0 || link->paused) return;
	Picture p{f.storage, f.data(), f.size, true};
	if (video::idr_picture(video::Codec::h264, f)) {
		int w = width, h = height;
		if (!video::h264_picture_size(f, w, h)) return;
		p.start = want_key || w != width || h != height || link->waiting() > 0;
		width = w;
		height = h;
	} else if (want_key) {
		if (lagging) video::report_lag(this);
		return;
	}
	p.width = static_cast<std::uint16_t>(width);
	p.height = static_cast<std::uint16_t>(height);
	if (link->push(std::move(p), max_pictures, max_picture_bytes)) {
		want_key = lagging = false;
		if (link->behind && link->waiting() > lag_pictures) video::report_lag(this);
		return;
	}
	link->clear();
	want_key = true;
	if (link->behind) {
		lagging = true;
		video::report_lag(this);
		video::request_keyframe();
	} else {
		// The client does not ask for pictures now (its window is hidden): it gets a new start when it does.
		link->paused = true;
	}
}

void Viewer::ended()
{
	mode = Mode::none;
	link->clear();
	// Not from inside the stream's own list of viewers.
	loop::post([self = weak_from_this()] {
		count_viewers();
		if (auto v = self.lock()) v->choose();
	});
}

bool Viewer::picture(const std::shared_ptr<std::vector<unsigned char>> &storage, const unsigned char *message,
                     std::size_t size, bool whole)
{
	if (size < 8) return false;
	auto le16 = [](const unsigned char *p) { return static_cast<std::uint16_t>(p[0] | p[1] << 8); };
	return link->push({storage, message, size, false, whole, le16(message + 4), le16(message + 6)}, max_tile_messages,
	                  max_picture_bytes);
}

// ---------------------------------------------------------------------------------------------------------------
// Keyboard and mouse

// Whether the viewer has the input, taking it when nobody does: no page of the web interface controls the computer,
// and neither does RustDesk or another VNC viewer. A page takes it back with its control button.
bool Viewer::take_input()
{
	if (!lease.empty()) return true;
	unsigned char raw[16];
	if (RAND_bytes(raw, sizeof raw) != 1) return false;
	std::string name;
	for (unsigned char b : raw) name += std::format("{:02x}", b);
	if (!input::ws::acquire_external_input(name, [self = weak_from_this()] {
		    if (auto v = self.lock()) v->drop_input();
	    }))
		return false;
	lease = name;
	manual = control::ManualSession::create();
	lane = std::make_unique<hid::Lane>();
	hid::open();
	auto functions = hid::input_functions();
	relative_only = functions.relative && !functions.absolute;
	relative = {};
	last.reset();
	log::info("vnc: {} controls the computer", address);
	return true;
}

void Viewer::drop_input()
{
	keyboard.clear();
	waiting.reset();
	last.reset();
	if (lease.empty()) return;
	auto old = std::exchange(lease, {});
	// Queued reports become invalid and everything held goes up before the input goes to another.
	manual->revoke();
	hid::release_all();
	manual->close();
	lane.reset();
	manual.reset();
	mouse_reports = 0;
	input::ws::release_external_input(old);
}

void Viewer::events(const std::vector<Input> &list)
{
	for (const Input &in : list) {
		if (closed) return;
		if (in.kind == Input::Kind::key) {
			// Only a press takes the input: the release of a key pressed elsewhere does not.
			if (lease.empty() && (!in.down || !take_input())) continue;
			auto leds = hid::led_status();
			for (auto &report : keyboard.key(in.down, in.keysym, in.scancode, leds.known && leds.caps_lock))
				send_key(std::move(report));
			continue;
		}
		auto e = pointer.event(in.buttons, in.x, in.y, in.width, in.height);
		if (!take_input()) continue;
		if (relative_only) relative.width = in.width, relative.height = in.height;
		const bool wheel = e.wheel || e.pan;
		if (last && !wheel && last->buttons == e.buttons) {
			if (last->x == e.x && last->y == e.y) continue;
			if (mouse_reports >= max_mouse_reports) {
				waiting = e;
				continue;
			}
		}
		send_pointer(e);
	}
}

void Viewer::send_key(rfb::Report report)
{
	auto kind = control::ReportKind::keyboard;
	const bool held = rustdesk::wire::report_held(rustdesk::wire::Kind::keyboard, report);
	auto reservation = manual->reserve(kind, held, true, [lease = lease](control::Mode mode) {
		return input::ws::allows_input_lease(lease) && control::allow_manual(mode);
	});
	if (!reservation) return;
	hid::Report r;
	r.data = std::move(report);
	r.reservation = reservation;
	r.reset = [session = manual](control::ReportKind k) { session->reset(k); };
	lane->keyboard(std::move(r));
	input::jiggler::note_input();
}

void Viewer::send_pointer(const rfb::Pointer::Event &e)
{
	waiting.reset();
	last = e;
	if (relative_only) {
		for (auto &report : relative.reports(e.buttons, e.x, e.y, e.wheel))
			send_mouse(control::ReportKind::relative_mouse, std::move(report));
		return;
	}
	send_mouse(control::ReportKind::absolute_mouse,
	           {e.buttons, static_cast<std::uint8_t>(e.x), static_cast<std::uint8_t>(e.x >> 8), static_cast<std::uint8_t>(e.y),
	            static_cast<std::uint8_t>(e.y >> 8), static_cast<std::uint8_t>(e.wheel), static_cast<std::uint8_t>(e.pan)});
}

void Viewer::send_mouse(control::ReportKind kind, rfb::Report report)
{
	const bool held = report[0] != 0, scrolls = report[report.size() - 2] || report.back();
	auto reservation = manual->reserve(kind, held, held || scrolls, [lease = lease](control::Mode mode) {
		return input::ws::allows_input_lease(lease) && control::allow_manual(mode);
	});
	if (!reservation) return;
	hid::Report r;
	r.data = std::move(report);
	r.reservation = reservation;
	r.reset = [session = manual](control::ReportKind k) { session->reset(k); };
	r.complete = [self = weak_from_this(), session = manual](bool) {
		if (auto v = self.lock(); v && v->manual == session) v->mouse_written();
	};
	mouse_reports++;
	lane->mouse(std::move(r));
	input::jiggler::note_input();
}

void Viewer::mouse_written()
{
	if (mouse_reports > 0) mouse_reports--;
	if (waiting && mouse_reports < max_mouse_reports) send_pointer(rfb::Pointer::Event(*waiting));
}

Viewer *find(std::uint64_t id)
{
	auto it = viewers.find(id);
	return it == viewers.end() ? nullptr : it->second.get();
}

} // namespace

void open(std::uint64_t id, std::shared_ptr<Link> link, std::string address, bool encrypted)
{
	static bool subscribed = false;
	if (!subscribed) {
		subscribed = true;
		hid::on_led_status([](const hid::LedStatus &s) {
			for (auto &[id, v] : viewers) {
				v->link->leds = leds_of(s);
				v->link->wake->signal();
			}
		});
	}
	auto v = std::make_shared<Viewer>();
	v->id = id;
	v->link = std::move(link);
	v->address = std::move(address);
	v->encrypted = encrypted;
	v->keyboard.layout = keyboard_layout;
	v->link->leds = leds_of(hid::led_status());
	log::info("vnc: {} connected{}", v->address, encrypted ? "" : " without encryption");
	viewers[id] = std::move(v);
	if (!std::exchange(ticking, true)) loop::after(choose_period, tick);
}

void close(std::uint64_t id)
{
	auto it = viewers.find(id);
	if (it == viewers.end()) return;
	auto v = std::move(it->second);
	viewers.erase(it);
	v->closed = true;
	v->drop_input();
	v->leave();
	log::info("vnc: {} disconnected", v->address);
	loop::post([v] {});  // a caller may still be inside it
}

void close_all()
{
	while (!viewers.empty()) close(viewers.begin()->first);
}

void set_encodings(std::uint64_t id, const rfb::Encodings &encodings)
{
	if (auto v = find(id)) {
		v->encodings = encodings;
		v->choose();
	}
}

void refresh(std::uint64_t id)
{
	if (auto v = find(id)) v->refresh();
}

void input(std::uint64_t id, const std::vector<Input> &events)
{
	if (auto v = find(id)) v->events(events);
}

void set_layout(const std::string &layout)
{
	keyboard_layout = layout;
	for (auto &[id, v] : viewers) v->keyboard.layout = layout;
}

std::pair<std::uint16_t, std::uint16_t> expected_size()
{
	auto [width, height] = video::capture_input_size();
	if (width <= 0 || height <= 0) return {1920, 1080};
	if (int limit = video::screen().height; limit > 0 && limit < height) {
		width = width * limit / height & ~1;
		height = limit;
	}
	return {static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height)};
}

std::string list_json()
{
	std::string out = "[";
	for (auto &[id, v] : viewers) {
		if (out.size() > 1) out += ',';
		const char *picture = v->mode == Mode::h264 ? "h264" : v->mode == Mode::jpeg ? "jpeg" : "";
		out += std::format(R"({{"address":{},"encrypted":{},"picture":"{}","control":{},"since":{}}})", api::quote(v->address),
		                   v->encrypted, picture, !v->lease.empty(), static_cast<long long>(v->since));
	}
	return out + "]";
}

} // namespace nkos::vnc::viewer
