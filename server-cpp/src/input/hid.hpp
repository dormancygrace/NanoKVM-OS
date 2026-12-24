#pragma once

// The HID writers, and their default transport, the USB HID gadget (another transport: set_backend, below, and
// input/hid_backend.hpp). The gadget: keyboard /dev/hidg0, relative mouse /dev/hidg1, absolute mouse /dev/hidg2, as the Go server's
// service/hid. In the normal USB profile the absolute mouse function also carries the media keys (Consumer Control)
// and the system keys (Power, Sleep, Wake Up) under report IDs; its pointer reports get their ID here, so producers
// write the same 7 bytes in both profiles.
//
// Reports are written by two threads, one for the keyboard and one for the mice (and media keys), so a host that does
// not take keyboard reports does not hold the mouse up and nothing waits on the event loop. A write retries for
// 50 ms while the host does not accept reports (EAGAIN); a failed one closes the device (reopened by the next
// write), drops the reports queued behind it on that lane and releases what the lane held down.
//
// A lane is one producer's queue (a page's socket): its reports keep their order, and closing it releases what it
// still holds. The keyboard LED state the host sends (num, caps, scroll lock) is read by a thread of its own.

#include "common/time.hpp"
#include "input/control.hpp"
#include "input/hid_backend.hpp"

#include <mutex>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nkos::input::hid {

// Where the HID device files are (the name without its number: keyboard 0, relative mouse 1, absolute mouse 2), the
// USB settings' flags and the gadget's configuration. The tests point them at a directory of their own before
// start().
inline std::string device_prefix = "/dev/hidg", flags_dir = "/etc/nkos/usb", gadget_dir = "/sys/kernel/config/usb_gadget/g0";

// What became of a report, for a writer that must know (Report::outcome): written; failed (a write was tried and
// did not succeed: what the computer got is uncertain); off (its USB function is off: a disabled function takes a
// report and sends nothing); refused (its reservation no longer held when its turn came: nothing was written);
// dropped (it was queued behind a report of its lane whose write failed: nothing was written).
// not_read: the write timed out waiting for the computer to take the report (or the report was dropped behind one
// that did); nothing of it was sent. The same for a transport that is not connected or refused the report: nothing
// of it reached the computer (the failure's text says which).
// unsupported: the transport cannot express the report (a key, a button or a wheel it does not have): nothing was
// sent, and nothing else changed.
// On a transport that acknowledges (an external controller), written means the controller took the report; that
// the computer's operating system acted on it is not known on any transport.
enum class Outcome : int { none, written, failed, off, refused, dropped, not_read, unsupported };

// Why a report was not written, for a writer that reports it without changing how the report is handled (unlike
// Report::outcome). Set on the writer thread before the report completes.
struct Failure {
	bool not_read = false;  // the computer did not take this report, or one it was dropped behind, in time
	std::string what;       // the device and the step, e.g. "release of the relative mouse: /dev/hidg1: ..."
};

struct Report {
	std::vector<std::uint8_t> data;  // keyboard: 8 bytes; relative mouse: 5 (or 4); absolute: 7 (or 6)
	// Asked on the writer thread just before the write; a refused report is not written (complete(false)).
	std::shared_ptr<control::Reservation> reservation;
	// Loop thread, after the write: ok, and which kinds the writer released after a failure.
	std::function<void(bool ok)> complete;
	std::function<void(control::ReportKind)> reset;
	// false: the reservation only gates the write; its owner completes it once (a paste, a key sequence).
	bool complete_reservation = true;
	// For a writer that must know what reached the computer: set to the report's outcome before it completes.
	// With it, a report for a function that is off completes with false (off), without the handling of a failed
	// write; without it such a report completes with true, as the manual input expects.
	std::shared_ptr<std::atomic<Outcome>> outcome;
	std::shared_ptr<Failure> failure;
};

