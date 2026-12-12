#pragma once

// The serial protocol of the WCH CH9329 (UART to USB HID keyboard and mouse), as the "CH9329 chip serial
// communication protocol V1.0" of WCH describes it; nothing here touches a device. docs/CH9329.md lists what of it
// is taken from the document, what from other implementations, and what only hardware can tell.
//
// A frame: 57 AB, address, command, length, data (0 to 64 bytes), sum (of every byte before it, modulo 256). The
// chip answers a command frame with the command code | 0x80 (done; a status byte of 0 for the commands that send
// reports) or | 0xC0 (refused; a status byte says why). A frame to the address 0xFF is not answered at all, so none
// is ever built here.
//
// No allocation: frames are built into and parsed from fixed buffers.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace nkos::input::ch9329 {

inline constexpr std::uint8_t head0 = 0x57, head1 = 0xAB;
inline constexpr std::size_t max_data = 64, overhead = 6, max_frame = max_data + overhead;
inline constexpr std::uint8_t broadcast_address = 0xFF;

enum Command : std::uint8_t {
	get_info = 0x01,          // version, USB state, keyboard LEDs
	send_keyboard = 0x02,     // the 8-byte keyboard report
	send_media = 0x03,        // report ID 1 (ACPI keys, 2 bytes) or 2 (multimedia keys, 4 bytes)
	send_absolute = 0x04,     // 02, buttons, X, Y (0..4095, low byte first), wheel
	send_relative = 0x05,     // 01, buttons, dX, dY, wheel
	send_custom_hid = 0x06,
	get_config = 0x08,        // 50 bytes
	set_config = 0x09,        // changes what the chip keeps: never sent by the HID path
	get_usb_string = 0x0A,
	set_usb_string = 0x0B,    // changes what the chip keeps
	set_default_config = 0x0C,  // changes what the chip keeps
	reset = 0x0F,
	read_custom_hid = 0x87,   // sent by the chip on its own (custom HID data from the computer)
};
inline constexpr std::uint8_t reply_ok = 0x80, reply_error = 0xC0;

// The status byte of an answer.
enum Status : std::uint8_t {
	success = 0x00,
	err_timeout = 0xE1,    // a byte of the frame came too late
	err_head = 0xE2,
	err_command = 0xE3,
	err_sum = 0xE4,
	err_parameter = 0xE5,
	err_operate = 0xE6,    // the frame was good, doing it failed
};
const char *status_text(std::uint8_t status);

// Whether a command changes what the chip keeps across power cycles (or restarts it): such a frame is built only
// by build_persistent().
bool changes_device(std::uint8_t command);

struct Frame {
	std::uint8_t address = 0, command = 0, length = 0;
	std::array<std::uint8_t, max_data> data{};
	std::span<const std::uint8_t> payload() const { return {data.data(), length}; }
};

// A command frame in out; its size, or 0 when it must not be built: more than 64 bytes of data, the broadcast
// address (never answered), or a command that changes the device.
std::size_t build(std::uint8_t address, std::uint8_t command, std::span<const std::uint8_t> data,
                  std::array<std::uint8_t, max_frame> &out);
// The same for the commands build() refuses because they change the device (the configuration tools only).
std::size_t build_persistent(std::uint8_t address, std::uint8_t command, std::span<const std::uint8_t> data,
                             std::array<std::uint8_t, max_frame> &out);
std::uint8_t checksum(std::span<const std::uint8_t> bytes);

// Takes the chip's bytes as they come, in any pieces, and gives the frames in them. Bytes that are not part of a
// good frame are skipped (counted in discarded): after a bad sum, a length over 64 or stray bytes the search for
// the next 57 AB starts again one byte after the header that led nowhere, so a frame that follows garbage, even
// garbage that looks like a header, is found. Holds at most one frame's bytes.
class Parser {
public:
	// Feeds bytes; true when frame was filled, with consumed the number of bytes used up to and including the
	// frame's last (call again with the rest). false: everything was consumed and no frame is complete yet.
	bool feed(std::span<const std::uint8_t> bytes, std::size_t &consumed, Frame &frame);
	void reset()
	{
		size_ = 0;
	}
	// Bytes of an unfinished frame are held (the chip stopped in the middle, or more is to come).
	bool partial() const { return size_ != 0; }
	std::uint64_t discarded = 0, bad_sums = 0;

private:
	bool extract(Frame &frame);
	std::array<std::uint8_t, max_frame> buffer_{};
	std::size_t size_ = 0;
};

