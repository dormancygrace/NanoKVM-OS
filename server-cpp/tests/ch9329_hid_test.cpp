// The HID writers (input/hid.cpp) with a CH9329 as their transport (input/hid_setup.cpp), against the emulated chip
// of ch9329_emulator.hpp: what the computer behind the chip ends up holding after reports, failures, lost answers,
// a closed lane, a change of owner, a change of transport and a full queue. The gadget's device files are plain
// files, as in hid_writer_test: reports must show up there only while the gadget is the transport.
#include "ch9329_emulator.hpp"
#include "check.hpp"
#include "common/loop.hpp"
#include "input/hid.hpp"
#include "input/hid_setup.hpp"
#include "system/serial_ports.hpp"
#include "usb/core_hooks.hpp"

#include <filesystem>
#include <fstream>
#include <future>

using namespace nkos;
using namespace nkos::input;
using namespace std::chrono_literals;
namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;
using O = hid::Outcome;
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

std::size_t gadget_bytes(int d) { return fs::file_size(root + "/hidg" + std::to_string(d)); }

struct Sent {
	std::shared_ptr<std::atomic<O>> outcome = std::make_shared<std::atomic<O>>(O::none);
	std::shared_ptr<hid::Failure> failure = std::make_shared<hid::Failure>();
	std::shared_ptr<std::promise<bool>> done = std::make_shared<std::promise<bool>>();
	std::future<bool> future = done->get_future();
	O wait()
	{
		future.get();
		return outcome->load();
	}
	bool ready() { return future.wait_for(0s) == std::future_status::ready; }
};

enum { keyboard = 0, mouse = 1, media = 2 };

Sent queue(hid::Lane &lane, int where, Bytes data, std::shared_ptr<control::Cancel> operation = nullptr)
{
	Sent s;
	hid::Report r;
	r.data = std::move(data);
	r.outcome = s.outcome;
	r.failure = s.failure;
	if (operation) {
		r.reservation = control::Reservation::for_operation(operation);
		r.complete_reservation = false;
	}
	r.complete = [done = s.done](bool) { done->set_value(true); };
	if (where == keyboard) lane.keyboard(std::move(r));
	else if (where == mouse) lane.mouse(std::move(r));
	else lane.media(std::move(r));
	return s;
}
O send(hid::Lane &lane, int where, Bytes data, std::shared_ptr<control::Cancel> operation = nullptr)
{
	return queue(lane, where, std::move(data), std::move(operation)).wait();
}
// A report nobody waits for, as a page's pointer sends them: only a reservation.
void post(hid::Lane &lane, Bytes data, const std::shared_ptr<control::Cancel> &operation)
{
	hid::Report r;
	r.data = std::move(data);
	r.reservation = control::Reservation::for_operation(operation);
	lane.mouse(std::move(r));
}

Bytes key(std::uint8_t usage, std::uint8_t modifiers = 0) { return {modifiers, 0, usage, 0, 0, 0, 0, 0}; }
const Bytes keys_up(8, 0);
Bytes absolute(std::uint8_t buttons, std::uint16_t x, std::uint16_t y, std::uint8_t wheel = 0)
{
	return {buttons, static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(x >> 8), static_cast<std::uint8_t>(y),
	        static_cast<std::uint8_t>(y >> 8), wheel, 0};
}
Bytes relative(std::uint8_t buttons, int dx, int dy, int wheel = 0)
{
	return {buttons, static_cast<std::uint8_t>(dx), static_cast<std::uint8_t>(dy), static_cast<std::uint8_t>(wheel), 0};
}

hid_setup::Config chip_config(const std::string &device, int timeout_ms = 120)
{
	hid_setup::Config c;
	c.backend = "ch9329";
	c.ch9329.device = device;
	c.ch9329.response_timeout_ms = timeout_ms;
	return c;
}

bool ready(std::chrono::milliseconds timeout = 5s)
{
	auto link = hid_setup::link();
	return link && link->wait_ready(timeout);
}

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

