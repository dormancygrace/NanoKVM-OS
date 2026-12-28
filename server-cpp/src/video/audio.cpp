#include "video/audio.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "device/soc.hpp"
#include "http/server.hpp"
#include "http/websocket.hpp"
#include "video/camera.hpp"
#include "video/hdmi.hpp"
#include "video/rtc_common.hpp"

#include <glaze/glaze.hpp>

#include <cerrno>
#include <charconv>
#include <csignal>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <set>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace nkos::video::audio {

namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr std::size_t max_packet = 1275;
constexpr std::size_t max_listeners = 8;
constexpr int max_sessions = 8;
const char *const helper = "/kvmapp/system/bin/usb-audio-capture";
// HDMI audio is offered unless this file exists.
const char *const hdmi_off_file = "/etc/nkos/hdmi_audio_disable";

// The ALSA card of the HDMI receiver, and where the LT6911's driver reports the source's audio: "disappear" without
// audio packets, otherwise the sample rate in kHz (44 for 44.1 kHz).
constexpr const char *hdmi_card = soc::chip.video.hdmi_sound_card.c_str();
const char *const hdmi_rate_file = "/proc/lt6911_info/asr";
// "disappear" without a signal, also while the receiver has no power: the rate is then the one from before.
const char *const hdmi_status_file = "/proc/lt6911_info/status";

int sessions = 0;

std::optional<std::string> capture_card(const char *card_id);

const char *name_of(Input input)
{
	return input == Input::hdmi ? "HDMI audio" : input == Input::camera ? "camera microphone" : "USB audio";
}

// Whether the input can be heard, and the helper's arguments for it: the gadget's ALSA card, --mic with the
// camera's card and capture device, or --hdmi with the receiver's card and the rate of the source's audio.
bool available(Input input)
{
	if (input == Input::hdmi) return hdmi_enabled();
	return input == Input::gadget ? enabled() : camera::microphone().has_value();
}
std::optional<std::vector<std::string>> helper_args(Input input, int source_rate)
{
	if (input == Input::hdmi) {
		auto card = capture_card(hdmi_card);
		if (!card) return std::nullopt;
		return std::vector<std::string>{"--hdmi", *card, std::to_string(source_rate)};
	}
	if (input != Input::camera) {
		auto card = capture_card("UAC1Gadget");
		if (!card) return std::nullopt;
		return std::vector<std::string>{*card};
	}
	auto mic = camera::microphone();
	if (!mic) return std::nullopt;
	return std::vector<std::string>{"--mic", mic->card, mic->device};
}

// A shared capture: the helper process, its output on the loop, the listeners.
struct Hub {
	const Input input;
	std::set<Listener *> listeners;
	pid_t pid = -1;
	http::FdWatch watch = 0;
	bool running = false;     // a capture run (with retries) is on
	bool exiting = false;     // the previous helper has not been reaped yet
	bool paused = false;      // a USB rebind: no helper, the listeners wait for resume()
	std::string buffer;
	std::uint64_t index = 0;
	std::chrono::milliseconds backoff = 100ms;
	std::uint64_t generation = 0;
	int source_rate = 0;      // HDMI: the rate the running helper was started with
	std::unique_ptr<hdmi::Lease> receiver;  // HDMI: the sound comes from the receiver, which the capture powers

	void start_run();
	void watch_source(std::uint64_t g);
	void attempt();
	void readable(int fd);
	void helper_gone(const std::string &why);
	void end_run();
};
Hub gadget_hub{Input::gadget}, camera_hub{Input::camera}, hdmi_hub{Input::hdmi};
Hub &hub_of(Input input) {
	if (input == Input::hdmi) return hdmi_hub;
	return input == Input::gadget ? gadget_hub : camera_hub;
}