// What an answer frame is to the command that was sent.
enum class Match {
	ok,          // command | 0x80 (for a report command: with status 0)
	error,       // command | 0xC0, or command | 0x80 with a status that is not 0: the chip refused it
	other,       // not an answer to this command (another command's answer, the chip's own frames)
};
Match match(const Frame &reply, std::uint8_t command, std::uint8_t &status);
// Whether the answer's address fits a command sent to address (the chip may answer with its own address; a chip at
// address 0 takes every address).
bool address_matches(std::uint8_t sent, std::uint8_t replied);

// --- answers ------------------------------------------------------------------------------------------------------

struct Info {
	std::uint8_t version = 0;      // 0x30: V1.0, 0x31: V1.1, ...
	bool usb_connected = false;    // the computer has enumerated the chip
	bool num_lock = false, caps_lock = false, scroll_lock = false;
};
bool parse_info(const Frame &reply, Info &info);
std::string version_text(std::uint8_t version);  // "V1.1"

struct Config {
	std::uint8_t work_mode = 0;    // 0..3, or 0x80..0x83 when the MODE pins decide
	std::uint8_t serial_mode = 0;  // 0..2, or 0x80..0x82 when the CFG pins decide
	std::uint8_t address = 0;
	std::uint32_t baud = 0;
	std::uint16_t packet_interval_ms = 0;
	std::uint16_t vid = 0, pid = 0;
	// The working mode without the "by pins" bit: 0 keyboard and mouse (and custom HID), 1 keyboard only,
	// 2 keyboard and mouse, 3 custom HID only.
	int mode() const { return work_mode & 0x03; }
	bool keyboard() const { return mode() != 3; }
	bool mouse() const { return mode() == 0 || mode() == 2; }
	bool media() const { return mode() == 0 || mode() == 2; }
	bool protocol_mode() const { return (serial_mode & 0x03) == 0; }
};
bool parse_config(const Frame &reply, Config &config);

// --- reports ------------------------------------------------------------------------------------------------------

// The largest keyboard usage of the chip's documented key table (the Korean keys); the modifiers are bits.
inline constexpr int documented_max_usage = 0x91;
inline constexpr int absolute_max = 4095;   // the chip's absolute pointer is 4096 by 4096
inline constexpr int logical_absolute_max = 32767;  // the server's absolute reports
inline constexpr std::uint8_t button_mask = 0x07;  // left, right, middle: the others are documented as 0

// A coordinate of the server's absolute report (0..32767) on the chip's scale (0..4095): rounded to nearest, so
// both ends map to the ends and the result never decreases as the input grows.
constexpr std::uint16_t scale_absolute(std::uint32_t v)
{
	if (v > logical_absolute_max) v = logical_absolute_max;
	return static_cast<std::uint16_t>((v * absolute_max + logical_absolute_max / 2) / logical_absolute_max);
}

enum class Convert { ok, unsupported, invalid };

struct Payload {
	std::array<std::uint8_t, 8> data{};
	std::uint8_t size = 0;
	std::span<const std::uint8_t> bytes() const { return {data.data(), size}; }
};

// The keyboard report as it is (8 bytes). unsupported: a usage above max_usage (the chip's descriptor decides what
// passes; what is not known to pass is not sent). invalid: not 8 bytes.
Convert keyboard_payload(std::span<const std::uint8_t> report, int max_usage, Payload &out, std::string &why);

// The server's absolute report {buttons, x low, x high, y low, y high, wheel, pan} as the chip's. unsupported: a
// button other than left, right, middle; a pan (the chip has no horizontal wheel); a wheel step of -128.
Convert absolute_payload(std::span<const std::uint8_t> report, Payload &out, std::string &why);

// The server's relative report {buttons, dx, dy, wheel, pan} as one or two of the chip's (count). Two only for a
// delta or wheel step of -128, which the chip's documented range (-127..127) cannot carry in one: the first report
// has -127 and the second -1 of that axis and nothing else, so nothing is moved or scrolled twice.
Convert relative_payloads(std::span<const std::uint8_t> report, std::array<Payload, 2> &out, int &count, std::string &why);

// A Consumer usage (0: none held) as the chip's multimedia report (report ID 2 and three bytes of fixed keys).
// unsupported: a usage that is not one of the chip's 24 keys.
Convert consumer_payload(std::uint16_t usage, Payload &out, std::string &why);
// The System Control bits (power, sleep, wake up) as the chip's ACPI report (report ID 1).
Convert system_payload(std::uint8_t bits, Payload &out, std::string &why);
// Whether the chip has a key for the Consumer usage.
bool consumer_supported(std::uint16_t usage);

// The time a frame of n bytes takes on the wire at baud (8N1: ten bits a byte), rounded up.
constexpr std::uint32_t wire_microseconds(std::size_t n, std::uint32_t baud)
{
	return baud ? static_cast<std::uint32_t>((static_cast<std::uint64_t>(n) * 10 * 1000000 + baud - 1) / baud) : 0;
}

} // namespace nkos::input::ch9329
