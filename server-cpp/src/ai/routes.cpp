// The AI families on the server: the routes of router/control.go, router/mcp.go and the agent's, and what
// their services use of the rest of the server (HID lanes, capture leases and JPEG reads, screen text, the host's
// state, virtual media, Wake-on-LAN, the BMC's power logic) and the agent's chat socket.

#include "ai/routes.hpp"

#include "ai/capture.hpp"
#include "ai/control_routes.hpp"
#include "ai/json.hpp"
#include "ai/mcp.hpp"
#include "ai/agent.hpp"
#include "api/response.hpp"
#include "auth/session.hpp"
#include "bmc/config.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "config/config.hpp"
#include "http/server.hpp"
#include "http/websocket.hpp"
#include "input/control.hpp"
#include "input/hid.hpp"
#include "network/network.hpp"
#include "storage/storage.hpp"
#include "notify/notify.hpp"
#include "system/computer_log.hpp"
#include "system/serial_console.hpp"
#include "usb/host_sensors.hpp"
#include "video/camera.hpp"
#include "video/hdmi.hpp"
#include "video/screen.hpp"
#include "video/screen_text.hpp"
#include "video/screen_watch.hpp"
#include "video/vision.hpp"

#include <arpa/inet.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <future>
#include <netdb.h>
#include <openssl/crypto.h>
#include <poll.h>
#include <set>
#include <tuple>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace nkos::ai {

namespace control = input::control;
namespace hid = input::hid;