std::optional<std::string> capture_card(const char *card_id)
{
	DIR *d = ::opendir("/sys/class/sound");
	if (!d) return std::nullopt;
	std::optional<std::string> found;
	while (dirent *e = ::readdir(d)) {
		std::string name = e->d_name;
		if (name.rfind("card", 0) != 0) continue;
		std::ifstream f("/sys/class/sound/" + name + "/id");
		std::string id;
		std::getline(f, id);
		while (!id.empty() && (id.back() == ' ' || id.back() == '\n' || id.back() == '\t')) id.pop_back();
		if (id != card_id) continue;
		std::string number = name.substr(4);
		// The speaker captures; a card with the webcam's microphone alone only plays.
		struct stat st{};
		if (!number.empty() && number.size() <= 3 && number.find_first_not_of("0123456789") == std::string::npos &&
		    std::stoi(number) < 256 && ::stat(("/sys/class/sound/pcmC" + number + "D0c").c_str(), &st) == 0) {
			found = number;
			break;
		}
	}
	::closedir(d);
	return found;
}

void Hub::start_run()
{
	running = true;
	backoff = 100ms;
	generation++;
	if (input == Input::hdmi) receiver = std::make_unique<hdmi::Lease>();
	attempt();
}

// One helper process; on its end the capture is tried again (the card may have a new number after USB
// re-enumeration), until no listener is left or audio is disabled.
void Hub::attempt()
{
	if (!running || paused) return;
	if (!available(input)) return end_run();
	if (input == Input::hdmi) {
		// A source without audio gives the capture no clock: the listeners wait for it, without a helper.
		auto rate = hdmi_source_rate();
		if (!rate) {
			loop::after(1s, [this, g = generation] {
				if (g == generation) attempt();
			});
			return;
		}
		source_rate = *rate;
	}
	auto args = helper_args(input, source_rate);
	std::string why = "the capture card is unavailable";
	if (args) {
		std::vector<char *> argv{const_cast<char *>(helper)};
		for (auto &a : *args) argv.push_back(a.data());
		argv.push_back(nullptr);
		int out[2];
		if (::pipe2(out, O_CLOEXEC) == 0) {
			pid_t child = ::fork();
			if (child == 0) {
				::dup2(out[1], 1);
				struct sigaction sa{};
				sa.sa_handler = SIG_DFL;
				for (int s : {SIGPIPE, SIGTERM, SIGINT, SIGHUP}) ::sigaction(s, &sa, nullptr);
				sigset_t none;
				sigemptyset(&none);
				::sigprocmask(SIG_SETMASK, &none, nullptr);
				process::cloexec_inherited();
				::execv(helper, argv.data());
				::_exit(127);
			}
			::close(out[1]);
			if (child > 0) {
				pid = child;
				buffer.clear();
				::fcntl(out[0], F_SETFL, O_NONBLOCK);
				int fd = out[0];
				std::uint64_t g = generation;
				watch = http::watch_fd(fd, http::FdCallbacks{
					[this, fd, g] {
						if (g == generation) readable(fd);
					},
					{},
					[this, g] {
						watch = 0;
						if (g == generation) helper_gone("EOF");
					},
				});
				if (watch) {
					if (input == Input::hdmi) watch_source(g);
					return;
				}
				::close(fd);
				why = "cannot watch the capture";
			} else {
				::close(out[0]);
				why = std::strerror(errno);
			}
		} else {
			why = std::strerror(errno);
		}
	}
	helper_gone(why);
}

// The capture follows the source's clock: another rate (or no audio any more) needs a new helper.
void Hub::watch_source(std::uint64_t g)
{
	loop::after(1s, [this, g] {
		if (g != generation || pid <= 0) return;
		auto rate = hdmi_source_rate();
		if (rate && *rate == source_rate) return watch_source(g);
		backoff = 100ms;
		helper_gone(rate ? "the source changed its sample rate" : "the source stopped sending audio");
	});
}