// What the loop thread knows (the LEDs, the capabilities), asked on it.
template <typename F>
auto on_loop(F f)
{
	std::promise<decltype(f())> p;
	auto fut = p.get_future();
	loop::post([&] { p.set_value(f()); });
	return fut.get();
}

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	root = std::string(argv[1]) + "/ch9329-hid";
	fs::remove_all(root);
	fs::create_directories(root + "/flags");
	fs::create_directories(root + "/gadget/functions/hid.GS2");
	std::ofstream(root + "/gadget/functions/hid.GS2/report_desc", std::ios::binary) << std::string("\x05\x01\x85\x01", 4);
	hid::device_prefix = root + "/hidg";
	hid::flags_dir = root + "/flags";
	hid::gadget_dir = root + "/gadget";
	hid_setup::config_file = root + "/hid-backend.json";
	control::mode_file = root + "/ai-control.mode";
	for (int d = 0; d < 3; d++) std::ofstream(root + "/hidg" + std::to_string(d));

	std::atomic<bool> stop{false};
	std::thread loop_thread([&] {
		while (!stop) {
			loop::drain();
			std::this_thread::sleep_for(1ms);
		}
	});
	hid::start();
	hid_setup::start();  // no setting saved: the gadget
	CHECK(hid_setup::current().backend == "gadget" && !hid::backend());
	CHECK(hid::capabilities().backend == "gadget");

	std::string device = root + "/ttyCH";
	auto chip = std::make_unique<Ch9329Emulator>(device);
	auto lane = std::make_unique<hid::Lane>();

	// --- the setting -------------------------------------------------------------------------------------------
	// A port that is another function's: refused by name, nothing saved, the gadget stays.
	{
		std::string e;
		auto terminal = system::serial_ports::acquire(device, "the serial terminal", system::serial_ports::Hold::session, e);
		CHECK(hid_setup::apply(chip_config(device)) == device + " is in use by the serial terminal");
		CHECK(hid_setup::current().backend == "gadget" && !fs::exists(hid_setup::config_file) && !hid::backend());
	}
	{
		std::string e;
		auto sw = system::serial_ports::acquire(device, "XH-HK4401 switch", system::serial_ports::Hold::service, e);
		CHECK(hid_setup::apply(chip_config(device)) == device + " is reserved by XH-HK4401 switch");
		auto ups = system::serial_ports::acquire(root + "/ttyUPS", "the UPS driver (NUT)", system::serial_ports::Hold::service, e);
		CHECK(hid_setup::apply(chip_config(root + "/ttyUPS")) == root + "/ttyUPS is reserved by the UPS driver (NUT)");
	}
	auto bad = chip_config(device);
	bad.ch9329.baud = 14400;
	CHECK(!hid_setup::apply(bad).empty() && system::serial_ports::owner(device).empty());
	bad = chip_config(device);
	bad.backend = "ps2";
	CHECK(!hid_setup::apply(bad).empty());

	// The gadget carries a report; then the CH9329 becomes the transport and the gadget gets nothing more.
	CHECK(send(*lane, keyboard, key(4)) == O::written && send(*lane, keyboard, keys_up) == O::written);
	CHECK(gadget_bytes(0) == 16, std::to_string(gadget_bytes(0)));
	CHECK(hid_setup::apply(chip_config(device)).empty());
	CHECK(fs::exists(hid_setup::config_file) && hid_setup::load().backend == "ch9329" && hid_setup::load().ch9329.device == device);
	CHECK(system::serial_ports::owner(device) == "CH9329 HID backend");
	CHECK(ready());
	// The port is the backend's now: the terminal is told so.
	{
		std::string e;
		CHECK(!system::serial_ports::acquire(device, "the serial terminal", system::serial_ports::Hold::session, e));
		CHECK(e == device + " is reserved by CH9329 HID backend", e);
	}

	// --- capabilities and LEDs ----------------------------------------------------------------------------------
	{
		auto c = hid::capabilities();
		CHECK(c.backend == "ch9329" && c.keyboard && c.keyboard_max_usage == 0x91 && c.media && c.system && c.relative && c.absolute);
		CHECK(c.buttons == 0x07 && c.wheel && !c.pan && c.leds && c.keyboard_protocol.empty());
		auto f = hid::input_functions();
		CHECK(f.keyboard && f.relative && f.absolute);
		// The gadget's settings say nothing about this transport.
		std::ofstream(root + "/flags/usb.off");
		CHECK(hid::capabilities().keyboard && hid::input_functions().absolute);
		fs::remove(root + "/flags/usb.off");
		chip->with([&] { chip->leds = 0x02; });
		hid_setup::link()->poll_now();
		CHECK(eventually([&] { return on_loop([] { auto s = hid::led_status(); return s.known && s.caps_lock && !s.num_lock && s.keyboard_enabled; }); }));
	}

	// --- keyboard ----------------------------------------------------------------------------------------------
	CHECK(send(*lane, keyboard, key(4)) == O::written);
	CHECK(chip->with([&] { return chip->keyboard[2] == 4 && chip->keyboard[0] == 0; }));
	CHECK(send(*lane, keyboard, {0x05, 0, 4, 5, 6, 7, 8, 9}) == O::written);  // Ctrl+Alt and six keys
	CHECK(chip->with([&] { return chip->keyboard[0] == 5 && chip->keyboard[7] == 9; }));
	CHECK(send(*lane, keyboard, keys_up) == O::written && chip->keys_up());
	// (the change of transport released everything on the gadget's computer first: 8 more bytes on its keyboard)
	std::size_t gadget_size[3] = {gadget_bytes(0), gadget_bytes(1), gadget_bytes(2)};
	CHECK(gadget_size[0] == 24, std::to_string(gadget_size[0]));
	// A key the chip is not known to take: not sent, told apart, and the keyboard goes on as it was.
	{
		CHECK(send(*lane, keyboard, key(4)) == O::written);
		int before = chip->with([&] { return chip->keyboard_reports; });
		auto s = queue(*lane, keyboard, {0, 0, 4, 0xA5, 0, 0, 0, 0});
		CHECK(s.wait() == O::unsupported && s.failure->what.find("0xa5") != std::string::npos, s.failure->what);
		CHECK(chip->with([&] { return chip->keyboard_reports; }) == before && chip->with([&] { return chip->keyboard[2]; }) == 4);
		CHECK(send(*lane, keyboard, keys_up) == O::written);
	}

	// --- mouse --------------------------------------------------------------------------------------------------
	chip->with([&] { chip->relative_dx = chip->relative_dy = chip->wheel = 0; });
	CHECK(send(*lane, mouse, relative(0, 10, -3, 1)) == O::written);
	CHECK(send(*lane, mouse, {0, 0xF6, 0x03, 0x00}) == O::written);  // an old page's 4 bytes
	CHECK(chip->with([&] { return chip->relative_dx == 0 && chip->relative_dy == 0 && chip->wheel == 1; }));
	CHECK(send(*lane, mouse, absolute(0, 32767, 16384)) == O::written);
	CHECK(chip->with([&] { return chip->absolute_x == 4095 && chip->absolute_y == 2048; }));
	// A drag, then the other kind of mouse: the absolute buttons come up, where the pointer is, before the
	// relative report (the chip's two mice are two reports: each releases its own buttons).
	CHECK(send(*lane, mouse, absolute(1, 1000, 1000)) == O::written && send(*lane, mouse, absolute(1, 8000, 2000)) == O::written);
	CHECK(chip->with([&] { return chip->absolute_buttons == 1 && chip->absolute_x == 1000; }));
	chip->with([&] { chip->history.clear(); });
	CHECK(send(*lane, mouse, relative(2, 1, 1)) == O::written);
	chip->with([&] {
		CHECK(chip->history.size() == 2 && chip->history[0] == Bytes({0x04, 0x02, 0x00, 0xE8, 0x03, 0xFA, 0x00, 0x00}));
		CHECK(chip->absolute_buttons == 0 && chip->relative_buttons == 2);
	});
	// ... and back: the relative button comes up before the absolute report.
	CHECK(send(*lane, mouse, absolute(0, 5, 5)) == O::written && chip->with([&] { return chip->relative_buttons == 0; }));
	// What the chip's mouse does not have is not sent and not called sent.
	{
		int before = chip->with([&] { return chip->commands; });
		CHECK(send(*lane, mouse, relative(0x08, 0, 0)) == O::unsupported);          // the back button
		CHECK(send(*lane, mouse, {0, 0, 0, 0, 1}) == O::unsupported);                // the horizontal wheel
		CHECK(send(*lane, media, {hid::consumer_report_id, 0x6F, 0x00}) == O::unsupported);  // a key the chip lacks
		CHECK(chip->with([&] { return chip->commands; }) == before);
	}
	// Media and system keys.
	CHECK(send(*lane, media, {hid::consumer_report_id, 0xE2, 0x00}) == O::written && chip->with([&] { return chip->media[0] == 4; }));
	CHECK(send(*lane, media, {hid::consumer_report_id, 0, 0}) == O::written && chip->with([&] { return chip->media[0] == 0; }));
	CHECK(send(*lane, media, {hid::system_report_id, hid::system_sleep}) == O::written && chip->with([&] { return chip->acpi == 2; }));
	// The global release: everything, the pointer left where it is.
	CHECK(send(*lane, keyboard, key(4, 2)) == O::written && send(*lane, mouse, absolute(4, 20000, 10000)) == O::written);
	CHECK(hid::release_all_wait(3s).empty());
	CHECK(chip->with([&] { return chip->absolute_x == ch9329::scale_absolute(20000) && chip->absolute_y == ch9329::scale_absolute(10000); }));

	// A change of the gadget (the USB settings) does not stop this transport's input.
	{
		auto resume = hid::hold_closed();
		CHECK(send(*lane, keyboard, key(4)) == O::written && send(*lane, keyboard, keys_up) == O::written);
		resume();
	}

	// --- both writers at once -----------------------------------------------------------------------------------
	{
		chip->with([&] { chip->keyboard_reports = chip->relative_reports = 0, chip->relative_dx = 0; });
		std::thread m([&] {
			for (int i = 0; i < 100; i++) CHECK(send(*lane, mouse, relative(0, 1, 0)) == O::written);
		});
		for (int i = 0; i < 50; i++) CHECK(send(*lane, keyboard, i % 2 ? keys_up : key(4)) == O::written);
		m.join();
		CHECK(chip->with([&] { return chip->keyboard_reports == 50 && chip->relative_reports == 100 && chip->relative_dx == 100; }) && chip->keys_up());
	}

	// --- a reservation that ends while its report waits for the wire -------------------------------------------------
	{
		chip->with([&] { chip->latency_ms = 90; });
		auto operation = std::make_shared<control::Cancel>();
		auto slow = queue(*lane, mouse, relative(0, 1, 0));             // has the wire for 90 ms
		std::this_thread::sleep_for(20ms);
		int before = chip->with([&] { return chip->keyboard_reports; });
		auto typed = queue(*lane, keyboard, key(7), operation);         // waits for it
		std::this_thread::sleep_for(20ms);
		operation->cancel("cancelled");
		CHECK(typed.wait() == O::refused && slow.wait() == O::written);
		chip->with([&] { chip->latency_ms = 0; });
		CHECK(chip->with([&] { return chip->keyboard_reports; }) == before && chip->keys_up());
	}

	// --- a lane that goes away ---------------------------------------------------------------------------------------
	{
		auto other = std::make_unique<hid::Lane>();
		CHECK(send(*other, keyboard, key(9)) == O::written && send(*other, mouse, absolute(1, 100, 100)) == O::written);
		other.reset();
		CHECK(chip->until([&] { return chip->keyboard[2] == 0 && chip->absolute_buttons == 0; }));
	}
	// The release of a lane that goes away is lost on the wire: nobody sends anything after it, and the key still
	// comes up (the release stays owed and is written when the line is clean again).
	{
		auto other = std::make_unique<hid::Lane>();
		CHECK(send(*other, keyboard, key(10)) == O::written);
		chip->with([&] { chip->ignore_commands = 1; });
		other.reset();
		CHECK(chip->until([&] { return chip->keyboard[2] == 0; }, 6s));
		CHECK(ready());
	}
	// A key whose answer is lost: the report is uncertain (failed), the key may be down, and it comes up without
	// any further input.
	{
		chip->with([&] { chip->lose_answers = 1; });
		auto s = queue(*lane, keyboard, key(11));
		CHECK(s.wait() == O::failed && !s.failure->not_read && s.failure->what.find("did not answer") != std::string::npos, s.failure->what);
		CHECK(chip->with([&] { return chip->keyboard[2]; }) == 11);
		CHECK(chip->until([&] { return chip->keyboard[2] == 0; }, 6s));
		// Reports sent while the line is being cleared are known not to have been sent.
		chip->with([&] { chip->lose_answers = 1; });
		CHECK(send(*lane, mouse, relative(0, 1, 1)) == O::failed);
		auto during = queue(*lane, mouse, relative(0, 1, 1));
		CHECK(during.wait() == O::not_read && during.failure->what.find("recovering") != std::string::npos, during.failure->what);
		CHECK(ready());
		CHECK(send(*lane, mouse, relative(0, 1, 1)) == O::written);
	}

	// --- an old owner's lane after a new owner took over ------------------------------------------------------------------
	{
		auto old_lane = std::make_unique<hid::Lane>();
		auto old_owner = std::make_shared<control::Cancel>(), new_owner = std::make_shared<control::Cancel>();
		CHECK(send(*old_lane, keyboard, key(12), old_owner) == O::written);
		// Control moves: the old owner's reservation ends and everything is released (as a page's revoke does).
		old_owner->cancel("control moved");
		CHECK(hid::release_all_wait(3s).empty() && chip->keys_up());
		CHECK(send(*lane, keyboard, key(13), new_owner) == O::written);
		// The old lane closes afterwards: its release is not written, the new owner's key stays down.
		int before = chip->with([&] { return chip->keyboard_reports; });
		old_lane.reset();
		std::this_thread::sleep_for(200ms);
		CHECK(chip->with([&] { return chip->keyboard_reports; }) == before && chip->with([&] { return chip->keyboard[2]; }) == 13);
		CHECK(send(*lane, keyboard, keys_up, new_owner) == O::written);
	}

	// --- a barrier ---------------------------------------------------------------------------------------------------------
	{
		chip->with([&] { chip->latency_ms = 100; });
		auto first = queue(*lane, keyboard, key(4));
		std::this_thread::sleep_for(20ms);
		auto stale1 = queue(*lane, keyboard, key(5)), stale2 = queue(*lane, keyboard, key(6));
		hid::barrier();
		auto fresh = queue(*lane, keyboard, keys_up);
		CHECK(first.wait() == O::written && stale1.wait() == O::dropped && stale2.wait() == O::dropped && fresh.wait() == O::written);
		chip->with([&] { chip->latency_ms = 0; });
		CHECK(chip->keys_up() && chip->with([&] { return chip->history.back(); }) == Bytes({0x02, 0, 0, 0, 0, 0, 0, 0, 0}));
		// Input paused (a switch of the computer): nothing is taken, releases still go.
		CHECK(send(*lane, mouse, absolute(1, 50, 50)) == O::written);
		hid::block_input(true);
		auto refused = queue(*lane, keyboard, key(4));
		CHECK(refused.wait() == O::refused && refused.failure->what.find("paused") != std::string::npos);
		CHECK(hid::release_all_wait(3s).empty() && chip->all_up());
		hid::block_input(false);
		CHECK(send(*lane, keyboard, keys_up) == O::written);
	}

	// --- a slow wire: the pointer's reports are folded, nothing else is ---------------------------------------------------------
	{
		chip->with([&] { chip->baud = 9600, chip->absolute_reports = chip->relative_reports = 0, chip->relative_dx = chip->relative_dy = chip->wheel = 0; });
		auto pointer = std::make_shared<control::Cancel>();
		// 300 positions in a burst (a mouse moved across the screen): the last one is where the pointer ends, and
		// far fewer reports went over the wire.
		for (int i = 1; i <= 300; i++) post(*lane, absolute(0, static_cast<std::uint16_t>(i * 100), static_cast<std::uint16_t>(i * 50)), pointer);
		CHECK(send(*lane, mouse, absolute(0, 30000, 15000)) == O::written);
		int reports = chip->with([&] { return chip->absolute_reports; });
		CHECK(reports < 60 && chip->with([&] { return chip->absolute_x == ch9329::scale_absolute(30000); }), std::to_string(reports));
		// Relative movement: every unit arrives, in fewer reports.
		for (int i = 0; i < 300; i++) post(*lane, relative(0, 3, -2), pointer);
		CHECK(send(*lane, mouse, relative(0, 0, 0)) == O::written);
		chip->with([&] {
			CHECK(chip->relative_dx == 900 && chip->relative_dy == -600, std::to_string(chip->relative_dx));
			CHECK(chip->relative_reports < 100, std::to_string(chip->relative_reports));
		});
		// Presses, releases and wheel steps in the stream are each sent, in order.
		chip->with([&] { chip->history.clear(), chip->wheel = 0; });
		for (int i = 0; i < 20; i++) post(*lane, relative(0, 1, 0), pointer);
		post(*lane, relative(1, 0, 0), pointer);
		for (int i = 0; i < 20; i++) post(*lane, relative(1, 1, 0), pointer);
		post(*lane, relative(0, 0, 0), pointer);
		for (int i = 0; i < 5; i++) post(*lane, relative(0, 0, 0, 1), pointer);
		CHECK(send(*lane, mouse, relative(0, 0, 0)) == O::written);
		chip->with([&] {
			int presses = 0, releases = 0, down_moves = 0;
			std::uint8_t last = 0;
			for (const auto &h : chip->history) {
				if (h[0] != 0x05) continue;
				if (h[2] && !last) presses++;
				if (!h[2] && last) releases++;
				if (h[2]) down_moves += static_cast<std::int8_t>(h[3]);
				last = h[2];
			}
			CHECK(presses == 1 && releases == 1 && down_moves == 20 && chip->wheel == 5);
		});
		// The keyboard is not held up by a pointer that never stops: its report waits for one mouse report.
		std::atomic<bool> flood{true};
		std::thread mover([&] {
			while (flood) {
				for (int i = 0; i < 50; i++) post(*lane, absolute(0, static_cast<std::uint16_t>(i), 5), pointer);
				std::this_thread::sleep_for(5ms);
			}
		});
		std::this_thread::sleep_for(100ms);
		auto worst = 0ms;
		for (int i = 0; i < 6; i++) {
			auto t0 = Clock::now();
			CHECK(send(*lane, keyboard, i % 2 ? keys_up : key(4)) == O::written);
			worst = std::max(worst, std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0));
		}
		flood = false;
		mover.join();
		CHECK(worst < 150ms, std::to_string(worst.count()) + " ms");
		CHECK(send(*lane, mouse, relative(0, 0, 0)) == O::written);

		// A full queue: the reports beyond it fail (they are not silently lost), and once the queue is worked off
		// everything is released, since one of them may have been a release.
		chip->with([&] { chip->baud = 0, chip->latency_ms = 100; });
		auto blocker = queue(*lane, keyboard, key(20));
		std::this_thread::sleep_for(20ms);
		chip->with([&] { chip->latency_ms = 0; });
		std::vector<Sent> burst;
		for (int i = 0; i < 2100; i++) burst.push_back(queue(*lane, keyboard, key(21)));
		int dropped = 0, written = 0;
		for (auto &s : burst) {
			O o = s.wait();
			dropped += o == O::dropped;
			written += o == O::written;
		}
		CHECK(blocker.wait() == O::written);
		CHECK(dropped >= 50 && written >= 2000 && dropped + written == 2100, std::to_string(dropped) + "/" + std::to_string(written));
		CHECK(chip->until([&] { return chip->keyboard[2] == 0; }, 5s));
	}

	// --- the chip is replugged, the computer comes and goes ------------------------------------------------------------------------
	{
		CHECK(send(*lane, keyboard, key(4)) == O::written);
		chip->disconnect();
		CHECK(send(*lane, keyboard, key(5)) != O::written);
		CHECK(eventually([&] { return hid_setup::link()->status().state == ch9329::State::offline; }));
		auto s = queue(*lane, keyboard, key(5));
		CHECK(s.wait() == O::not_read && s.failure->what.find("not connected") != std::string::npos, s.failure->what);
		CHECK(eventually([&] { return on_loop([] { return !hid::led_status().known; }); }));
		// Nothing went to the gadget meanwhile: no fallback.
		CHECK(gadget_bytes(0) == gadget_size[0] && gadget_bytes(1) == gadget_size[1] && gadget_bytes(2) == gadget_size[2]);
		chip->reconnect();
		chip->with([&] { chip->keyboard[2] = 4; });  // what the computer still held
		CHECK(ready(10s) && chip->all_up());
		CHECK(send(*lane, keyboard, key(6)) == O::written && send(*lane, keyboard, keys_up) == O::written);
	}

	// --- the transport is changed with a key held --------------------------------------------------------------------------------
	{
		CHECK(send(*lane, keyboard, key(4, 1)) == O::written && send(*lane, mouse, absolute(1, 9, 9)) == O::written);
		hid_setup::Config gadget;
		// The chip does not answer: the keys cannot be released there, and the change is refused...
		chip->with([&] { chip->dead = true; });
		std::string e = hid_setup::apply(gadget);
		CHECK(e.find("could not be released") != std::string::npos, e);
		CHECK(hid_setup::current().backend == "ch9329" && hid_setup::load().backend == "ch9329" && hid::backend());
		CHECK(!hid::input_blocked());
		chip->with([&] { chip->dead = false; });
		CHECK(ready(10s));
		// ... with the chip there, they come up on it first, and the gadget is the transport after.
		chip->with([&] { chip->keyboard[2] = 4, chip->absolute_buttons = 1; });
		CHECK(hid_setup::apply(gadget).empty());
		CHECK(chip->all_up());
		CHECK(hid_setup::load().backend == "gadget" && !hid::backend() && system::serial_ports::owner(device).empty());
		// (the writers opened the gadget's files anew: they write from the start)
		CHECK(send(*lane, keyboard, key(4)) == O::written && send(*lane, keyboard, keys_up) == O::written);
		std::ifstream in(root + "/hidg0", std::ios::binary);
		std::string head(16, 'x');
		in.read(head.data(), 16);
		CHECK(head == std::string("\0\0\4\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) && hid::capabilities().backend == "gadget");
		// Forced, with a chip that is dead: the change is made.
		CHECK(hid_setup::apply(chip_config(device)).empty() && ready());
		chip->with([&] { chip->dead = true; });
		CHECK(!hid_setup::apply(gadget).empty() && hid_setup::apply(gadget, true).empty() && !hid::backend());
		chip->with([&] { chip->dead = false; });
	}

	// --- the same port with other settings; a restart ------------------------------------------------------------------------------
	{
		CHECK(hid_setup::apply(chip_config(device)).empty() && ready());
		auto faster = chip_config(device);
		faster.ch9329.baud = 115200;
		CHECK(hid_setup::apply(faster).empty() && ready());
		CHECK(hid_setup::link()->settings().baud == 115200 && system::serial_ports::owner(device) == "CH9329 HID backend");
		CHECK(send(*lane, keyboard, key(4)) == O::written && send(*lane, keyboard, keys_up) == O::written);
		// The setting cannot be saved: the old link is back on its port.
		std::string file = hid_setup::config_file;
		hid_setup::config_file = root + "/no-such-directory/hid-backend.json";
		auto slower = chip_config(device);
		slower.ch9329.baud = 38400;
		CHECK(hid_setup::apply(slower).find("could not save") != std::string::npos);
		hid_setup::config_file = file;
		CHECK(hid_setup::current().ch9329.baud == 115200 && ready() && hid_setup::link()->settings().baud == 115200);
		CHECK(send(*lane, keyboard, key(4)) == O::written && send(*lane, keyboard, keys_up) == O::written);
		// The server stops and starts: the saved setting is applied, the port taken again.
		hid_setup::stop();
		CHECK(system::serial_ports::owner(device).empty() && !hid::backend());
		hid_setup::start();
		CHECK(hid_setup::current().backend == "ch9329" && ready() && system::serial_ports::owner(device) == "CH9329 HID backend");
		// It starts with the port taken by something else: the CH9329 stays the transport, unconnected, and says
		// why; nothing goes to the gadget.
		hid_setup::stop();
		{
			std::string e;
			auto ups = system::serial_ports::acquire(device, "the UPS driver (NUT)", system::serial_ports::Hold::service, e);
			hid_setup::start();
			CHECK(hid::backend() && hid_setup::link()->status().last_error == device + " is reserved by the UPS driver (NUT)");
			std::size_t before = gadget_bytes(0);
			auto s = queue(*lane, keyboard, key(4));
			CHECK(s.wait() == O::not_read && gadget_bytes(0) == before);
			hid_setup::stop();
		}
	}

	lane.reset();
	chip.reset();
	stop = true;
	loop_thread.join();
	int status = finish("ch9329_hid");
	std::fflush(nullptr);
	::_exit(status);  // the writers' threads are left as they are
}