namespace {

// Runs fn on the loop thread and waits for its result (from a blocking thread).
template <typename F>
auto on_loop(F fn) -> decltype(fn())
{
	using R = decltype(fn());
	std::promise<R> promise;
	auto future = promise.get_future();
	loop::post([&] {
		if constexpr (std::is_void_v<R>) {
			fn();
			promise.set_value();
		} else {
			promise.set_value(fn());
		}
	});
	return future.get();
}

// --- HID ---

struct GadgetHid : HidSink {
	// One lane for the AI clients' reports (never destroyed: its close would release what it holds at exit).
	hid::Lane &lane()
	{
		static auto *l = new hid::Lane;
		return *l;
	}
	hid::Report report(const std::vector<std::uint8_t> &data, const std::shared_ptr<control::Cancel> &operation)
	{
		hid::Report r;
		r.data = data;
		if (operation) {
			r.reservation = control::Reservation::for_operation(operation);
			r.complete_reservation = false;
		}
		return r;
	}
	void push(HidDevice d, hid::Report r)
	{
		if (d == HidDevice::keyboard) lane().keyboard(std::move(r));
		else if (d == HidDevice::media) lane().media(std::move(r));
		else lane().mouse(std::move(r));
	}
	bool write(HidDevice d, const std::vector<std::uint8_t> &data, const std::shared_ptr<control::Cancel> &operation, std::string &error) override
	{
		return send(d, data, operation, nullptr, error);
	}
	HidWrite write_checked(HidDevice d, const std::vector<std::uint8_t> &data, const std::shared_ptr<control::Cancel> &operation,
	                       std::string &error) override
	{
		auto outcome = std::make_shared<std::atomic<hid::Outcome>>(hid::Outcome::none);
		if (send(d, data, operation, outcome, error)) return HidWrite::written;
		switch (outcome->load()) {
		case hid::Outcome::off:
			error = std::string(d == HidDevice::keyboard ? "the USB keyboard" : "the USB mouse") + " is off in the USB settings: nothing is sent";
			return HidWrite::off;
		case hid::Outcome::refused:
			error = "the operation was cancelled before the report was written";
			return HidWrite::refused;
		case hid::Outcome::dropped:
			error = "an earlier report was not written; this one was discarded";
			return HidWrite::dropped;
		// Known not to have reached the computer: nothing of this report was sent (the error names the device and
		// the step that timed out).
		case hid::Outcome::not_read: return HidWrite::not_read;
		// The HID transport has no such key, button or wheel: nothing was sent (the error says what is missing).
		case hid::Outcome::unsupported: return HidWrite::off;
		default: return HidWrite::failed;
		}
	}
	bool send(HidDevice d, const std::vector<std::uint8_t> &data, const std::shared_ptr<control::Cancel> &operation,
	          std::shared_ptr<std::atomic<hid::Outcome>> outcome, std::string &error)
	{
		auto r = report(data, operation);
		r.outcome = std::move(outcome);
		// The failure detail only describes a failed write; it does not change how the report is handled.
		auto failure = std::make_shared<hid::Failure>();
		r.failure = failure;
		auto done = std::make_shared<std::promise<bool>>();
		auto future = done->get_future();
		r.complete = [done](bool ok) { done->set_value(ok); };
		push(d, std::move(r));
		if (future.get()) return true;
		if (!failure->what.empty()) error = failure->what;
		else if (hid::backend())
			error = "write to the external HID transport failed";
		else
			error = d == HidDevice::keyboard   ? "write /dev/hidg0 failed"
			        : d == HidDevice::relative ? "write /dev/hidg1 failed"
			        : d == HidDevice::media    ? "write media key to /dev/hidg2 failed"
			                                   : "write /dev/hidg2 failed";
		return false;
	}
	void post(HidDevice d, std::vector<std::uint8_t> data) override { push(d, report(data, nullptr)); }
};

GadgetHid &gadget()
{
	static GadgetHid g;
	return g;
}

std::string release_hid()
{
	hid::release_all();
	return {};
}

// For the agent: the devices it wrote to, waited for, with the outcome ("" when the releases are written).
std::string release_hid_wait(bool keyboard, bool relative, bool absolute)
{
	return hid::release_wait({keyboard, relative, absolute}, std::chrono::seconds(3));
}

// --- Capture ---

// One read at a time through the leases (hdmiCaptureReadSlot).
std::timed_mutex read_slot;

// AcquireHdmiCaptureLeaseForRead: the capture kept running, the wait for a resumed capture's first frame, the one
// read slot, and whether the next picture is stale.
struct ReadLease : capture::Lease, agent::Platform::ReadLease {
	std::shared_ptr<video::hdmi::Lease> lease;
	bool needs_fresh = false, slot = false;
	~ReadLease() override
	{
		if (slot) read_slot.unlock();
		if (lease) loop::post([l = std::move(lease)]() mutable { l.reset(); });
	}
	bool claim_fresh() override
	{
		if (!needs_fresh) return false;
		return on_loop([] { return video::hdmi::claim_fresh_frame(); });
	}
	// until: the caller's deadline. A capture that is not ready by then, or a read slot that is not free by then,
	// gives no lease (and the capture lease taken here is given back).
	static std::unique_ptr<ReadLease> acquire(const control::Cancel *cancel, std::optional<std::chrono::steady_clock::time_point> until = {})
	{
		auto l = std::make_unique<ReadLease>();
		auto ready = on_loop([&] {
			l->lease = std::make_shared<video::hdmi::Lease>();
			return l->lease->ready_at();
		});
		if (until && ready >= *until) return nullptr;
		auto wait = ready - std::chrono::steady_clock::now();
		if (wait > std::chrono::steady_clock::duration::zero()) {
			if (cancel && !cancel->sleep(wait)) return nullptr;
			if (!cancel) std::this_thread::sleep_for(wait);
		}
		if (until) {
			if (!read_slot.try_lock_until(*until)) return nullptr;
		} else {
			read_slot.lock();
		}
		l->slot = true;
		l->needs_fresh = on_loop([] { return video::hdmi::needs_fresh_frame(); });
		return l;
	}
};

int read_screenshot(std::uint16_t width, std::uint16_t height, std::uint16_t quality, std::string &jpeg)
{
	auto done = std::make_shared<std::promise<std::pair<int, std::string>>>();
	auto future = done->get_future();
	loop::post([=] {
		video::vision::read_screenshot(width, height, quality, [done](video::vision::Jpeg j) {
			std::string data;
			if (j.storage && j.size) data.assign(reinterpret_cast<const char *>(j.storage->data() + j.offset), j.size);
			done->set_value({j.result, std::move(data)});
		});
	});
	auto [result, data] = future.get();
	jpeg = std::move(data);
	return result;
}

void stream_size(std::uint16_t &width, std::uint16_t &height, std::uint16_t &quality)
{
	auto s = on_loop([] {
		video::check_screen();
		return video::screen();
	});
	width = s.width;
	height = s.height;
	quality = s.quality;
	// Keep 0x0 for native size. libkvm chooses it under the capture geometry lease.
}

// --- Screen text (kvmcapture.textReader) ---

bool read_text(const std::string &language, const std::optional<mcp::ScreenBox> &area, mcp::ScreenText &out, std::string &error)
{
	video::screen_text::Request req;
	req.language = language;
	if (area) req.crop = std::array<double, 4>{area->x, area->y, area->w, area->h};
	auto done = std::make_shared<std::promise<video::screen_text::Reply>>();
	auto future = done->get_future();
	loop::post([req, done] { video::screen_text::read(req, [done](video::screen_text::Reply r) { done->set_value(std::move(r)); }); });
	auto reply = future.get();
	if (reply.code != 0) {
		error = reply.code == -1 ? "reading the screen text needs the models of a language (Settings > AI > Text recognition)" : reply.message;
		return false;
	}
	double w = reply.width, h = reply.height;
	out.language = reply.language;
	out.width = reply.width;
	out.height = reply.height;
	out.text = video::screen_text::lines(reply.boxes);
	out.pieces_null = false;
	for (const auto &b : reply.boxes) out.pieces.push_back({b.text, b.score, {b.x / w, b.y / h, b.w / w, b.h / h}});
	return true;
}

// --- The host's state (kvmcapture.hostStatus) ---

mcp::HostState host_status()
{
	mcp::HostState s;
	bmc::AtxState atx;
	auto e = bmc::board_atx().state(atx);
	s.power_button = atx.power_button;
	s.reset_button = atx.reset_button;
	s.known = atx.power_led && !e;
	s.on = atx.power_on && !e;
	s.disk_activity = atx.hdd;
	if (e) s.power_error = e.text;
	// A capture stopped without viewers, or a receiver that starts, sees no signal, whatever the computer sends.
	ReadLease awake;
	std::this_thread::sleep_until(on_loop([&] {
		if (!video::hdmi::idle_stopped() && !video::hdmi::receiver_waking()) return std::chrono::steady_clock::time_point{};
		awake.lease = std::make_shared<video::hdmi::Lease>();
		return awake.lease->ready_at();
	}));
	auto [capture, signal, leds] = on_loop([] { return std::tuple{!video::hdmi::disabled(), video::vision::hdmi_signal_active(), hid::led_status()}; });
	s.capture = capture;
	s.signal = signal;
	s.keys_known = leds.known;
	s.caps_lock = leds.caps_lock;
	s.num_lock = leds.num_lock;
	s.scroll_lock = leds.scroll_lock;
	s.keyboard_protocol = hid::capabilities().keyboard_protocol;
	return s;
}

mcp::Devices &mcp_devices()
{
	static mcp::Devices d = [] {
		mcp::Devices x;
		x.hid = &gadget();
		x.capture = [](int quality, std::optional<int> timeout, std::string &error) {
			capture::Source src;
			src.read = read_screenshot;
			src.screen = [](std::uint16_t &w, std::uint16_t &h) {
				std::uint16_t q;
				stream_size(w, h, q);
			};
			src.lease = []() -> std::unique_ptr<capture::Lease> { return ReadLease::acquire(nullptr); };
			return capture::snapshot(src, quality, timeout, error);
		};
		x.text_available = [] { return on_loop([] { return video::screen_text::available(); }); };
		x.text_languages = [] { return video::screen_text::language_names(); };
		x.read_text = read_text;
		x.host_status = host_status;
		x.power = [](const std::string &action) {
			std::string error;
			auto config = bmc::load(bmc::config_path, error);
			if (!error.empty()) log::error("BMC settings: {}", error);
			bmc::Power power(bmc::board_atx(), std::chrono::seconds(config.hold_seconds), "MCP");
			auto e = power.act(action);
			return e ? e.text : std::string();
		};
		x.media_images = [](std::string &error) { return storage::images(error); };
		x.keyboard_keys = [] { return hid::capabilities().keyboard; };
		x.media_keys = [] { return hid::capabilities().media; };
		x.media_mounted = [](bool &cdrom, std::string &error) { return storage::mounted_image_file(cdrom, error); };
		x.media_mount = [](const std::string &name, bool cdrom) { return storage::mount_image_file(name, cdrom); };
		x.wake = [](const std::string &mac, const std::string &iface) {
			std::string message;
			return network::wake("", mac, iface, message) == 0 ? std::string() : message;
		};
		// The screen as the classifier and a waiting tool see it: asked on the loop, answered there, waited for
		// here (a blocking thread).
		x.screen_state_available = [] { return on_loop([] { return video::screen_watch::classifier_installed(); }); };
		x.screen_state = [](std::string &cls, double &score, std::string &error, const std::function<bool()> &cancelled) {
			auto done = std::make_shared<std::promise<std::pair<std::optional<video::screen_watch::Verdict>, std::string>>>();
			auto future = done->get_future();
			// Set when this call stops waiting: the read then takes no further try (video/screen_watch.hpp).
			auto left = std::make_shared<std::atomic<bool>>(false);
			loop::post([done, left] {
				video::screen_watch::classify_now(
					[done](std::optional<video::screen_watch::Verdict> v, std::string e) { done->set_value({std::move(v), std::move(e)}); },
					{.until = std::nullopt, .given_up = left});
			});
			// (a read that the capture already has and the classifier finish by themselves; their answer then
			// goes nowhere)
			while (future.wait_for(std::chrono::milliseconds(100)) != std::future_status::ready)
				if ((cancelled && cancelled()) || loop::stopping()) {
					left->store(true);
					error = "cancelled";
					return false;
				}
			auto [verdict, why] = future.get();
			if (!verdict) {
				error = why;
				return false;
			}
			cls = verdict->cls;
			score = verdict->score;
			return true;
		};
		x.camera_snapshot = [](int quality, int timeout_ms, mcp::Devices::CameraPicture &out, std::string &error,
		                       const std::function<bool()> &cancelled) {
			auto done = std::make_shared<std::promise<std::pair<video::camera::Picture, std::string>>>();
			auto future = done->get_future();
			auto id = std::make_shared<std::uint64_t>(0);  // loop thread
			// The caller's time counts from here, the wait for the loop thread included; left: the call stopped.
			auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
			auto left = std::make_shared<std::atomic<bool>>(cancelled && cancelled());
			loop::post([done, id, left, quality, deadline] {
				*id = video::camera::snapshot(quality, deadline, left, [done](video::camera::Picture p, std::string e) {
					done->set_value({std::move(p), std::move(e)});
				});
			});
			// A stopped call starts no camera (a request that has not reached the loop thread sees left) and takes
			// its request off the camera: no picture is taken for it.
			// So does one whose time is up, at that time, whatever the loop thread is doing: a picture that comes
			// after it is not returned.
			auto stopped = [&] {
				bool late = std::chrono::steady_clock::now() >= deadline;
				if (!late && !(cancelled && cancelled()) && !loop::stopping()) return false;
				left->store(true);
				loop::post([id] {
					if (*id) video::camera::cancel_snapshot(*id);
				});
				error = late ? "no picture from the camera in time" : "cancelled";
				return true;
			};
			while (future.wait_until(std::min(deadline, std::chrono::steady_clock::now() + std::chrono::milliseconds(100))) !=
			       std::future_status::ready)
				if (stopped()) return false;
			// The picture and the stop, or the end of the time, may come together: such a call gets no picture.
			if (stopped()) return false;
			auto [picture, why] = future.get();
			if (!why.empty()) {
				error = why;
				return false;
			}
			out.jpeg = std::move(picture.jpeg);
			out.width = picture.width;
			out.height = picture.height;
			return true;
		};
		x.screen_thumb = [](std::vector<unsigned char> &thumb, std::string &error, std::chrono::steady_clock::time_point until,
		                    const std::function<bool()> &cancelled) {
			auto done = std::make_shared<std::promise<std::pair<std::optional<video::screen_watch::Planes>, std::string>>>();
			auto future = done->get_future();
			// The caller's time and its cancellation hold for the read itself as well: past them it holds no
			// capture lease and tries no more (video/screen_watch.hpp).
			auto left = std::make_shared<std::atomic<bool>>(false), short_of_time = std::make_shared<std::atomic<bool>>(false);
			loop::post([done, until, left, short_of_time] {
				video::screen_watch::thumb_now(
					[done](std::optional<video::screen_watch::Planes> t, std::string e) { done->set_value({std::move(t), std::move(e)}); },
					{.until = until, .given_up = left, .out_of_time = short_of_time});
			});
			// And here: a read can take seconds (a capture that is waking), and its picture, when it comes after
			// them, goes nowhere.
			using Clock = std::chrono::steady_clock;
			while (future.wait_until(std::min(until, Clock::now() + std::chrono::milliseconds(50))) != std::future_status::ready)
				if (Clock::now() >= until || (cancelled && cancelled()) || loop::stopping()) {
					left->store(true);
					return mcp::Devices::Thumb::late;
				}
			auto [picture, why] = future.get();
			if (!picture) {
				// No picture because this call's time was too short for the capture (warming up, busy for a
				// moment): the wait timed out, the screen is not at fault.
				if (short_of_time->load()) return mcp::Devices::Thumb::late;
				error = why;
				return mcp::Devices::Thumb::failed;
			}
			thumb = std::move(*picture);
			return mcp::Devices::Thumb::ok;
		};
		x.host_sensors = [](bool &on) { return usb::host_sensors_status(on); };
		x.computer_log = system::computer_log::for_assistant;
		x.thumb_width = video::screen_watch::thumb_width;
		x.thumb_height = video::screen_watch::thumb_height;
		x.set_capture = [](bool on) { return on_loop([on] { return video::hdmi::set_capture(on); }); };
		x.serial_available = [] { return system::serial_console::port_present(); };
		x.serial = [](const std::string &send, int wait_ms, const std::function<bool()> &cancelled) {
			auto r = system::serial_console::exchange(send, std::chrono::milliseconds(wait_ms), 8192,
			                                          [&] { return (cancelled && cancelled()) || loop::stopping(); });
			return mcp::Devices::SerialReply{r.state, r.text, r.prompt, r.truncated};
		};
		x.notify = [](const std::string &subject, const std::string &text) -> std::string {
			// The channels choose their events: the assistant's messages are an event of their own.
			if (!notify::wants(notify::kind_agent))
				return "no notification channel takes the assistant's messages: the user adds them to a channel (Settings > Notifications)";
			notify::Event e;
			e.kind = std::string(notify::kind_agent);
			e.message = "agent.message";
			e.vars = {{"subject", subject}};
			e.details = text;
			e.time = std::chrono::system_clock::now();
			notify::emit(std::move(e));
			return {};
		};
		return x;
	}();
	return d;
}

// The web page's end of the relay: a WebSocket of the server, used from any thread through the loop.
struct Downstream : agent::Link {
	struct State {
		http::WebSocket *ws = nullptr;  // loop thread
		std::atomic<bool> open{true};
	};
	std::shared_ptr<State> state = std::make_shared<State>();
	bool binary = false;  // the page said so when it opened the socket (binary=1); set before the socket is used
	bool takes_bytes() const override { return binary; }
	// The messages are made here, on the caller's thread: the one copy of the data on its way to the socket.
	bool send_text(const std::string &data) override
	{
		if (!state->open) return false;
		loop::post([s = state, message = http::make_message(data, false)] {
			if (s->open && s->ws && !s->ws->closing()) s->ws->send(message);
		});
		return true;
	}
	// One job of the loop queues both: tool calls end on several threads at once, and two jobs would let another
	// call's text come between a text and its bytes (the page pairs them by their order).
	bool send_with_bytes(const std::string &text, std::string_view bytes) override
	{
		if (!state->open) return false;
		loop::post([s = state, head = http::make_message(text, false), body = http::make_message(bytes, true)] {
			if (!s->open || !s->ws || s->ws->closing()) return;
			s->ws->send(head);
			if (!s->ws->closing()) s->ws->send(body);
		});
		return true;
	}
	void close(int code, const std::string &reason) override
	{
		state->open = false;
		loop::post([s = state, code, reason] {
			if (s->ws && !s->ws->closing()) s->ws->close(code, reason);
		});
	}
};

// One relay's work in order on a thread of its own (the agent's setup may wait). The thread
// ends after the jobs queued before the relay went away.
class Serial {
public:
	Serial() : q_(std::make_shared<Queue>())
	{
		std::thread([q = q_] {
			for (;;) {
				std::function<void()> job;
				{
					std::unique_lock lock(q->mu);
					q->cv.wait(lock, [&] { return q->stop || !q->jobs.empty(); });
					if (q->jobs.empty()) return;
					job = std::move(q->jobs.front());
					q->jobs.pop_front();
				}
				job();
			}
		}).detach();
	}
	~Serial()
	{
		{
			std::lock_guard lock(q_->mu);
			q_->stop = true;
		}
		q_->cv.notify_all();
	}
	void post(std::function<void()> job)
	{
		{
			std::lock_guard lock(q_->mu);
			q_->jobs.push_back(std::move(job));
		}
		q_->cv.notify_one();
	}

private:
	struct Queue {
		std::mutex mu;
		std::condition_variable cv;
		std::deque<std::function<void()>> jobs;
		bool stop = false;
	};
	std::shared_ptr<Queue> q_;
};

struct Relay : http::WsHandler, std::enable_shared_from_this<Relay> {
	std::shared_ptr<agent::ChatConn> session;
	std::shared_ptr<Downstream> downstream = std::make_shared<Downstream>();
	std::shared_ptr<Serial> serial = std::make_shared<Serial>();
	// The loop is the sole producer; the serial worker releases the budget after each send.
	// Count the write in progress and messages waiting behind the dial, including empty ones.
	static constexpr std::size_t max_queued_messages = 64;
	std::atomic<std::size_t> queued_messages{0}, queued_bytes{0};
	// Whether closed() came. A relay whose upgrade never established (the response could not be written) gets
	// neither opened() nor closed(): its admission, with the session lock it claimed, is given back when it goes.
	bool ended = false;
	~Relay() override
	{
		if (!ended && session) agent::downstream_closed(session, 1006, "the connection was not established");
	}