void Hub::readable(int fd)
{
	char buf[4096];
	while (true) {
		ssize_t n = ::read(fd, buf, sizeof buf);
		if (n > 0) {
			buffer.append(buf, static_cast<std::size_t>(n));
			continue;
		}
		if (n < 0 && (errno == EAGAIN || errno == EINTR)) break;
		return helper_gone(n == 0 ? "EOF" : std::strerror(errno));
	}
	// Packets: a 16-bit big-endian length, then the Opus packet.
	std::size_t at = 0;
	while (buffer.size() - at >= 2) {
		std::size_t size = (static_cast<unsigned char>(buffer[at]) << 8) | static_cast<unsigned char>(buffer[at + 1]);
		if (size < 1 || size > max_packet) return helper_gone("invalid Opus packet length");
		if (buffer.size() - at - 2 < size) break;
		Packet p{std::make_shared<const std::string>(buffer.substr(at + 2, size)), index++, Clock::now()};
		at += 2 + size;
		backoff = 100ms;
		auto targets = std::vector<Listener *>(listeners.begin(), listeners.end());
		for (auto *l : targets)
			if (listeners.count(l) && l->packet) l->packet(p);
	}
	buffer.erase(0, at);
}

// The helper ended or could not start: reap it off the loop, then try again after the backoff.
void Hub::helper_gone(const std::string &why)
{
	if (watch) {
		http::unwatch_fd(watch);
		watch = 0;
	}
	if (pid > 0) {
		pid_t p = pid;
		pid = -1;
		exiting = true;
		::kill(p, SIGKILL);
		loop::blocking([p, from = input] {
			int status = 0;
			while (::waitpid(p, &status, 0) < 0 && errno == EINTR) {
			}
			loop::post([from] { hub_of(from).exiting = false; });
		});
	}
	if (!running || paused) return;
	if (!available(input)) return end_run();
	std::uint64_t g = ++generation;
	auto delay = backoff;
	if (input == Input::hdmi && !hdmi_source_rate()) {
		// Not a fault of the capture: attempt() waits for the source.
		log::info("HDMI audio capture waits for the source: {}", why);
		delay = backoff = 100ms;
	} else {
		log::warn("{} capture interrupted, retrying in {}ms: {}", name_of(input), backoff.count(), why);
		backoff = std::min<std::chrono::milliseconds>(backoff * 2, 2s);
	}
	loop::after(delay, [this, g] {
		if (g == generation) attempt();
	});
}

// No more capture: every listener is told.
void Hub::end_run()
{
	running = false;
	generation++;
	receiver.reset();
	if (watch || pid > 0) helper_gone("stopped");
	auto targets = std::vector<Listener *>(listeners.begin(), listeners.end());
	listeners.clear();
	for (auto *l : targets)
		if (l->ended) l->ended();
}

// The standalone audio connection (GET /api/stream/audio): the page offers, the server answers.
struct Signal {
	std::string event;
	glz::raw_json data;
};
constexpr glz::opts lenient{.error_on_unknown_keys = false};

// The session slot taken at the upgrade, given back with the handler: also when the HTTP layer drops an upgrade
// without opening it.
struct SessionSlot {
	SessionSlot() = default;
	SessionSlot(const SessionSlot &) = delete;
	SessionSlot &operator=(const SessionSlot &) = delete;
	~SessionSlot() { release_session(); }
};

struct Standalone : http::WsHandler, std::enable_shared_from_this<Standalone> {
	SessionSlot slot;
	Input input = Input::gadget;
	http::WebSocket *ws = nullptr;
	std::string bind_address;
	std::shared_ptr<rtc::PeerConnection> pc;
	std::shared_ptr<rtc::Track> track;
	std::shared_ptr<rtc::RtpPacketizationConfig> rtp;
	std::unique_ptr<Listener> listener;
	bool offered = false, connected = false, failed = false, done = false;
	Clock::time_point started = Clock::now();
	std::uint64_t last = 0;
	Clock::time_point last_at;
	bool have_last = false;
	std::uint32_t ts = rtc_common::random_u32();
	std::uint64_t timer = 0;

	void write(const std::string &event, const std::string &raw)
	{
		if (ws && !ws->closing()) ws->send(http::make_message("{\"data\":" + raw + ",\"event\":\"" + event + "\"}", false));
	}

	void finish()
	{
		if (done) return;
		done = true;
		listener.reset();
		if (pc) {
			auto c = std::move(pc);
			loop::blocking([c] {
				try {
					c->close();
				} catch (...) {
				}
			});
		}
		if (ws && !ws->closing()) ws->close(1000, "");
	}

