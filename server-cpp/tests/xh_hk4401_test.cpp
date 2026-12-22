// The XH-HK4401 switch: the codec (the three variants' commands, the report parser fed in any pieces), the device
// (the port in the registry, reports, confirmation of a command, a switch that does not follow, the switch's own
// buttons, a lost port) against the emulated unit of xh_hk4401_emulator.hpp; and the switch of computers
// (kvmswitch.cpp) with the HID writers: nothing held is carried over to another computer, input is refused while
// it is being switched, a switch that cannot release what is held does not happen unless forced.
#include "ch9329_emulator.hpp"
#include "check.hpp"
#include "common/loop.hpp"
#include "input/control.hpp"
#include "input/hid.hpp"
#include "input/hid_setup.hpp"
#include "kvmswitch/kvmswitch.hpp"
#include "system/serial_ports.hpp"
#include "usb/core_hooks.hpp"
#include "xh_hk4401_emulator.hpp"

#include <filesystem>
#include <fstream>
#include <future>

using namespace nkos;
using namespace nkos::kvmswitch;
using namespace std::chrono_literals;
namespace fs = std::filesystem;
namespace hid_setup = nkos::input::hid_setup;
namespace xh = nkos::kvmswitch::xh_hk4401;
using Clock = std::chrono::steady_clock;
using Bytes = std::vector<std::uint8_t>;
using O = input::hid::Outcome;

namespace nkos::storage {
std::mutex &gadget_mutex()
{
	static std::mutex m;
	return m;
}
} // namespace nkos::storage