	void opened(http::WebSocket &ws) override
	{
		ws.max_message = static_cast<std::size_t>(agent::max_message_bytes);
		ws.ping_period = std::chrono::seconds(agent::ping_interval_ms / 1000);
		// Three pings may go unanswered. With the default (30 s, the ping period itself) a chat with nothing to say
		// was closed whenever a pong was not back before the next ping was due.
		ws.read_timeout = 3 * ws.ping_period;
		downstream->state->ws = &ws;
		agent::set_downstream(session, downstream);
		auto self = shared_from_this();
		serial->post([self] {
			if (!self->downstream->state->open) return;
			// A failed setup closes the page's socket itself (connect_agent closes the connection with its code).
			if (agent::connect_agent(self->session) != 0) return;
			if (self->downstream->state->open) agent::attach_downstream(self->session, self->downstream);
		});
	}
	void received(http::WebSocket &ws, std::string_view data, bool binary) override
	{
		if (!downstream->state->open || ws.closing()) return;
		if (queued_messages >= max_queued_messages || data.size() > ws.max_message - queued_bytes.load()) {
			downstream->state->open = false;
			ws.close(1013, "agent send queue full");
			return;
		}
		++queued_messages;
		queued_bytes += data.size();
		serial->post([self = shared_from_this(), message = std::string(data), binary] {
			if (self->downstream->state->open) agent::downstream_message(self->session, message, binary);
			self->queued_bytes -= message.size();
			--self->queued_messages;
		});
	}
	void closed(http::WebSocket &ws) override
	{
		ended = true;
		downstream->state->ws = nullptr;
		downstream->state->open = false;
		int code = ws.close_code_;
		std::string reason = ws.close_reason_;
		serial->post([id = session, code, reason] { agent::downstream_closed(id, code, reason); });
	}
};

// The socket of a deleted chat: closed at once with code_chat_deleted.
struct DeletedChat : http::WsHandler {
	void opened(http::WebSocket &ws) override { ws.close(agent::code_chat_deleted, "session deleted"); }
};

void setup_platform()
{
	auto &p = agent::platform();
	p.hid = &gadget();
	p.read_screenshot = read_screenshot;
	p.screen = stream_size;
	p.read_lease = [](const control::Cancel &cancel, std::optional<std::chrono::steady_clock::time_point> until) -> std::unique_ptr<agent::Platform::ReadLease> {
		return ReadLease::acquire(&cancel, until);
	};
	p.task_lease = [] {
		auto lease = on_loop([] { return std::make_shared<video::hdmi::Lease>(); });
		return std::function<void()>([lease]() mutable { loop::post([l = std::move(lease)]() mutable { l.reset(); }); });
	};
	p.after = [](std::chrono::milliseconds delay, std::function<void()> fn) {
		auto cancelled = std::make_shared<std::atomic<bool>>(false);
		loop::post([delay, fn, cancelled] {
			loop::after(delay, [fn, cancelled] {
				if (!*cancelled) loop::work(fn);
			});
		});
		return std::function<void()>([cancelled] { *cancelled = true; });
	};
	p.release_hid = release_hid_wait;
	p.serve_loop = loop::turn;
	p.tools = &mcp_devices();
	p.capture_enabled = [] { return on_loop([] { return !video::hdmi::disabled(); }); };
	p.http_port = config::get().port.http;
}

// --- Routes ---

const http::Router *routes_router = nullptr;

// The loopback routes: a loopback caller with the internal token (CheckLoopbackInternalToken).
bool internal_caller(const http::Request &req)
{
	std::string addr = req.peer;
	if (!addr.empty() && addr.front() == '[') addr = addr.substr(1, addr.find(']') - 1);
	if (addr.rfind("::ffff:", 0) == 0) addr = addr.substr(7);
	bool loopback = addr == "::1" || addr.rfind("127.", 0) == 0;
	if (!loopback) return false;
	std::string token, error;
	if (!agent::internal_token(token, error) || token.empty()) return false;
	std::string provided = req.header(agent::internal_token_header);
	return provided.size() == token.size() && CRYPTO_memcmp(provided.data(), token.data(), token.size()) == 0;
}

// The headers the AI handlers read, kept for the blocking pool (the connection's headers are the loop's).
http::Request detach(const http::Request &req)
{
	return req.detached({"content-type", "authorization", "accept", "origin", "sec-fetch-site", "mcp-protocol-version", "last-event-id",
	                     "mcp-method", "mcp-name", "host", "x-nanokvm-agent-session", "x-nanokvm-internal-token"});
}

http::Handler blocking(void (*handler)(http::Request &, http::Response &))
{
	return [handler](http::Request &req, http::Response &res) {
		http::defer(req, res, [copy = detach(req), handler](http::Response &out) mutable { handler(copy, out); });
	};
}

void serve_mcp(http::Request &req, http::Response &res)
{
	mcp::HttpRequest r;
	r.method = req.method;
	r.body = req.body;
	r.body_over_limit = req.body_over_limit;
	r.plain_http = !req.tls;
	r.host = req.header("host");
	r.header = [&req](std::string_view n) { return req.header(n); };
	r.header_values = [&req](std::string_view n) { return req.header_values(n); };
	std::string peer = req.peer;
	r.loopback = peer == "::1" || peer.rfind("127.", 0) == 0 || peer.rfind("::ffff:127.", 0) == 0;
	auto answer = mcp::serve(r, mcp_devices());
	res.status = answer.status;
	res.content_type = answer.content_type;
	if (!answer.allow.empty()) res.set_header("Allow", answer.allow);
	if (!answer.cache_control.empty()) res.set_header("Cache-Control", answer.cache_control);
	res.body = std::move(answer.body);
	res.done = true;
}

} // namespace