	void opened(http::WebSocket &socket) override
	{
		ws = &socket;
		ws->max_message = 64 << 10;
		auto [servers, json] = rtc_common::ice_servers();
		try {
			pc = std::make_shared<rtc::PeerConnection>(rtc_common::configuration(servers, bind_address, 0));
		} catch (const std::exception &) {
			return finish();
		}
		std::weak_ptr<Standalone> weak = shared_from_this();
		pc->onLocalCandidate([weak](rtc::Candidate c) {
			std::string json = rtc_common::candidate_json(c);
			loop::post([weak, json] {
				if (auto s = weak.lock(); s && !s->done) s->write("candidate", json);
			});
		});
		pc->onStateChange([weak](rtc::PeerConnection::State state) {
			loop::post([weak, state] {
				auto s = weak.lock();
				if (!s || s->done) return;
				s->connected = state == rtc::PeerConnection::State::Connected;
				s->failed = state == rtc::PeerConnection::State::Failed || state == rtc::PeerConnection::State::Closed;
			});
		});
		write("ice-servers", json);
		tick(++timer);
	}

	// Once a second, as the Go connection: gone when audio is disabled or the peer failed; a listener once
	// connected; nothing after 30 s without a connection.
	void tick(std::uint64_t t)
	{
		if (done || t != timer) return;
		if (!available(input) || failed) return finish();
		if (!listener && connected) {
			std::string error;
			listener = listen(error, input);
			if (!listener) {
				write("error", gojson::quote(error));
				return finish();
			}
			listener->packet = [this](const Packet &p) { send(p); };
			listener->ended = [this] {
				std::weak_ptr<Standalone> weak = shared_from_this();
				loop::post([gone = listener.release(), weak] {
					delete gone;
					if (auto s = weak.lock()) s->finish();
				});
			};
		}
		if (!listener && Clock::now() - started > 30s) return finish();
		std::weak_ptr<Standalone> weak = shared_from_this();
		loop::after(1s, [weak, t] {
			if (auto s = weak.lock()) s->tick(t);
		});
	}

	void send(const Packet &p)
	{
		if (!track || !rtp) return;
		std::uint64_t dropped = 0;
		if (have_last && p.index > last + 1) dropped = std::min<std::uint64_t>(p.index - last - 1, 65535);
		if (have_last) {
			auto gap = pause_gap(p.at - last_at, dropped);
			ts += static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::microseconds>(gap).count() * sample_rate / 1000000);
		}
		ts += static_cast<std::uint32_t>(dropped * 960);
		try {
			track->sendFrame(reinterpret_cast<const rtc::byte *>(p.data->data()), p.data->size(), rtc::FrameInfo(ts));
		} catch (const std::exception &) {
			return finish();
		}
		ts += 960;
		last = p.index;
		last_at = p.at;
		have_last = true;
	}

	void received(http::WebSocket &, std::string_view text, bool) override
	{
		if (done) return;
		Signal m;
		if (glz::read<lenient>(m, std::string(text))) return finish();
		if (m.event == "offer") {
			if (offered) return finish();
			offered = true;
			rtc_offer(m.data.str);
		} else if (m.event == "candidate") {
			if (!offered) return finish();
			rtc_candidate(m.data.str);
		} else {
			finish();
		}
	}

	void rtc_offer(const std::string &raw);
	void rtc_candidate(const std::string &raw);

	void closed(http::WebSocket &) override
	{
		ws = nullptr;
		finish();
	}
};

struct Description {
	std::string type;
	std::string sdp;
};
struct CandidateInit {
	std::string candidate;
	std::optional<std::string> sdpMid;
};