namespace {

std::string root;

std::string text(const Bytes &b) { return {b.begin(), b.end()}; }
std::string select_bytes(xh::Variant v, int channel, int channels = xh::default_channels)
{
	std::array<std::uint8_t, 16> out{};
	auto n = xh::build_select(v, channel, out, channels);
	return {reinterpret_cast<const char *>(out.data()), n};
}
std::span<const std::uint8_t> view(const std::string &s) { return {reinterpret_cast<const std::uint8_t *>(s.data()), s.size()}; }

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

void protocol()
{
	using V = xh::Variant;
	CHECK(select_bytes(V::v3, 2) == "SW2\r\n");
	CHECK(select_bytes(V::v1, 4) == "SW4\r\nAG04gA");
	CHECK(select_bytes(V::v2, 1) == std::string("G01gA\0", 6));
	CHECK(select_bytes(V::v3, 0).empty() && select_bytes(V::v3, 5).empty() && select_bytes(V::v1, -1).empty());
	// The number of channels is a setting: the same wire carries two to eight.
	CHECK(select_bytes(V::v3, 3, 2).empty() && select_bytes(V::v3, 2, 2) == "SW2\r\n");
	CHECK(select_bytes(V::v3, 8, 8) == "SW8\r\n" && select_bytes(V::v3, 9, 8).empty() && select_bytes(V::v3, 9, 16).empty());
	{
		xh::Parser wide;
		wide.channels = 8;
		CHECK(wide.feed(view("G07gA")) == 7 && wide.feed(view("G09gA")) == 0);
		xh::Parser narrow;
		narrow.channels = 2;
		CHECK(narrow.feed(view("G03gA")) == 0 && narrow.ignored == 1 && narrow.feed(view("G02gA")) == 2);
	}
	CHECK(xh::reports_periodically(V::v1) && !xh::reports_periodically(V::v2) && xh::reports_periodically(V::v3));

	xh::Parser p;
	CHECK(p.feed(view("G03gA")) == 3);
	CHECK(p.feed(view("AG01gA")) == 1);  // variant 1's form
	// In any pieces, byte by byte.
	std::string stream = "\r\nAG02gA\r\nG04gA";
	int count = 0, last = 0;
	for (char c : stream) {
		Bytes one{static_cast<std::uint8_t>(c)};
		if (int ch = p.feed(one)) {
			count++;
			last = ch;
		}
	}
	CHECK(count == 2 && last == 4);
	// Noise, a restart in the middle of a report, a channel the switch does not have.
	int n = 0;
	CHECK(p.feed(view("zzG0G02gAxx"), &n) == 2 && n == 1);
	CHECK(p.feed(view("G05gA")) == 0);
	CHECK(p.feed(view("G00gA")) == 0);
	CHECK(p.feed(view("G0")) == 0 && p.feed(view("3gA")) == 3);
	// Two reports in one read: the last is returned, both counted.
	n = 0;
	CHECK(p.feed(view("G01gAG02gA"), &n) == 2 && n == 2);
	// A long stream of nothing does not grow anything and is not mistaken for a report.
	std::string junk(100000, 'G');
	CHECK(p.feed(view(junk)) == 0);
	CHECK(p.feed(view("G01gA")) == 1);
	CHECK(xh::validate({}).empty());
	xh::Settings s;
	s.variant = 4;
	CHECK(!xh::validate(s).empty());
	s = {};
	s.baud = 14400;
	CHECK(!xh::validate(s).empty());
	s = {};
	s.device = "";
	CHECK(!xh::validate(s).empty());
}

struct Seen {
	std::mutex m;
	std::vector<std::pair<int, bool>> changes;
	int statuses = 0;
};

std::shared_ptr<Seen> seen_of(xh::Events &e)
{
	auto seen = std::make_shared<Seen>();
	e.changed_by_switch = [seen](int ch, bool initial) {
		std::lock_guard l(seen->m);
		seen->changes.push_back({ch, initial});
	};
	e.status = [seen] {
		std::lock_guard l(seen->m);
		seen->statuses++;
	};
	return seen;
}

void device(const std::string &path)
{
	// --- variant 3: the heartbeat ---
	{
		XhEmulator unit(path);
		unit.variant = 3;
		unit.channel = 2;
		xh::Events ev;
		auto seen = seen_of(ev);
		xh::Settings s;
		s.device = path;
		s.variant = 3;
		s.confirm_timeout_ms = 1000;
		auto d = std::make_unique<xh::Device>(s, ev);
		// Not started: nothing is sent.
		std::string e;
		CHECK(d->select(1, e) == xh::Result::not_sent && !e.empty());
		CHECK(d->start().empty());
		CHECK(system::serial_ports::owner(path) == xh::owner_name);
		CHECK(eventually([&] { return d->status().link == xh::Link::online && d->status().channel == 2; }));
		CHECK(eventually([&] {
			std::lock_guard l(seen->m);
			return seen->changes.size() == 1 && seen->changes[0] == std::pair{2, true};
		}));
		// A second device on the same port is refused by name, before it touches the port.
		xh::Device other(s, {});
		CHECK(other.start() == path + " is reserved by " + xh::owner_name);
		// A command is confirmed by the report that follows it, and is not "by the switch".
		CHECK(d->select(3, e) == xh::Result::confirmed);
		CHECK(unit.active() == 3 && d->status().channel == 3 && d->status().confirmed && d->status().requested == 0);
		CHECK(d->select(0, e) == xh::Result::not_sent && d->select(5, e) == xh::Result::not_sent);
		// A report of the old channel in flight must not confirm the new one: the unit answers late.
		unit.with([&] { unit.apply_delay_ms = 250; });
		auto before = d->status().reports;
		CHECK(d->select(1, e) == xh::Result::confirmed);
		CHECK(unit.active() == 1 && d->status().channel == 1 && d->status().reports > before);
		unit.with([&] { unit.apply_delay_ms = 0; });
		{
			std::lock_guard l(seen->m);
			CHECK(seen->changes.size() == 1);
		}
		// The unit's own button.
		unit.press(4);
		CHECK(eventually([&] {
			std::lock_guard l(seen->m);
			return seen->changes.size() == 2 && seen->changes[1] == std::pair{4, false};
		}));
		CHECK(d->status().channel == 4 && d->status().confirmed);
		// A unit that does not follow: no report of the channel, said so; the channel known stays the unit's.
		unit.with([&] { unit.ignore_commands = true; });
		CHECK(d->select(2, e) == xh::Result::no_report && e.find("did not report channel 2") != std::string::npos);
		CHECK(d->status().channel == 4 && !d->status().confirmed);
		// Its heartbeat then says it is still on 4: what was asked is dropped, not kept as pending.
		CHECK(eventually([&] { return d->status().confirmed && d->status().requested == 0; }));
		unit.with([&] { unit.ignore_commands = false; });
		// Reports in pieces and with noise are read.
		unit.with([&] {
			unit.split_reports = true;
			unit.noise = true;
		});
		CHECK(d->select(3, e) == xh::Result::confirmed);
		unit.with([&] {
			unit.split_reports = false;
			unit.noise = false;
		});
		// A silent unit: the link says so, and a command is not confirmed.
		unit.with([&] { unit.mute = true; });
		CHECK(eventually([&] { return d->status().link == xh::Link::silent; }, 12s));
		CHECK(!d->status().confirmed);
		CHECK(d->select(2, e) == xh::Result::no_report);
		unit.with([&] { unit.mute = false; });
		CHECK(eventually([&] { return d->status().link == xh::Link::online && d->status().channel == 2; }));
		// The cable pulled and put back.
		unit.disconnect();
		CHECK(eventually([&] { return d->status().link == xh::Link::offline; }));
		CHECK(d->select(1, e) == xh::Result::not_sent);
		unit.reconnect();
		CHECK(eventually([&] { return d->status().link == xh::Link::online; }, 10s));
		d->stop();
		CHECK(d->status().link == xh::Link::stopped && system::serial_ports::owner(path).empty());
		CHECK(d->select(1, e) == xh::Result::not_sent);
	}
	// --- variant 1 ---
	{
		XhEmulator unit(path);
		unit.variant = 1;
		xh::Settings s;
		s.device = path;
		s.variant = 1;
		xh::Device d(s, {});
		CHECK(d.start().empty());
		std::string e;
		CHECK(eventually([&] { return d.status().channel == 1; }));
		CHECK(d.select(4, e) == xh::Result::confirmed && unit.active() == 4);
	}
	// --- variant 2: nothing is said back to a command ---
	{
		XhEmulator unit(path);
		unit.variant = 2;
		unit.heartbeat_ms = 0;
		xh::Events ev;
		auto seen = seen_of(ev);
		xh::Settings s;
		s.device = path;
		s.variant = 2;
		xh::Device d(s, ev);
		CHECK(d.start().empty());
		std::string e;
		// Nothing has been heard: the port is open and that is all that is known.
		std::this_thread::sleep_for(100ms);
		CHECK(d.status().link == xh::Link::silent && d.status().channel == 0);
		CHECK(d.select(3, e) == xh::Result::unconfirmed && !e.empty());
		CHECK(unit.active() == 3 && !d.status().confirmed && d.status().requested == 3);
		// A press at the unit is heard, and tells the channel.
		unit.press(2);
		CHECK(eventually([&] { return d.status().channel == 2 && d.status().confirmed; }));
		CHECK(d.status().requested == 0);
		{
			std::lock_guard l(seen->m);
			CHECK(!seen->changes.empty() && seen->changes.back().first == 2);
		}
	}
	// A port that is not there: offline with the reason, and a later start (the port appears) works by itself.
	{
		xh::Settings s;
		s.device = path;
		s.variant = 3;
		xh::Device d(s, {});
		CHECK(d.start().empty());
		CHECK(eventually([&] { return d.status().link == xh::Link::offline && !d.status().last_error.empty(); }));
		XhEmulator unit(path);
		CHECK(eventually([&] { return d.status().link == xh::Link::online; }, 10s));
	}
}

// --- the switch of computers -----------------------------------------------------------------------------------

std::string gadget(int d)
{
	std::ifstream in(root + "/hidg" + std::to_string(d), std::ios::binary);
	return {std::istreambuf_iterator<char>(in), {}};
}

struct Sent {
	std::shared_ptr<std::atomic<O>> outcome = std::make_shared<std::atomic<O>>(O::none);
	std::shared_ptr<std::promise<bool>> done = std::make_shared<std::promise<bool>>();
	std::future<bool> future = done->get_future();
	O wait()
	{
		future.get();
		return outcome->load();
	}
};
Sent keyboard(input::hid::Lane &lane, Bytes data)
{
	Sent s;
	input::hid::Report r;
	r.data = std::move(data);
	r.outcome = s.outcome;
	r.complete = [done = s.done](bool) { done->set_value(true); };
	lane.keyboard(std::move(r));
	return s;
}
Bytes key(std::uint8_t usage, std::uint8_t modifiers = 0) { return {modifiers, 0, usage, 0, 0, 0, 0, 0}; }

hid_setup::Config chip_config(const std::string &device)
{
	hid_setup::Config c;
	c.backend = "ch9329";
	c.ch9329.device = device;
	c.ch9329.response_timeout_ms = 120;
	return c;
}

Config switch_config(const std::string &device, int variant = 3)
{
	Config c;
	c.enabled = true;
	c.device.device = device;
	c.device.variant = variant;
	c.device.confirm_timeout_ms = 1000;
	c.settle_min_ms = 0;
	c.settle_timeout_ms = 500;
	return c;
}

// pendingId of the status: the name of the hold in force.
std::uint64_t pending_id()
{
	std::string j = status_json();
	auto at = j.find("\"pendingId\":");
	return at == std::string::npos ? 0 : std::stoull(j.substr(at + 12));
}

void switching(const std::string &sw_path, const std::string &chip_path)
{
	namespace hid = input::hid;
	std::atomic<int> revokes{0};
	std::atomic<int> notices{0};
	hooks.revoke_input = [&] { revokes++; };
	hooks.status_changed = [&](const std::string &) { notices++; };
	std::atomic<int> by_hand{0};
	std::mutex hand_mutex;
	std::string hand_log;
	hooks.changed_at_switch = [&](int channel, int previous, const std::string &name) {
		by_hand = channel * 100 + previous * 10 + (name == "Server B");
		std::lock_guard lock(hand_mutex);
		hand_log += std::to_string(by_hand.load()) + " ";
	};
	std::atomic<bool> usb_up{true};
	hooks.usb_ready = [&]() -> std::optional<bool> { return usb_up.load(); };
	config_file = root + "/kvm-switch.json";

	XhEmulator unit(sw_path);
	unit.variant = 3;
	unit.channel = 1;
	CHECK(!fs::exists(config_file));
	start();
	CHECK(!current().enabled);
	std::string e;
	CHECK(select(2) == "the KVM switch is not enabled");
	CHECK(select(9) == "the KVM switch has channels 1 to 4");

	// A bad setting changes nothing.
	auto bad = switch_config(sw_path);
	bad.device.variant = 7;
	CHECK(!apply(bad).empty() && !fs::exists(config_file) && !current().enabled);
	bad = switch_config(sw_path);
	bad.names[0] = std::string(40, 'a');
	CHECK(!apply(bad).empty());
	bad.names[0] = "a\nb";
	CHECK(!apply(bad).empty());
	bad = switch_config(sw_path);
	bad.colors[1] = "blue";
	CHECK(apply(bad) == "a channel colour is written as #rrggbb");
	bad.colors[1] = "#12345g";
	CHECK(!apply(bad).empty());
	bad = switch_config(sw_path);
	bad.device.channels = 3;
	CHECK(apply(bad) == "the KVM switch has 2, 4 or 8 channels" && !current().enabled);
	// A port that is another function's: named, nothing changes.
	{
		std::string err;
		auto term = system::serial_ports::acquire(sw_path, "the serial terminal", system::serial_ports::Hold::session, err);
		CHECK(apply(switch_config(sw_path)) == sw_path + " is in use by the serial terminal");
		CHECK(!fs::exists(config_file) && !current().enabled);
	}
	// A channel that is turned off is not switched to, and fewer channels refuse the rest: both are said before
	// anything is asked of the switch, so they hold while it is off too.
	{
		auto off = switch_config(sw_path);
		off.enabled = false;
		off.names[1] = "Server B";
		off.channel_enabled[2] = false;
		CHECK(apply(off).empty() && !load().channel_enabled[2] && load().channel_enabled[3]);
		CHECK(select(3) == "channel 3 is turned off" && select(2) == "the KVM switch is not enabled");
		off.device.channels = 2;
		CHECK(apply(off).empty() && load().device.channels == 2);
		CHECK(select(4) == "the KVM switch has channels 1 to 2");
		CHECK(status_json().find("\"names\":[\"\",\"Server B\"],\"channelEnabled\":[true,true],\"colors\":[\"\",\"\"],\"manual\":null,\"channels\":2,") != std::string::npos);
		CHECK(unit.with([&] { return unit.commands; }) == 0);
		fs::remove(config_file);
		start();
	}
	auto c = switch_config(sw_path);
	c.names[1] = "Server B";
	c.colors[0] = "#A1b2C3";
	CHECK(apply(c).empty());
	CHECK(load().colors[0] == "#A1b2C3" && status_json().find("\"colors\":[\"#A1b2C3\",\"\",\"\",\"\"]") != std::string::npos);
	CHECK(status_json().find("\"manual\":null") != std::string::npos);
	CHECK(fs::exists(config_file) && load().names[1] == "Server B" && load().enabled);
	CHECK(system::serial_ports::owner(sw_path) == xh::owner_name);
	CHECK(eventually([&] { return status_json().find("\"link\":\"online\"") != std::string::npos; }));
	CHECK(status_json().find("\"Server B\"") != std::string::npos);
	CHECK(status_json().find("\"channels\":4,") != std::string::npos && status_json().find("\"channelEnabled\":[true,true,true,true]") != std::string::npos);
	// Its first report is settled on (the input is stopped for that moment) before anything is asked of it.
	CHECK(eventually([&] { return status_json().find("\"target\":1") != std::string::npos && !hid::input_blocked(); }));
	// --- the computer behind the USB gadget: a key is down, the switch is made, nothing is down afterwards ---
	input::hid::Lane lane;
	CHECK(keyboard(lane, key(4)).wait() == O::written);
	auto base = gadget(0).size();
	CHECK(base >= 8);
	Outcome out;
	CHECK(select(3, false, &out).empty());
	CHECK(out.switched && out.confirmed && out.usb_ready);
	CHECK(unit.active() == 3);
	std::string g = gadget(0);
	CHECK(g.size() >= base + 8 && g.substr(g.size() - 8) == std::string(8, '\0'));
	CHECK(revokes >= 1 && notices >= 1);
	// Input is taken again.
	CHECK(!hid::input_blocked());
	CHECK(keyboard(lane, key(5)).wait() == O::written);
	CHECK(keyboard(lane, Bytes(8, 0)).wait() == O::written);
	// The press of the unit's button: not a command; the writers forget the old computer, and nothing is blocked.
	unit.press(2);
	CHECK(eventually([&] { return status_json().find("\"channel\":2") != std::string::npos; }));
	CHECK(eventually([&] { return !hid::input_blocked(); }));
	CHECK(eventually([&] { return status_json().find("\"switching\":\"\"") != std::string::npos; }));
	// The pages and the journal are told that it was the switch's own button, and which channel it left.
	CHECK(status_json().find("\"manual\":{\"channel\":2,\"previous\":3,\"at\":\"2") != std::string::npos, status_json());
	CHECK(eventually([&] { return by_hand == 231; }), hand_log);
	CHECK(keyboard(lane, key(6)).wait() == O::written);
	CHECK(keyboard(lane, Bytes(8, 0)).wait() == O::written);

	// Input that arrives while a switch is made is refused, not queued for the next computer.
	{
		unit.with([&] { unit.apply_delay_ms = 400; });
		auto sw = std::async(std::launch::async, [&] { return select(1); });
		CHECK(eventually([&] { return hid::input_blocked(); }));
		// The status says the input is held from the moment the command is out, not only once it is confirmed.
		CHECK(eventually([&] { return status_json().find("\"switching\":\"switching\"") != std::string::npos; }));
		CHECK(status_json().find("\"target\":0,\"inputHeld\":true,\"pending\":1") != std::string::npos, status_json());
		auto late = keyboard(lane, key(7));
		CHECK(late.wait() == O::refused);
		CHECK(sw.get().empty());
		CHECK(unit.active() == 1);
		// A change asked for here: the one made by hand is no longer the news.
		CHECK(status_json().find("\"manual\":null") != std::string::npos);
		unit.with([&] { unit.apply_delay_ms = 0; });
		// Two switches at once: the second is told so.
		unit.with([&] { unit.apply_delay_ms = 300; });
		auto first = std::async(std::launch::async, [&] { return select(2); });
		CHECK(eventually([&] { return status_json().find("\"switching\":\"switching\"") != std::string::npos; }));
		CHECK(select(3) == "the KVM switch is busy with another change");
		CHECK(first.get().empty());
		unit.with([&] { unit.apply_delay_ms = 0; });
	}

	// A command the unit does not follow while it goes on reporting where it is: a report from during the wait
	// proves nothing, so the input is stopped; the report that comes after the wait says it stayed, and the input
	// goes on to that computer without a change by hand being told.
	{
		int was = unit.active();
		std::string hands = status_json().substr(status_json().find("\"manual\":"), 16);
		unit.with([&] { unit.ignore_commands = true; });
		auto e1 = select(4);
		CHECK(e1.find("did not report channel 4") != std::string::npos && e1.find("not known") != std::string::npos, e1);
		CHECK(confirm(4, pending_id() + 1).find("changed again since") != std::string::npos);
		CHECK(eventually([&] { return !hid::input_blocked(); }));
		CHECK(status_json().find("\"target\":" + std::to_string(was) + ",\"inputHeld\":false") != std::string::npos, status_json());
		CHECK(status_json().substr(status_json().find("\"manual\":"), 16) == hands);
		CHECK(confirm(4, 1) == "the connected computer is known; there is nothing to confirm");
		unit.with([&] { unit.ignore_commands = false; });
	}
	// A unit that says nothing after the command: which computer is connected is not known, and no input is taken
	// until it speaks again.
	{
		unit.with([&] { unit.mute = true; });
		auto e1 = select(4);
		CHECK(e1.find("not known") != std::string::npos && hid::input_blocked(), e1);
		CHECK(status_json().find("\"target\":0,\"inputHeld\":true,\"pending\":4") != std::string::npos, status_json());
		CHECK(keyboard(lane, key(9)).wait() == O::refused);
		// A change of the setting that restarts the reader is no evidence of the computer: the hold stays.
		{
			auto id = pending_id();
			auto longer = current();
			longer.device.confirm_timeout_ms += 100;
			CHECK(apply(longer).empty() && hid::input_blocked());
			CHECK(status_json().find("\"inputHeld\":true,\"pending\":4") != std::string::npos && pending_id() > id, status_json());
			CHECK(keyboard(lane, key(9)).wait() == O::refused);
		}
		unit.with([&] { unit.mute = false; });
		CHECK(eventually([&] { return !hid::input_blocked(); }));
		CHECK(eventually([&] { return status_json().find("\"target\":4,\"inputHeld\":false,\"pending\":0,\"pendingId\":0") != std::string::npos; }), status_json());
		CHECK(keyboard(lane, key(9)).wait() == O::written && keyboard(lane, Bytes(8, 0)).wait() == O::written);
	}
	// A button of the unit pressed while the new computer settles is not lost: the switch ends on that channel,
	// does not say the one asked for is connected, and the change by hand is told.
	{
		std::atomic<int> asked{0};
		hooks.usb_ready = [&]() -> std::optional<bool> {
			if (unit.active() == 2 && asked++ == 0) {
				unit.press(3);
				std::this_thread::sleep_for(300ms);
			}
			return true;
		};
		Outcome o;
		auto e1 = select(2, false, &o);
		CHECK(e1 == "channel 2 was selected, and then channel 3 at the switch itself" && !o.confirmed, e1);
		CHECK(status_json().find("\"manual\":{\"channel\":3,\"previous\":") != std::string::npos && status_json().find("\"target\":3") != std::string::npos, status_json());
		CHECK(!hid::input_blocked());
		hooks.usb_ready = [&]() -> std::optional<bool> { return usb_up.load(); };
	}
	// Buttons pressed again and again while it settles: after the last round nothing is taken for settled, the
	// request does not say it worked, and the input opens only on the channel the switch ends on.
	{
		const int presses[] = {3, 4, 3, 2, 1};
		std::atomic<int> next{0};
		hooks.usb_ready = [&]() -> std::optional<bool> {
			int i = next++;
			if (i < 5) {
				unit.press(presses[i]);
				std::this_thread::sleep_for(250ms);
			}
			return true;
		};
		Outcome o;
		auto e1 = select(2, false, &o);
		CHECK(e1.find("went on changing its channel") != std::string::npos && !o.confirmed, e1);
		CHECK(eventually([&] { return status_json().find("\"target\":1,\"inputHeld\":false") != std::string::npos && !hid::input_blocked(); }), status_json());
		hooks.usb_ready = [&]() -> std::optional<bool> { return usb_up.load(); };
	}
	// A change of the HID transport asked for while a switch settles waits for it, and the input is open at the
	// end of both (each of them stops the input and gives it back).
	{
		std::atomic<bool> hold{true};
		hooks.usb_ready = [&]() -> std::optional<bool> {
			while (hold) std::this_thread::sleep_for(10ms);
			return true;
		};
		auto sw = std::async(std::launch::async, [&] { return select(1); });
		CHECK(eventually([&] { return status_json().find("\"switching\":\"settling\"") != std::string::npos; }));
		Ch9329Emulator chip(chip_path);
		auto change = std::async(std::launch::async, [&] { return hid_setup::apply(chip_config(chip_path)); });
		std::this_thread::sleep_for(300ms);
		CHECK(change.wait_for(0ms) != std::future_status::ready && hid::input_blocked());
		hold = false;
		auto e_sw = sw.get(), e_change = change.get();
		CHECK(e_sw.empty() && e_change.empty(), e_sw + " / " + e_change);
		CHECK(!hid::input_blocked(), status_json());
		CHECK(hid_setup::apply(hid_setup::Config{}).empty() && !hid::input_blocked());
		hooks.usb_ready = [&]() -> std::optional<bool> { return usb_up.load(); };
	}
	// A unit that never says it followed (variant 2), with a USB that is there all along: nothing is taken for
	// proof, no input goes anywhere until a person says which computer is on the screen.
	{
		unit.variant = 2;
		unit.heartbeat_ms = 0;
		unit.with([&] { unit.ignore_commands = true; });
		CHECK(apply(switch_config(sw_path, 2)).empty());
		Outcome o;
		CHECK(select(2, false, &o).empty() && o.switched && !o.confirmed && o.needs_confirmation && !o.usb_ready);
		CHECK(hid::input_blocked() && keyboard(lane, key(10)).wait() == O::refused);
		CHECK(status_json().find("\"inputHeld\":true,\"pending\":2") != std::string::npos, status_json());
		CHECK(confirm(9, pending_id()) == "the KVM switch has channels 1 to 4" && hid::input_blocked());
		// A second switch while the first is unanswered: the answer to the first question is not taken for the
		// second, whichever channel it names.
		auto first = pending_id();
		CHECK(select(3).empty() && pending_id() > first && hid::input_blocked());
		CHECK(confirm(2, first).find("changed again since") != std::string::npos && hid::input_blocked());
		CHECK(confirm(3, first).find("changed again since") != std::string::npos && hid::input_blocked());
		// The person sees that it did not follow, and says where it is.
		CHECK(confirm(1, pending_id()).empty() && !hid::input_blocked());
		CHECK(status_json().find("\"target\":1,\"inputHeld\":false") != std::string::npos, status_json());
		CHECK(keyboard(lane, key(10)).wait() == O::written && keyboard(lane, Bytes(8, 0)).wait() == O::written);
		// Turning the switch off gives the input back too.
		unit.with([&] { unit.ignore_commands = false; });
		CHECK(select(3).empty() && hid::input_blocked());
		auto none = current();
		none.enabled = false;
		CHECK(apply(none).empty() && !hid::input_blocked());
		unit.variant = 3;
		unit.heartbeat_ms = 100;
		CHECK(apply(c).empty());
		// (its first report is settled on before anything else is asked of it)
		CHECK(eventually([&] { return status_json().find("\"target\":0") == std::string::npos && !hid::input_blocked(); }));
	}
	// The new computer's USB does not come up: switched, with the warning.
	{
		usb_up = false;
		Outcome o;
		CHECK(select(4, false, &o).empty());
		CHECK(o.switched && !o.usb_ready && o.warning.find("USB did not come up") != std::string::npos);
		usb_up = true;
	}
	// The switch's port is lost: nothing is switched, nothing is released needlessly into a dead end.
	{
		unit.disconnect();
		CHECK(eventually([&] { return status_json().find("\"link\":\"offline\"") != std::string::npos; }));
		auto e1 = select(1);
		CHECK(e1.find("is not connected") != std::string::npos && !hid::input_blocked(), e1 + " / " + status_json());
		unit.reconnect();
		CHECK(eventually([&] { return status_json().find("\"link\":\"online\"") != std::string::npos; }, 10s));
	}

	// --- the computer behind a CH9329: a release that cannot be written stops the switch unless forced ---
	{
		Ch9329Emulator chip(chip_path);
		CHECK(hid_setup::apply(chip_config(chip_path)).empty());
		CHECK(hid_setup::link()->wait_ready(5s));
		CHECK(keyboard(lane, key(8)).wait() == O::written);
		CHECK(chip.with([&] { return chip.keyboard[2]; }) == 8);
		// The chip stops answering, the key is still down on the computer.
		chip.with([&] { chip.dead = true; });
		auto refused = select(2);
		CHECK(refused.find("could not be released") != std::string::npos && refused.find("was not switched away") != std::string::npos, refused);
		CHECK(unit.active() != 2 && !hid::input_blocked());
		// Forced: the switch is made; the release is owed to the computer and written when the chip is back.
		auto forced = select(2, true);
		CHECK(forced.empty() && unit.active() == 2, forced + " / " + std::to_string(unit.active()));
		chip.with([&] { chip.dead = false; });
		CHECK(chip.until([&] { return chip.keyboard[2] == 0; }, 10s));
		CHECK(hid_setup::apply(hid_setup::Config{}).empty());
	}

	// The KVM switch's own port can be changed or turned off; the old port is free again.
	auto off = current();
	off.enabled = false;
	CHECK(apply(off).empty());
	CHECK(system::serial_ports::owner(sw_path).empty() && select(1) == "the KVM switch is not enabled");
	CHECK(load().enabled == false);
	stop();
	// What is saved is read at the next start.
	CHECK(apply(c).empty());
	stop();
	CHECK(system::serial_ports::owner(sw_path).empty());
	start();
	CHECK(current().enabled && current().names[1] == "Server B" && system::serial_ports::owner(sw_path) == xh::owner_name);
	stop();
	// A saved setting that cannot be used: the switch stays off and says why in the log; nothing throws.
	std::ofstream(config_file) << R"({"enabled":true,"variant":9})";
	start();
	CHECK(!current().enabled);
	stop();
	fs::remove(config_file);
}

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	root = std::string(argv[1]) + "/xh-hk4401";
	fs::remove_all(root);
	fs::create_directories(root + "/flags");
	fs::create_directories(root + "/gadget/functions/hid.GS2");
	std::ofstream(root + "/gadget/functions/hid.GS2/report_desc", std::ios::binary) << std::string("\x05\x01\x85\x01", 4);
	input::hid::device_prefix = root + "/hidg";
	input::hid::flags_dir = root + "/flags";
	input::hid::gadget_dir = root + "/gadget";
	input::hid_setup::config_file = root + "/hid-backend.json";
	input::control::mode_file = root + "/ai-control.mode";
	for (int d = 0; d < 3; d++) std::ofstream(root + "/hidg" + std::to_string(d));

	std::atomic<bool> stop{false};
	std::thread loop_thread([&] {
		while (!stop) {
			loop::drain();
			std::this_thread::sleep_for(1ms);
		}
	});
	input::hid::start();
	input::hid_setup::start();

	protocol();
	device(root + "/ttyXH");
	switching(root + "/ttyXH", root + "/ttyCH");

	input::hid_setup::stop();
	input::hid::stop();
	stop = true;
	loop_thread.join();
	return finish("xh_hk4401_test");
}
