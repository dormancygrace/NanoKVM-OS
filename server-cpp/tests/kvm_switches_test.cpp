// The kinds of KVM switch beside the XH-HK4401 (xh_hk4401_test.cpp has the switch of computers itself): a TESmart over
// TCP against an emulated one, a switch told by keys (what is typed on the keyboard, and that it goes past the
// stopped input and nothing else does), and one told by its button (the count of presses, a channel that is not
// known); their settings, read from files of before there were kinds too.
#include "check.hpp"
#include "common/loop.hpp"
#include "input/control.hpp"
#include "input/hid.hpp"
#include "kvmswitch/kvmswitch.hpp"

#include <arpa/inet.h>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

using namespace nkos;
using namespace nkos::kvmswitch;
using namespace std::chrono_literals;
namespace fs = std::filesystem;
namespace hid = nkos::input::hid;
using Clock = std::chrono::steady_clock;

namespace nkos::storage {
std::mutex &gadget_mutex()
{
	static std::mutex m;
	return m;
}
} // namespace nkos::storage

namespace {

std::string root;

template <typename F>
bool eventually(F f, std::chrono::milliseconds timeout = 5s)
{
	auto deadline = Clock::now() + timeout;
	while (!f()) {
		if (Clock::now() >= deadline) return false;
		std::this_thread::sleep_for(5ms);
	}
	return true;
}

bool says(const std::string &text) { return status_json().find(text) != std::string::npos; }
std::uint64_t pending_id()
{
	std::string j = status_json();
	return std::stoull(j.substr(j.find("\"pendingId\":") + 12));
}

// A TESmart: takes connections one after another, answers the question with its port counted from 0, follows a
// command after delay_ms, and answers a command as some do.
struct TesmartEmulator {
	std::atomic<int> channel{1}, delay_ms{0}, questions{0}, commands{0};
	std::atomic<bool> deaf{false};     // takes the command and stays where it is
	std::atomic<bool> silent{false};   // answers nothing
	std::atomic<bool> pieces{false};   // answers in two pieces, behind something else
	int port = 0;