void Standalone::rtc_offer(const std::string &raw)
{
	Description d;
	if (glz::read<lenient>(d, raw) || d.type != "offer") return finish();
	try {
		pc->setRemoteDescription(rtc::Description(d.sdp, d.type));
		auto remote = pc->remoteDescription();
		for (int i = 0; remote && i < remote->mediaCount(); i++) {
			auto entry = remote->media(i);
			auto *media = std::get_if<rtc::Description::Media *>(&entry);
			if (!media || (*media)->type() != "audio") continue;
			auto reciprocated = (*media)->reciprocate();
			auto pt = rtc_common::find_payload(reciprocated, "opus", {});
			if (!pt) return finish();
			std::uint32_t ssrc = rtc_common::random_u32();
			rtc_common::trim_to(reciprocated, *pt, std::string(opus_fmtp), ssrc, "audio",
			                    input == Input::hdmi ? "nanokvm-hdmi-audio" :
			                    input == Input::camera ? "nanokvm-camera-audio" : "nanokvm-usb-audio");
			track = pc->addTrack(reciprocated);
			rtp = std::make_shared<rtc::RtpPacketizationConfig>(ssrc, "audio", static_cast<std::uint8_t>(*pt), sample_rate);
			auto packetizer = std::make_shared<rtc::OpusRtpPacketizer>(rtp);
			packetizer->addToChain(std::make_shared<rtc::RtcpSrReporter>(rtp));
			track->setMediaHandler(packetizer);
			break;
		}
		if (!track) return finish();
		std::weak_ptr<Standalone> weak = shared_from_this();
		pc->onLocalDescription([weak](rtc::Description description) {
			std::string json = rtc_common::description_json(description.typeString(), std::string(description));
			loop::post([weak, json] {
				if (auto s = weak.lock(); s && !s->done) s->write("answer", json);
			});
		});
		pc->setLocalDescription(rtc::Description::Type::Answer);
	} catch (const std::exception &) {
		finish();
	}
}

void Standalone::rtc_candidate(const std::string &raw)
{
	CandidateInit c;
	if (glz::read<lenient>(c, raw)) return finish();
	try {
		pc->addRemoteCandidate(rtc::Candidate(c.candidate, c.sdpMid.value_or("0")));
	} catch (const std::exception &) {
		finish();
	}
}

} // namespace

Listener::~Listener()
{
	Hub &hub = hub_of(input);
	hub.listeners.erase(this);
	if (hub.listeners.empty() && hub.running) hub.end_run();
}

bool hdmi_present() { return capture_card(hdmi_card).has_value(); }

std::optional<int> hdmi_source_rate()
{
	std::ifstream f(hdmi_rate_file);
	// A kernel without the report: the capture is tried at the usual rate, as before.
	if (!f) return sample_rate;
	std::string status, text;
	std::ifstream s(hdmi_status_file);
	if (std::getline(s, status) && status == "disappear") return std::nullopt;
	std::getline(f, text);
	unsigned khz = 0;
	auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), khz);
	if (ec != std::errc() || end == text.data()) return text == "unknown" ? std::optional<int>(sample_rate) : std::nullopt;
	// Whole kilohertz, measured: 44 is 44.1 kHz and 47 a reading of 48 kHz.
	switch (khz) {
	case 32: return 32000;
	case 44: return 44100;
	case 47: case 48: return 48000;
	case 88: return 88200;
	case 96: return 96000;
	case 176: return 176400;
	case 192: return 192000;
	default: return sample_rate;
	}
}

bool hdmi_allowed()
{
	struct stat st{};
	return ::stat(hdmi_off_file, &st) != 0;
}

bool hdmi_enabled() { return hdmi_allowed() && hdmi_present(); }

std::string set_hdmi(bool on)
{
	if (on) {
		if (::unlink(hdmi_off_file) != 0 && errno != ENOENT)
			return std::string("the HDMI audio setting could not be saved: ") + std::strerror(errno);
		return {};
	}
	int fd = ::open(hdmi_off_file, O_CREAT | O_RDONLY | O_CLOEXEC, 0644);
	if (fd < 0) return std::string("the HDMI audio setting could not be saved: ") + std::strerror(errno);
	::close(fd);
	// The listeners end with the setting, without waiting for their next check.
	if (hdmi_hub.running || hdmi_hub.pid > 0) hdmi_hub.end_run();
	return {};
}

bool enabled()
{
	struct stat st{};
	return ::lstat("/sys/kernel/config/usb_gadget/g0/configs/c.1/uac1.audio0", &st) == 0 && S_ISLNK(st.st_mode);
}