void mcp::add_routes(http::Router &router)
{
	// Load the saved routing hint before the listeners start.
	Config config;
	std::string error;
	if (!load_config(config, error)) log::error("failed to load MCP config: {}", error);
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/mcp/config", auth::guarded(blocking(get_config), admin));
	router.add("POST", "/api/mcp/config", auth::guarded(blocking(set_config), admin));
	router.add("POST", "/api/mcp/key/regenerate", auth::guarded(blocking(regenerate_key), admin));
	router.add("POST", "/api/mcp/host-control", auth::guarded(blocking(set_host_control_route), admin));
	router.add("POST", "/api/mcp/plain-http", auth::guarded(blocking(set_plain_http_route), admin));
	for (const char *method : {"GET", "POST", "PUT", "PATCH", "HEAD", "OPTIONS", "DELETE", "CONNECT", "TRACE"})
		router.add(method, "/api/mcp", blocking(serve_mcp));
}

void control_routes::add_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/ai/control/status", auth::guarded(status, admin));
	router.add("PUT", "/api/ai/control/mode", auth::guarded(blocking(set_mode), admin));
}

bool route_plain_http(const http::Request &request)
{
	return request.path == "/api/mcp" && mcp::plain_http_routable();
}

bool plain_http(const http::Request &request, http::Response &response)
{
	// router.LoopbackHTTPAllowedPaths: a loopback caller with the internal token reaches them over plain HTTP.
	static const std::set<std::string> paths = {"/api/agent/mcp"};
	if (!routes_router || !paths.count(request.path) || !internal_caller(request)) return false;
	auto &req = const_cast<http::Request &>(request);
	routes_router->dispatch(req, response);
	if (!response.pending) routes_router->finished(req, response);
	return true;
}