class Lane {
public:
	Lane();
	~Lane();  // closes: releases held keys and buttons through the reservation of the last report
	void keyboard(Report report);
	void mouse(Report report);
	// A media or system key report, with its report ID: {consumer_report_id, usage low, usage high} (usage 0: none
	// held) or {system_report_id, bits}. Fails (complete(false)) where the profile has no media keys.
	void media(Report report);

	struct State;
	std::shared_ptr<State> state_;
};

// Releases every key and button on all three devices and the media and system keys (a control switch), in order
// after the queued reports. The absolute mouse's release keeps the pointer where its last report put it.
void release_all();
// The functions of the USB profile (for the live status): enabled, and whether the port is a gadget at all.
struct Functions {
	bool keyboard = false, relative = false, absolute = false;
};

// Releases the keys and buttons of the named devices, in order after the queued reports, and waits for the
// result: "" when every named device that is on took its release report. Only those devices' own reports: the
// media and system keys are left alone, and the absolute mouse gets no report when its buttons are known to be
// up (its release, when one is needed, keeps the pointer's position). Otherwise what was not confirmed: a
// release that was not written after three attempts, or a writer that did not get to it within timeout (it is
// held by a change of the USB gadget and does it when that is over). A release that was not written stays owed by
// the writer: it is written before the next report of that device, or made needless by that report (a report
// carries the device's whole state), and tried again when the writer has other work. Not from the loop thread or
// a writer.
std::string release_wait(Functions which, std::chrono::milliseconds timeout);

// The global release, waited for: every device and the media and system keys, in order after the queued reports.
// "" when all of it was written, else what was not (as release_wait). Not from the loop thread or a writer.
std::string release_all_wait(std::chrono::milliseconds timeout);

// --- the transport -----------------------------------------------------------------------------------------------

// The transport that carries the reports: nullptr for the USB gadget (the default), else an external controller.
// The change is made between two reports: both writers stop, what is queued is discarded (it was meant for the
// other transport), and they go on with the new one. What is held down on the old transport's computer is the
// caller's to release first (release_all_wait). Nothing falls back to another transport by itself: reports for a
// transport that does not work fail. Blocking: not from the loop thread or a writer.
void set_backend(std::shared_ptr<Backend> backend);
std::shared_ptr<Backend> backend();
// For the external transport: the computer's keyboard LEDs as it reads them (known false: it cannot tell now), and
// that its state or capabilities changed. Any thread.
void backend_leds(bool known, bool num_lock, bool caps_lock, bool scroll_lock);
void backend_changed();

// A barrier in both queues: every report queued before it is discarded when its turn comes (completed with false,
// outcome dropped), whatever its reservation says. For reports that were meant for a state of the computer that is
// gone. Any thread.
void barrier();
// A barrier, and the writers forget what they knew of the computer: what was owed to it, where its pointer was,
// its LEDs. For a computer that was exchanged for another (a KVM switch) or reset. Any thread.
void forget_target();
// While blocked, no report is taken: each completes at once with false (outcome refused). Releases (release_all,
// release_wait) are not reports and go on. For the time the computer is being switched. Any thread.
void block_input(bool blocked);
// A keyboard report of whoever blocked the input and holds transition_mutex(), written past the block and waited for:
// the keys that tell a KVM switch which computer to connect. "" when it was written, else why not; a report that was
// not written within timeout is not written later. Not from the loop thread or a writer.
std::string command_keys(std::vector<std::uint8_t> report, std::chrono::milliseconds timeout);
// Held from before the release to the end of settling by whatever changes where the input goes: a change of the
// transport (input/hid_setup) and a change of the computer behind a KVM switch (kvmswitch). One owner at a time:
// each of them stops the input and gives it back, and two at once would give back what the other still holds.
std::timed_mutex &transition_mutex();
bool input_blocked();

// Rereads the disabled functions (usb.disable_*, disable_hid) and reopens the devices.
void open();