std::unique_ptr<Listener> listen(std::string &error, Input input)
{
	if (!available(input)) {
		error = input == Input::hdmi ? "HDMI audio unavailable" :
		        input == Input::gadget ? "USB audio is disabled" : "the camera has no microphone";
		return nullptr;
	}
	Hub &hub = hub_of(input);
	if (hub.listeners.size() >= max_listeners) {
		error = "too many audio listeners";
		return nullptr;
	}
	if (hub.listeners.empty()) {
		// Never race an old helper that still owns the exclusive ALSA capture.
		if (hub.exiting) {
			error = std::string(name_of(input)) + " is restarting";
			return nullptr;
		}
	} else if (!hub.running) {
		error = std::string(name_of(input)) + " capture stopped";
		return nullptr;
	}
	auto l = std::make_unique<Listener>(input);
	hub.listeners.insert(l.get());
	if (!hub.running) hub.start_run();
	return l;
}

bool acquire_session()
{
	if (sessions >= max_sessions) return false;
	sessions++;
	return true;
}

void release_session()
{
	if (sessions > 0) sessions--;
}

std::chrono::nanoseconds pause_gap(std::chrono::nanoseconds elapsed, std::uint64_t dropped)
{
	auto gap = elapsed - std::chrono::duration_cast<std::chrono::nanoseconds>(frame_duration) * static_cast<long>(dropped + 1);
	if (gap < 500ms) return std::chrono::nanoseconds{0};
	return gap;
}

void stop()
{
	for (Hub *hub : {&gadget_hub, &camera_hub, &hdmi_hub})
		if (hub->running || hub->pid > 0) hub->end_run();
}

void pause()
{
	Hub &hub = gadget_hub;
	hub.paused = true;
	hub.generation++;  // a pending retry does not start a helper
	if (hub.watch || hub.pid > 0) hub.helper_gone("paused for a USB rebind");
}

void resume()
{
	Hub &hub = gadget_hub;
	if (!hub.paused) return;
	hub.paused = false;
	if (!hub.running) return;
	if (hub.listeners.empty()) return hub.end_run();
	hub.backoff = 100ms;
	hub.generation++;
	hub.attempt();
}

void add_routes(http::Router &router)
{
	auto stream = [&router](const char *path, Input source) {
		router.ws(path, auth::guarded_ws([source](http::Request &req, http::Response &res) -> std::shared_ptr<http::WsHandler> {
			if (!available(source)) {
				res.text(409, source == Input::hdmi ? "HDMI audio unavailable" : "USB audio is disabled");
				return nullptr;
			}
			if (!acquire_session()) {
				res.text(503, "too many audio sessions");
				return nullptr;
			}
			auto s = std::make_shared<Standalone>();
			s->input = source;
			s->bind_address = rtc_common::local_address(req);
			return s;
		}, auth::viewer_guard()));
	};
	stream("/api/stream/audio", Input::gadget);
	stream("/api/stream/hdmi-audio", Input::hdmi);

	router.add("POST", "/api/vm/hdmi-audio/enable", auth::guarded([](http::Request &, http::Response &res) {
		if (auto e = set_hdmi(true); !e.empty()) return api::err(res, -1, e);
		api::ok(res);
	}, {{"admin"}}));
	router.add("POST", "/api/vm/hdmi-audio/disable", auth::guarded([](http::Request &, http::Response &res) {
		if (auto e = set_hdmi(false); !e.empty()) return api::err(res, -1, e);
		api::ok(res);
	}, {{"admin"}}));

	router.ws("/api/camera/audio", auth::guarded_ws([](http::Request &req, http::Response &res) -> std::shared_ptr<http::WsHandler> {
		if (!available(Input::camera)) {
			res.text(409, "the camera has no microphone");
			return nullptr;
		}
		if (!acquire_session()) {
			res.text(503, "too many audio sessions");
			return nullptr;
		}
		auto s = std::make_shared<Standalone>();
		s->input = Input::camera;
		s->bind_address = rtc_common::local_address(req);
		return s;
	}));
}

} // namespace nkos::video::audio
