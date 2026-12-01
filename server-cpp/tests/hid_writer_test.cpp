// What the HID writers (input/hid.cpp) put on the gadget's device files, with the three devices as plain files in
// the fixtures directory: the release of an owner's keys and buttons (which devices, where the pointer is left,
// what stays owed when it cannot be written) and what a report's outcome says. The agent hands the input to the
// next owner on the strength of these; a wrong report here presses, releases or moves something on the computer.
#include "check.hpp"
#include "input/hid.hpp"
#include "common/loop.hpp"
#include "usb/core_hooks.hpp"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <future>
#include <mutex>
#include <thread>
#include <unistd.h>

using namespace nkos;
using namespace std::chrono_literals;
namespace hid = input::hid;
namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;

// hid.cpp takes it around a change of the gadget; storage.cpp is not part of this test.
namespace nkos::storage {
std::mutex &gadget_mutex()
{
	static std::mutex m;
	return m;
}
} // namespace nkos::storage

namespace {

std::string root;
const char *names[] = {"keyboard", "relative", "absolute"};

std::string device(int d) { return root + "/hidg" + std::to_string(d); }

std::string hex(const std::string &bytes)
{
	std::string out;
	char h[4];
	for (unsigned char c : bytes) {
		std::snprintf(h, sizeof h, "%02x", c);
		out += h;
	}
	return out;
}

// The reports in a device's file since fresh(), as hex words: the keyboard's are 8 bytes, the relative mouse's 5,
// the absolute function's by their report ID (1 the pointer, 8 bytes; 2 Consumer, 3; 3 System, 2).
std::string written(int d)
{
	std::ifstream f(device(d), std::ios::binary);
	std::string all((std::istreambuf_iterator<char>(f)), {}), out;
	for (std::size_t i = 0; i < all.size();) {
		std::size_t n = d == 0 ? 8 : d == 1 ? 5 : all[i] == 1 ? 8 : all[i] == 2 ? 3 : 2;
		out += (out.empty() ? "" : " ") + hex(all.substr(i, n));
		i += n;
	}
	return out;
}

// Empty device files, opened again by the writers (which then write from their start). Not waited for: what is
// queued next comes after the reopening.
void fresh()
{
	for (int d = 0; d < 3; d++) {
		fs::remove(device(d));
		std::ofstream(device(d));
	}
	hid::open();
}

struct Sent {
	std::shared_ptr<std::atomic<hid::Outcome>> outcome = std::make_shared<std::atomic<hid::Outcome>>(hid::Outcome::none);
	std::shared_ptr<std::promise<bool>> done = std::make_shared<std::promise<bool>>();
	hid::Outcome wait()
	{
		done->get_future().get();
		return outcome->load();
	}
};

// Queues a report with an outcome; operation: its reservation is that operation's.
Sent queue(hid::Lane &lane, int d, Bytes data, std::shared_ptr<input::control::Cancel> operation = nullptr)
{
	Sent s;
	hid::Report r;
	r.data = std::move(data);
	r.outcome = s.outcome;
	if (operation) {
		r.reservation = input::control::Reservation::for_operation(operation);
		r.complete_reservation = false;
	}
	r.complete = [done = s.done](bool) { done->set_value(true); };
	if (d == 0) lane.keyboard(std::move(r));
	else lane.mouse(std::move(r));
	return s;
}
hid::Outcome send(hid::Lane &lane, int d, Bytes data, std::shared_ptr<input::control::Cancel> operation = nullptr)
{
	return queue(lane, d, std::move(data), std::move(operation)).wait();
}

// An absolute report: buttons, x, y (little-endian), wheel.
Bytes absolute(std::uint8_t buttons, std::uint16_t x = 0x1234, std::uint16_t y = 0x5678)
{
	return {buttons, static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(x >> 8), static_cast<std::uint8_t>(y), static_cast<std::uint8_t>(y >> 8), 0};
}
const char *pointer_up_there = "0100341278560000";  // report ID 1, buttons up at (0x1234, 0x5678)

std::string release(bool keyboard, bool relative, bool absolute) { return hid::release_wait({keyboard, relative, absolute}, 3s); }

// Waits until the device's file holds want (a release that is not waited for).
bool settles(int d, const std::string &want)
{
	for (int i = 0; i < 100; i++, std::this_thread::sleep_for(20ms))
		if (written(d) == want) return true;
	return false;
}

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	root = std::string(argv[1]) + "/hid";
	fs::remove_all(root);
	fs::create_directories(root + "/flags");
	fs::create_directories(root + "/gadget/functions/hid.GS2");
	// The absolute function's descriptor has a Report ID item: the normal profile, with the media and system keys.
	std::ofstream(root + "/gadget/functions/hid.GS2/report_desc", std::ios::binary) << std::string("\x05\x01\x85\x01", 4);
	hid::device_prefix = root + "/hidg";
	hid::flags_dir = root + "/flags";
	hid::gadget_dir = root + "/gadget";
	for (int d = 0; d < 3; d++) std::ofstream(device(d));