bool ensure_internal_token()
{
	std::string token, error;
	if (agent::internal_token(token, error)) return true;
	log::error("failed to initialize the agent internal token: {}", error);
	return false;
}

void add_routes(http::Router &router)
{
	setup_platform();
	control_routes::release_hid = release_hid;
	auto &h = mcp::hooks();
	h.preempt_agent = agent::preempt_control_leases_for_mcp;
	h.release_hid = release_hid;
	h.on_control_change = [](const control::ModeStatus &s) { agent::publish_control_mode_changed(s, "mcp_config"); };
	control::ai_session_holds_input = agent::blocks_manual_input;

	control_routes::add_routes(router);
	mcp::add_routes(router);

	// The agent: its loopback MCP, the web page's routes for administrators.
	// The agent's tool calls. The run a call belongs to is the one running when the request's headers are accepted
	// (the check below, before the body is read); it is kept through the body and the wait for a pool thread, and
	// a call whose run has ended by then is refused, not given to the next prompt.
	router.add("POST", "/api/agent/mcp",
	           http::CheckedHandler{[](http::Request &req, http::Response &res) {
		                                if (!internal_caller(req)) return api::plain_json(res, 401, "unauthorized");
		                                // (no body: the check did not run, the headers are these)
		                                std::uint64_t ticket = req.noted ? *req.noted : agent::mcp_run_ticket(req);
		                                http::defer(req, res, [copy = detach(req), ticket](http::Response &out) mutable {
			                                agent::mcp_handler(copy, out, ticket);
		                                });
	                                },
	                                [](http::Request &req) {
		                                if (!internal_caller(req)) return false;
		                                req.noted = agent::mcp_run_ticket(req);
		                                return true;
	                                }});
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/agent/model/config", auth::guarded(blocking(agent::get_model_config), admin));
	router.add("POST", "/api/agent/model/config", auth::guarded(blocking(agent::update_model_config), admin));
	router.add("GET", "/api/agent/sessions", auth::guarded(blocking(agent::list_sessions), admin));
	router.add("GET", "/api/agent/sessions/:id", auth::guarded(blocking(agent::get_session), admin));
	router.add("DELETE", "/api/agent/sessions/:id", auth::guarded(blocking(agent::delete_session), admin));
	router.add("GET", "/api/agent/runtime/status", auth::guarded(blocking(agent::get_runtime_status), admin));
	router.add("DELETE", "/api/agent/runtime/session", auth::guarded(blocking(agent::release_runtime_session), admin));
	router.add("POST", "/api/agent/runtime/install", auth::guarded(blocking(agent::install_runtime), admin));
	router.add("GET", "/api/ai/tools", auth::guarded(blocking(agent::get_tools), admin));
	router.add("PUT", "/api/ai/tools", auth::guarded(blocking(agent::set_tools), admin));
	router.add("POST", "/api/agent/runtime/uninstall", auth::guarded(blocking(agent::uninstall_runtime), admin));
	router.ws("/api/agent/ws", auth::guarded_ws([](http::Request &req, http::Response &res) -> std::shared_ptr<http::WsHandler> {
		std::shared_ptr<agent::ChatConn> session;
		if (auto refusal = agent::admit_chat(req.query_value("session_id"), session)) {
			// A deleted chat: the page sees why (a refused handshake has no reason) and starts a new chat.
			if (refusal->status == 410) return std::make_shared<DeletedChat>();
			res.json(refusal->status, refusal->body);
			return nullptr;
		}
		auto relay = std::make_shared<Relay>();
		relay->session = session;
		// A page that reads screenshots as binary messages says so. One from before (still open across a server
		// update, it reconnects) does not, and gets them the way it reads them.
		relay->downstream->binary = req.query_value("binary") == "1";
		return relay;
	}, admin));

	routes_router = &router;
}

void start() {}

void stop() { agent::stop(); }

} // namespace nkos::ai