	TesmartEmulator()
	{
		fd_ = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
		sockaddr_in a{};
		a.sin_family = AF_INET;
		a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		(void)::bind(fd_, reinterpret_cast<sockaddr *>(&a), sizeof a);
		(void)::listen(fd_, 4);
		socklen_t size = sizeof a;
		::getsockname(fd_, reinterpret_cast<sockaddr *>(&a), &size);
		port = ntohs(a.sin_port);
		thread_ = std::thread([this] { run(); });
	}
	~TesmartEmulator()
	{
		stop_ = true;
		thread_.join();
		::close(fd_);
	}

private:
	void answer(int c, std::uint8_t what, std::uint8_t value)
	{
		std::uint8_t f[6] = {0xAA, 0xBB, 0x03, what, value, 0xEE};
		if (!pieces) {
			(void)::send(c, f, 6, MSG_NOSIGNAL);
			return;
		}
		(void)::send(c, "\xAA\xBB\x03\x02", 4, MSG_NOSIGNAL);
		(void)::send(c, f, 2, MSG_NOSIGNAL);
		std::this_thread::sleep_for(20ms);
		(void)::send(c, f + 2, 4, MSG_NOSIGNAL);
	}
	void run()
	{
		int target = 0;
		Clock::time_point at{};
		while (!stop_) {
			if (target && Clock::now() >= at) {
				channel = target;
				target = 0;
			}
			pollfd p{fd_, POLLIN, 0};
			if (::poll(&p, 1, 5) <= 0) continue;
			int c = ::accept(fd_, nullptr, nullptr);
			std::uint8_t in[6];
			pollfd q{c, POLLIN, 0};
			if (::poll(&q, 1, 500) > 0 && ::recv(c, in, 6, MSG_WAITALL) == 6 && in[0] == 0xAA && in[1] == 0xBB && in[2] == 0x03 && in[5] == 0xEE) {
				if (in[3] == 0x10) {
					questions++;
					if (target && Clock::now() >= at) channel = std::exchange(target, 0);
					if (!silent) answer(c, 0x11, static_cast<std::uint8_t>(channel - 1));
				} else if (in[3] == 0x01) {
					commands++;
					if (!deaf) {
						target = in[4];
						at = Clock::now() + std::chrono::milliseconds(delay_ms);
					}
					if (!silent) answer(c, 0x01, in[4]);
				}
			}
			::close(c);
		}
	}
	int fd_ = -1;
	std::atomic<bool> stop_{false};
	std::thread thread_;
};

Config base()
{
	Config c;
	c.enabled = true;
	c.settle_min_ms = 0;
	c.settle_timeout_ms = 300;
	return c;
}

void settings()
{
	config_file = root + "/kvm-switch.json";
	// A file of before there were kinds: eight channels, no kind.
	std::ofstream(config_file) << R"({"enabled":true,"device":"/dev/ttyS1","variant":1,"baud":19200,"names":["A","B","","","","","",""],"channels":4,)"
	                              R"("channelEnabled":[true,false,true,true,true,true,true,true],"colors":["","#112233","","","","","",""],)"
	                              R"("confirmTimeoutMs":3000,"settleMinMs":500,"settleTimeoutMs":6000})";
	std::string error;
	Config old = load(&error);
	CHECK(error.empty(), error);
	CHECK(old.kind == Kind::xh_hk4401 && old.device.device == "/dev/ttyS1" && old.names[1] == "B" && !old.channel_enabled[1]);
	CHECK(old.names[15].empty() && old.channel_enabled[8] && old.channel_enabled[15] && old.colors[1] == "#112233");
	fs::remove(config_file);

	Config c = base();
	c.kind = Kind::tesmart;
	c.device.channels = 16;
	CHECK(validate(c).empty());
	c.device.channels = 17;
	CHECK(!validate(c).empty());
	c.device.channels = 6;
	CHECK(validate(c).empty());
	c.kind = Kind::xh_hk4401;
	CHECK(!validate(c).empty());
	c.kind = Kind::tesmart;
	for (const char *bad : {"", "switch", "0.0.0.0", "255.255.255.255", "224.0.0.1", "10.0.0.1:80", "::1"}) {
		c.network.address = bad;
		CHECK(!validate(c).empty(), bad);
	}
	c.network = {"10.0.0.7", 0};
	CHECK(!validate(c).empty());
	CHECK(!kind_named("") && !kind_named("aten") && kind_named("hotkey") == Kind::hotkey);

	std::ofstream(config_file) << R"({"enabled":true,"kind":"aten"})";
	CHECK(!load(&error).enabled && error.find("aten") != std::string::npos);
	fs::remove(config_file);
}

void tesmart_switch()
{
	using tesmart::parse_answer;
	const std::uint8_t answer[] = {0xAA, 0xBB, 0x03, 0x11, 0x0F, 0xEE};
	CHECK(parse_answer(answer) == 16);
	CHECK(parse_answer(std::span(answer).first(5)) == 0);
	// The question sent back is not an answer that says channel 1.
	const std::uint8_t echo[] = {0xAA, 0xBB, 0x03, 0x10, 0x00, 0xEE, 0xAA, 0xBB, 0x03, 0x11, 0x02, 0xEE, 0x00};
	CHECK(parse_answer(std::span(echo).first(6)) == 0 && parse_answer(echo) == 3);

	tesmart::poll_interval = 50ms;
	tesmart::confirm_timeout = 1500ms;
	tesmart::exchange_timeout = 400ms;
	TesmartEmulator unit;
	unit.channel = 2;
	Config c = base();
	c.kind = Kind::tesmart;
	c.device.channels = 8;
	c.network = {"127.0.0.1", unit.port};
	c.names[8] = "kept";
	CHECK(apply(c).empty());
	CHECK(load() == c);
	CHECK(eventually([] { return says("\"link\":\"online\"") && says("\"target\":2,\"inputHeld\":false"); }), status_json());
	CHECK(says("\"kind\":\"tesmart\"") && says("\"confirms\":true") && says("\"blind\":false"));
	// The last channel it has, told and confirmed by its answer.
	Outcome out;
	unit.delay_ms = 300;
	CHECK(select(8, false, &out).empty() && out.confirmed && !out.needs_confirmation && unit.channel == 8 && channel_now() == 8);
	CHECK(!hid::input_blocked());
	CHECK(select(9) == "the KVM switch has channels 1 to 8");
	unit.delay_ms = 0;
	unit.pieces = true;
	CHECK(select(3, false, &out).empty() && out.confirmed && unit.commands == 2);
	unit.pieces = false;
	// Its own buttons: learnt from the next question.
	unit.channel = 5;
	CHECK(eventually([] { return says("\"manual\":{\"channel\":5,\"previous\":3") && says("\"target\":5,\"inputHeld\":false"); }), status_json());
	// It takes the command and does not follow: the input stays stopped until it says where it is.
	unit.deaf = true;
	std::string e = select(1, false, &out);
	CHECK(e.find("did not report channel 1; it says it is on channel 5") != std::string::npos, e);
	CHECK(eventually([] { return says("\"target\":5,\"inputHeld\":false") && !hid::input_blocked(); }), status_json());
	unit.deaf = false;
	// A port of the unit that the setting does not have is no channel here, and gets no input.
	unit.channel = 12;
	CHECK(eventually([] { return says("\"link\":\"silent\"") && says("is on channel 12") && says("\"inputHeld\":true") && hid::input_blocked(); }), status_json());
	unit.channel = 1;
	CHECK(eventually([] { return says("\"link\":\"online\"") && says("\"target\":1") && says("\"inputHeld\":false") && !hid::input_blocked(); }), status_json());
	// A person has nothing to say to a switch that says it itself.
	CHECK(confirm(2, 0).find("nothing to confirm") != std::string::npos);
	// It stops answering, and is there again.
	unit.silent = true;
	CHECK(eventually([] { return says("\"link\":\"offline\"") && says("did not say which channel"); }), status_json());
	unit.silent = false;
	CHECK(eventually([] { return says("\"link\":\"online\""); }));
	// Nothing listens there: nothing is told, and the input stays where it was.
	c.network.port = 1;
	CHECK(apply(c).empty());
	CHECK(eventually([] { return says("\"link\":\"offline\"") && says("cannot be reached"); }), status_json());
	e = select(2);
	CHECK(e.find("cannot be reached") != std::string::npos && !hid::input_blocked(), e);
	// An address that never answers holds nobody up when the switch is turned off.
	c.enabled = false;
	auto before = Clock::now();
	CHECK(apply(c).empty() && Clock::now() - before < 1s);
}

std::string typed(std::uintmax_t from)
{
	std::ifstream in(root + "/hidg0", std::ios::binary);
	in.seekg(static_cast<std::streamoff>(from));
	return {std::istreambuf_iterator<char>(in), {}};
}
std::string report(int modifiers, int key = 0)
{
	std::string r(8, '\0');
	r[0] = static_cast<char>(modifiers);
	r[2] = static_cast<char>(key);
	return r;
}

void hotkey_switch()
{
	std::vector<hotkey::KeyReport> presses;
	CHECK(hotkey::parse(" ControlLeft+AltRight+KeyA  F1 ShiftRight", presses).empty() && presses.size() == 3);
	CHECK(presses[0][0] == 0x41 && presses[0][2] == 0x04 && presses[1][2] == 0x3a && presses[2][0] == 0x20 && presses[2][2] == 0);
	CHECK(!hotkey::parse("ScrollLock Digit11", presses).empty() && !hotkey::parse("KeyA+", presses).empty() && !hotkey::parse("+", presses).empty());
	CHECK(!hotkey::parse("KeyA+KeyB+KeyC+KeyD+KeyE+KeyF+KeyG", presses).empty());
	std::string many;
	for (int i = 0; i < 17; i++) many += "KeyA ";
	CHECK(!hotkey::parse(many, presses).empty());

	Config c = base();
	c.kind = Kind::hotkey;
	c.device.channels = 4;
	c.keys.hold_ms = c.keys.pause_ms = 10;
	c.keys.keys[1] = "ScrollLock ScrollLock Digit2";
	c.keys.keys[2] = "ControlLeft+KeyC";
	CHECK(apply(c).empty() && load() == c);
	CHECK(says("\"link\":\"ready\"") && says("\"confirms\":false") && says("\"blind\":true") && says("\"keys\":[\"\",\"ScrollLock ScrollLock Digit2\",\"ControlLeft+KeyC\",\"\"]"));
	// Outside a switch of computers nothing goes past the reservation of the input.
	CHECK(!hid::command_keys({0, 0, 4, 0, 0, 0, 0, 0}, 1s).empty());

	auto from = fs::file_size(root + "/hidg0");
	Outcome out;
	CHECK(select(2, false, &out).empty() && out.switched && !out.confirmed && out.needs_confirmation);
	std::string up = report(0), lock = report(0, 0x47);
	// Everything up on the old computer first, then the keys.
	CHECK(typed(from) == up + lock + up + lock + up + report(0, 0x1f) + up);
	CHECK(hid::input_blocked() && says("\"target\":0,\"inputHeld\":true,\"pending\":2") && channel_now() == 0);
	CHECK(confirm(2, pending_id() + 1).find("since that question") != std::string::npos);
	CHECK(confirm(2, pending_id()).empty() && !hid::input_blocked() && says("\"target\":2,\"inputHeld\":false") && channel_now() == 2);
	// Its button was used and a person says so, without being asked.
	CHECK(confirm(3, 7).find("since that question") != std::string::npos);
	CHECK(confirm(3, 0).empty() && channel_now() == 3 && !hid::input_blocked());
	// A channel without a sequence: nothing is typed and nothing changes.
	from = fs::file_size(root + "/hidg0");
	CHECK(select(1) == "no key sequence is set for channel 1" && !hid::input_blocked() && says("\"target\":3"));
	CHECK(typed(from) == up);
	// Taken as followed: no question.
	c.trusted = true;
	CHECK(apply(c).empty());
	from = fs::file_size(root + "/hidg0");
	CHECK(select(3, false, &out).empty() && !out.confirmed && !out.needs_confirmation && out.usb_ready && !hid::input_blocked() && channel_now() == 3);
	CHECK(typed(from) == up + report(1, 0x06) + up + up, std::to_string(typed(from).size()));
	// The keyboard is turned off: the release has nothing to do, and the keys say why they cannot be typed.
	std::ofstream(root + "/flags/usb.disable_keyboard");
	hid::open();
	CHECK(eventually([] { return !hid::input_functions().keyboard; }));
	std::this_thread::sleep_for(50ms);
	std::string e = select(2);
	CHECK(e.find("the keyboard is turned off") != std::string::npos && !hid::input_blocked() && channel_now() == 3, e);
	fs::remove(root + "/flags/usb.disable_keyboard");
	hid::open();
	c.enabled = false;
	CHECK(apply(c).empty());
}

void button_switch()
{
	std::vector<std::string> pressed;
	int fail_at = 0;
	bool reached = false;  // the press that fails: the output went active and was not released
	hooks.press_output = nullptr;
	Config c = base();
	c.kind = Kind::button;
	c.device.channels = 4;
	c.button.press_ms = 20;
	c.button.pause_ms = 20;
	CHECK(apply(c) == "this board has no outputs for a button");
	hooks.press_output = [&](const std::string &output, std::chrono::milliseconds) -> button::Pressed {
		const bool fails = fail_at && static_cast<int>(pressed.size()) + 1 == fail_at;
		if (!fails || reached) pressed.push_back(output);
		return fails ? button::Pressed{"stuck", reached} : button::Pressed{};
	};
	std::string refused = "the ATX outputs are the computer's";
	hooks.output_refused = [&](const std::string &output) { return output == "power" ? refused : std::string(); };
	CHECK(apply(c) == refused && !current().enabled);
	c.button.output = "reset";
	CHECK(apply(c).empty() && load() == c && uses_output("reset") && !uses_output("power"));

	// Where it is is not known: one press, and a person says where that led.
	Outcome out;
	CHECK(select(3, false, &out).empty() && out.needs_confirmation && pressed == std::vector<std::string>{"reset"});
	CHECK(says("since the channel the switch was on is not known"), status_json());
	CHECK(confirm(2, pending_id()).empty() && channel_now() == 2);
	pressed.clear();
	// From 2 to 1 of 4: three presses.
	CHECK(select(1, false, &out).empty() && out.needs_confirmation && pressed.size() == 3);
	CHECK(confirm(1, pending_id()).empty());
	// A press in the middle that fails: where it is is not known again, and the input waits.
	pressed.clear();
	fail_at = 2;
	std::string e = select(4);
	CHECK(e.find("stuck") != std::string::npos && hid::input_blocked() && pressed.size() == 1, e);
	fail_at = 0;
	CHECK(select(4, false, &out).empty() && out.needs_confirmation && pressed.size() == 2);
	CHECK(confirm(4, pending_id()).empty());
	// The first press fails: nothing happened.
	pressed.clear();
	fail_at = 1;
	CHECK(!select(1).empty() && !hid::input_blocked() && channel_now() == 4);
	// It went through, and only its end failed: the switch may have moved, so nothing is typed until a person says
	// where it is, and the next count starts there.
	reached = true;
	e = select(1);
	CHECK(e.find("stuck") != std::string::npos && hid::input_blocked() && channel_now() == 0 && pressed.size() == 1, e);
	fail_at = 0;
	reached = false;
	CHECK(confirm(1, pending_id()).empty() && !hid::input_blocked() && channel_now() == 1);
	pressed.clear();
	CHECK(select(4, false, &out).empty() && out.needs_confirmation && pressed.size() == 3 && confirm(4, pending_id()).empty());
	// Taken as followed, once a person said where it is; before that the question is asked all the same.
	c.trusted = true;
	CHECK(apply(c).empty());
	CHECK(select(1, false, &out).empty() && out.needs_confirmation && confirm(1, pending_id()).empty());
	pressed.clear();
	CHECK(select(3, false, &out).empty() && !out.needs_confirmation && !out.confirmed && pressed.size() == 2 && channel_now() == 3 && !hid::input_blocked());
	// A person corrects it: the next count starts from there.
	CHECK(confirm(4, 0).empty());
	pressed.clear();
	CHECK(select(1, false, &out).empty() && pressed.size() == 1 && channel_now() == 1);

	// A button for each channel.
	refused.clear();
	c.button.next = false;
	c.button.outputs[0] = "power";
	c.button.outputs[1] = "power";
	CHECK(!validate(c).empty());
	c.button.outputs[1] = "reset";
	CHECK(apply(c).empty() && uses_output("power") && uses_output("reset"));
	pressed.clear();
	CHECK(select(2, false, &out).empty() && !out.needs_confirmation && pressed == std::vector<std::string>{"reset"} && channel_now() == 2);
	CHECK(select(3) == "no button is set for channel 3" && channel_now() == 2);
	pressed.clear();
	fail_at = 1;
	reached = true;
	CHECK(!select(1).empty() && hid::input_blocked() && channel_now() == 0);
	fail_at = 0;
	CHECK(confirm(1, pending_id()).empty() && !hid::input_blocked() && channel_now() == 1);
	stop();
	CHECK(channel_now() == 0);
	start();
	CHECK(says("\"link\":\"ready\"") && says("\"kind\":\"button\""));
	c.enabled = false;
	CHECK(apply(c).empty() && !uses_output("reset"));
}

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	root = std::string(argv[1]) + "/kvm-switches";
	fs::remove_all(root);
	fs::create_directories(root + "/flags");
	fs::create_directories(root + "/gadget/functions/hid.GS2");
	std::ofstream(root + "/gadget/functions/hid.GS2/report_desc", std::ios::binary) << std::string("\x05\x01\x85\x01", 4);
	hid::device_prefix = root + "/hidg";
	hid::flags_dir = root + "/flags";
	hid::gadget_dir = root + "/gadget";
	input::control::mode_file = root + "/ai-control.mode";
	for (int d = 0; d < 3; d++) std::ofstream(root + "/hidg" + std::to_string(d));

	std::atomic<bool> stopping{false};
	std::thread loop_thread([&] {
		while (!stopping) {
			loop::drain();
			std::this_thread::sleep_for(1ms);
		}
	});
	hid::start();
	hooks.usb_ready = []() -> std::optional<bool> { return true; };
	settings();
	start();
	tesmart_switch();
	hotkey_switch();
	button_switch();
	stop();
	hid::stop();
	stopping = true;
	loop_thread.join();
	return finish("kvm_switches_test");
}