// Restarts the USB PHY (usb-gadget restart_phy) with the devices closed, then reopens them (retrying for 2 s);
// done runs on the loop thread with an error message, empty on success.
void reset_usb_phy(std::function<void(std::string error)> done);

// 4- and 6-byte mouse reports of older pages get the AC pan byte.
std::vector<std::uint8_t> normalize_mouse_report(std::vector<std::uint8_t> report);

Functions input_functions();

// Keyboard LEDs, as the host last set them; known is false until its first output report. Loop thread.
struct LedStatus {
	bool keyboard_enabled = false, num_lock = false, caps_lock = false, scroll_lock = false, known = false;
	std::string updated_at;  // RFC 3339 (Go's zero time until known)
	WallClock::time_point updated{};
};
inline constexpr const char *led_status_event = "hid-led-status";
LedStatus led_status();
std::string led_status_json(const LedStatus &status);
void on_led_status(std::function<void(const LedStatus &)> subscriber);
bool keyboard_usb_enabled();

// Report IDs of the absolute mouse function in the normal profile (kvmapp/system/init.d/usb-gadget).
inline constexpr std::uint8_t pointer_report_id = 1, consumer_report_id = 2, system_report_id = 3;
// System Control bits of the system key report: Power Down, Sleep, Wake Up.
inline constexpr std::uint8_t system_power = 1, system_sleep = 2, system_wake = 4;

// What a HID report descriptor tells: whether it uses report IDs, and the largest usage of a keyboard key array (0:
// none).
struct DescriptorInfo {
	bool report_ids = false;
	int keyboard_max_usage = 0;
};
DescriptorInfo describe_report_descriptor(const std::vector<std::uint8_t> &descriptor);

// What the USB profile lets the server send now, from the gadget's descriptors: the keyboard and the largest key
// usage its array takes (0x65 in the HID-only profile, 0xE7 in the normal one; hosts drop larger codes), and the media
// and system keys (the normal profile with the absolute mouse function).
struct Capabilities {
	// The transport: "gadget", or an external controller's name ("ch9329"). With an external controller everything
	// below is what the controller carries, and nothing of it comes from the gadget's configuration.
	std::string backend = "gadget";
	bool keyboard = false;
	int keyboard_max_usage = 0x65;
	bool media = false;   // the Consumer (media) keys
	bool system = false;  // power, sleep, wake up
	bool relative = false, absolute = false;
	std::uint8_t buttons = 0;         // the mouse buttons a report can carry, as the bits of its first byte
	bool wheel = false, pan = false;  // vertical and horizontal scrolling
	bool leds = false;                // the computer's keyboard LEDs are read back
	// The HID protocol of the boot keyboard: "boot" (the host selected it, as firmware such as a BIOS or UEFI setup
	// usually does), "report" (the default, also before any host selected one; what operating systems usually use),
	// or "" where the kernel cannot tell (GADGET_HID_READ_PROTOCOL, kernel patch 0094) or the keyboard is off. It
	// does not by itself show whether firmware or an operating system runs.
	std::string keyboard_protocol;
};
Capabilities capabilities();
// What every page needs to follow a change of the USB profile (the keyboard's largest usage, the media keys), as
// the event hid-capabilities: {"keyboard","keyboardMaxUsage","mediaKeys","backend","relativeMouse","absoluteMouse",
// "mouseButtons","wheel","horizontalWheel","systemKeys","keyboardLeds"}. The protocol is left out: it changes with
// the host, and GET /api/hid/capabilities reads it.
inline constexpr const char *capabilities_event = "hid-capabilities";
std::string capabilities_json(const Capabilities &c);
// Called on the loop thread when the USB profile's capabilities changed (after a gadget change or a reopen).
void on_capabilities(std::function<void(const Capabilities &)> subscriber);

// Starts the writer threads and the LED reader; stop() ends them.
void start();
void stop();

} // namespace nkos::input::hid