	// The writers complete a report on the loop: this thread plays it.
	std::atomic<bool> stop{false};
	std::thread loop_thread([&] {
		while (!stop) {
			loop::drain();
			std::this_thread::sleep_for(1ms);
		}
	});
	hid::start();
	hid::Lane lane;
	using O = hid::Outcome;

	// A pointer that only moved: the release of the absolute mouse writes nothing (its buttons are known to be up).
	fresh();
	CHECK(send(lane, 2, absolute(0)) == O::written && written(2) == pointer_up_there, written(2));
	CHECK(release(false, false, true).empty() && written(2) == pointer_up_there, written(2));

	// A held button: one pointer report with the buttons up where the pointer is, and nothing else: no keyboard
	// or relative report, no media or system key report.
	fresh();
	CHECK(send(lane, 2, absolute(1)) == O::written);
	CHECK(release(false, false, true).empty());
	CHECK(written(2) == std::string("0101341278560000 ") + pointer_up_there && written(0).empty() && written(1).empty(), written(2));

	// The keyboard's release is the keyboard's alone.
	fresh();
	CHECK(send(lane, 0, {0, 0, 4, 0, 0, 0, 0, 0}) == O::written);
	CHECK(release(true, false, false).empty());
	CHECK(written(0) == "0000040000000000 0000000000000000" && written(1).empty() && written(2).empty(), written(0));

	// The global release (a control switch): every device, the pointer left where it is, the media and system
	// keys too.
	fresh();
	CHECK(send(lane, 2, absolute(0)) == O::written);
	hid::release_all();
	CHECK(settles(0, "0000000000000000") && settles(1, "0000000000"), written(0) + " | " + written(1));
	CHECK(settles(2, std::string(pointer_up_there) + " " + pointer_up_there + " 020000 0300"), written(2));

	// A report whose operation was cancelled before its turn: refused, nothing written, and the report queued
	// behind it on the same lane is written on its own reservation.
	{
		fresh();
		auto cancelled = std::make_shared<input::control::Cancel>(), valid = std::make_shared<input::control::Cancel>();
		cancelled->cancel("cancelled");
		CHECK(send(lane, 0, {0, 0, 4, 0, 0, 0, 0, 0}, cancelled) == O::refused && send(lane, 2, absolute(1), cancelled) == O::refused);
		CHECK(written(0).empty() && written(2).empty(), written(0) + " | " + written(2));
		auto resume = hid::hold_closed();  // both are queued before the writer takes either
		for (int d = 0; d < 3; d++) fs::resize_file(device(d), 0);
		auto first = queue(lane, 0, {0, 0, 4, 0, 0, 0, 0, 0}, cancelled), second = queue(lane, 0, {0, 0, 5, 0, 0, 0, 0, 0}, valid);
		resume();
		CHECK(first.wait() == O::refused && second.wait() == O::written && written(0) == "0000050000000000", written(0));
	}

	// A report for a function that is off: told apart, nothing written.
	fresh();
	std::ofstream(root + "/flags/usb.disable_absolute");
	hid::open();
	CHECK(send(lane, 2, absolute(1)) == O::off && written(2).empty(), written(2));
	fs::remove(root + "/flags/usb.disable_absolute");

	// A move the device does not take (/dev/full): failed, and the buttons are then released where the pointer was
	// last put by a delivered report, not at the failed report's position.
	fresh();
	CHECK(send(lane, 2, absolute(1)) == O::written);
	fs::remove(device(2));
	fs::create_symlink("/dev/full", device(2));
	hid::open();
	CHECK(send(lane, 2, absolute(1, 0x002c, 0x0037)) == O::failed);
	fresh();
	CHECK(release(false, false, true).empty() && written(2) == pointer_up_there, written(2));

	// A release that cannot be written (no device): the caller is told, and the writer owes it: it is written
	// before that writer's next report.
	fresh();
	CHECK(send(lane, 0, {0, 0, 4, 0, 0, 0, 0, 0}) == O::written);
	fs::remove(device(0));
	hid::open();
	std::string error = release(true, false, false);
	CHECK(error.find("keyboard was not written") != std::string::npos, error);
	std::ofstream(device(0));
	CHECK(send(lane, 0, {0, 0, 5, 0, 0, 0, 0, 0}) == O::written && written(0) == "0000000000000000 0000050000000000", written(0));

	stop = true;
	loop_thread.join();
	int status = finish("hid_writer");
	std::fflush(nullptr);
	::_exit(status);  // the writers' threads are left as they are
}
