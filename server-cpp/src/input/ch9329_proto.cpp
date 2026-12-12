#include "input/ch9329_proto.hpp"

#include <algorithm>
#include <cstring>

namespace nkos::input::ch9329 {

const char *status_text(std::uint8_t status)
{
	switch (status) {
	case success: return "success";
	case err_timeout: return "the chip timed out receiving the frame";
	case err_head: return "the chip saw a bad frame header";
	case err_command: return "the chip does not know the command";
	case err_sum: return "the chip saw a bad checksum";
	case err_parameter: return "the chip refused the parameters";
	case err_operate: return "the chip could not carry out the command";
	default: return "the chip answered with an unknown status";
	}
}

bool changes_device(std::uint8_t command)
{
	return command == set_config || command == set_usb_string || command == set_default_config || command == reset;
}

std::uint8_t checksum(std::span<const std::uint8_t> bytes)
{
	unsigned sum = 0;
	for (auto b : bytes) sum += b;
	return static_cast<std::uint8_t>(sum);
}

namespace {

std::size_t build_any(std::uint8_t address, std::uint8_t command, std::span<const std::uint8_t> data,
                      std::array<std::uint8_t, max_frame> &out)
{
	if (data.size() > max_data || address == broadcast_address) return 0;
	out[0] = head0;
	out[1] = head1;
	out[2] = address;
	out[3] = command;
	out[4] = static_cast<std::uint8_t>(data.size());
	if (!data.empty()) std::memcpy(out.data() + 5, data.data(), data.size());
	std::size_t n = 5 + data.size();
	out[n] = checksum({out.data(), n});
	return n + 1;
}

} // namespace

std::size_t build(std::uint8_t address, std::uint8_t command, std::span<const std::uint8_t> data,
                  std::array<std::uint8_t, max_frame> &out)
{
	if (changes_device(command)) return 0;
	return build_any(address, command, data, out);
}

std::size_t build_persistent(std::uint8_t address, std::uint8_t command, std::span<const std::uint8_t> data,
                             std::array<std::uint8_t, max_frame> &out)
{
	if (!changes_device(command)) return 0;
	return build_any(address, command, data, out);
}

// One frame from the start of the buffer, if a whole good one is there. Otherwise the buffer is advanced past what
// cannot start a frame, and false says more bytes are needed (or nothing is left).
bool Parser::extract(Frame &frame)
{
	for (;;) {
		// To the next possible header.
		std::size_t skip = 0;
		while (skip < size_ && buffer_[skip] != head0) skip++;
		if (skip) {
			discarded += skip;
			std::memmove(buffer_.data(), buffer_.data() + skip, size_ - skip);
			size_ -= skip;
		}
		if (size_ < 2) return false;
		bool bad = buffer_[1] != head1;
		if (!bad && size_ >= 5 && buffer_[4] > max_data) bad = true;
		if (!bad) {
			if (size_ < 5) return false;
			std::size_t total = overhead + buffer_[4];
			if (size_ < total) return false;
			if (checksum({buffer_.data(), total - 1}) == buffer_[total - 1]) {
				frame.address = buffer_[2];
				frame.command = buffer_[3];
				frame.length = buffer_[4];
				std::memcpy(frame.data.data(), buffer_.data() + 5, frame.length);
				std::memmove(buffer_.data(), buffer_.data() + total, size_ - total);
				size_ -= total;
				return true;
			}
			bad_sums++;
		}
		// Not a frame: only its first byte is given up, the rest may hold one.
		discarded++;
		std::memmove(buffer_.data(), buffer_.data() + 1, size_ - 1);
		size_--;
	}
}

bool Parser::feed(std::span<const std::uint8_t> bytes, std::size_t &consumed, Frame &frame)
{
	consumed = 0;
	for (;;) {
		if (extract(frame)) return true;
		if (consumed == bytes.size()) return false;
		// extract() leaves room: a full buffer always yields a frame or gives up a byte.
		std::size_t n = std::min(bytes.size() - consumed, buffer_.size() - size_);
		std::memcpy(buffer_.data() + size_, bytes.data() + consumed, n);
		size_ += n;
		consumed += n;
	}
}

Match match(const Frame &reply, std::uint8_t command, std::uint8_t &status)
{
	status = success;
	if (reply.command == (command | reply_error)) {
		status = reply.length >= 1 ? reply.data[0] : static_cast<std::uint8_t>(err_operate);
		return Match::error;
	}
	if (reply.command != (command | reply_ok)) return Match::other;
	bool report = command == send_keyboard || command == send_media || command == send_absolute ||
	              command == send_relative || command == send_custom_hid;
	if (report) {
		// The answer of a report command is one status byte.
		if (reply.length != 1) return Match::other;
		status = reply.data[0];
		return status == success ? Match::ok : Match::error;
	}
	return Match::ok;
}

bool address_matches(std::uint8_t sent, std::uint8_t replied)
{
	// The document shows 0 in every answer and does not say what a chip with an address of its own puts there:
	// its own address and 0 are both taken, another chip's is not.
	return replied == sent || replied == 0 || sent == 0;
}

bool parse_info(const Frame &reply, Info &info)
{
	if (reply.command != (get_info | reply_ok) || reply.length != 8) return false;
	info.version = reply.data[0];
	info.usb_connected = reply.data[1] == 0x01;
	info.num_lock = reply.data[2] & 0x01;
	info.caps_lock = reply.data[2] & 0x02;
	info.scroll_lock = reply.data[2] & 0x04;
	return true;
}

std::string version_text(std::uint8_t version)
{
	// 0x30 is V1.0, 0x31 V1.1: the tenths count up from 0x30.
	if (version < 0x30) return "V?";
	int tenths = version - 0x30;
	return "V" + std::to_string(1 + tenths / 10) + "." + std::to_string(tenths % 10);
}

bool parse_config(const Frame &reply, Config &config)
{
	if (reply.command != (get_config | reply_ok) || reply.length != 50) return false;
	const auto &d = reply.data;
	config.work_mode = d[0];
	config.serial_mode = d[1];
	config.address = d[2];
	config.baud = static_cast<std::uint32_t>(d[3]) << 24 | static_cast<std::uint32_t>(d[4]) << 16 |
	              static_cast<std::uint32_t>(d[5]) << 8 | d[6];
	config.packet_interval_ms = static_cast<std::uint16_t>(d[9] << 8 | d[10]);
	// The document gives no byte order for these two; a factory chip reads 86 1A 29 E1 (1A86:E129).
	config.vid = static_cast<std::uint16_t>(d[12] << 8 | d[11]);
	config.pid = static_cast<std::uint16_t>(d[14] << 8 | d[13]);
	return true;
}

Convert keyboard_payload(std::span<const std::uint8_t> report, int max_usage, Payload &out, std::string &why)
{
	if (report.size() != 8) {
		why = "a keyboard report is 8 bytes";
		return Convert::invalid;
	}
	for (std::size_t i = 2; i < 8; i++) {
		if (report[i] > max_usage) {
			why = "the CH9329 keyboard is not known to take the key usage 0x" +
			      std::string(1, "0123456789abcdef"[report[i] >> 4]) + std::string(1, "0123456789abcdef"[report[i] & 15]);
			return Convert::unsupported;
		}
	}
	std::copy(report.begin(), report.end(), out.data.begin());
	out.data[1] = 0;  // "must be 0x00"
	out.size = 8;
	return Convert::ok;
}

namespace {

bool buttons_ok(std::uint8_t buttons, std::string &why)
{
	if (buttons & ~button_mask) {
		why = "the CH9329 mouse has the left, right and middle buttons only";
		return false;
	}
	return true;
}

} // namespace

Convert absolute_payload(std::span<const std::uint8_t> report, Payload &out, std::string &why)
{
	if (report.size() != 7) {
		why = "an absolute pointer report is 7 bytes";
		return Convert::invalid;
	}
	if (!buttons_ok(report[0], why)) return Convert::unsupported;
	if (report[6]) {
		why = "the CH9329 mouse has no horizontal wheel";
		return Convert::unsupported;
	}
	if (report[5] == 0x80) {
		why = "the CH9329 absolute pointer takes wheel steps of -127 to 127";
		return Convert::unsupported;
	}
	std::uint16_t x = scale_absolute(static_cast<std::uint32_t>(report[1] | report[2] << 8));
	std::uint16_t y = scale_absolute(static_cast<std::uint32_t>(report[3] | report[4] << 8));
	out.data = {0x02, report[0], static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(x >> 8),
	            static_cast<std::uint8_t>(y), static_cast<std::uint8_t>(y >> 8), report[5], 0};
	out.size = 7;
	return Convert::ok;
}

Convert relative_payloads(std::span<const std::uint8_t> report, std::array<Payload, 2> &out, int &count, std::string &why)
{
	count = 0;
	if (report.size() != 5) {
		why = "a relative mouse report is 5 bytes";
		return Convert::invalid;
	}
	if (!buttons_ok(report[0], why)) return Convert::unsupported;
	if (report[4]) {
		why = "the CH9329 mouse has no horizontal wheel";
		return Convert::unsupported;
	}
	std::uint8_t first[3], second[3];
	bool split = false;
	for (int i = 0; i < 3; i++) {
		first[i] = report[1 + i];
		second[i] = 0;
		if (first[i] == 0x80) {  // -128: -127 now, -1 after
			first[i] = 0x81;
			second[i] = 0xFF;
			split = true;
		}
	}
	out[0].data = {0x01, report[0], first[0], first[1], first[2], 0, 0, 0};
	out[0].size = 5;
	count = 1;
	if (split) {
		out[1].data = {0x01, report[0], second[0], second[1], second[2], 0, 0, 0};
		out[1].size = 5;
		count = 2;
	}
	return Convert::ok;
}

namespace {

// The chip's multimedia keys: byte (1..3 of the report after its ID) and bit. The table of the protocol document's
// appendix; of these only Mute is also shown in a worked example there.
struct MediaKey {
	std::uint16_t usage;
	std::uint8_t byte, bit;
};
constexpr MediaKey media_keys[] = {
	{0xE9, 1, 0},   // Volume Increment
	{0xEA, 1, 1},   // Volume Decrement
	{0xE2, 1, 2},   // Mute
	{0xCD, 1, 3},   // Play/Pause
	{0xB5, 1, 4},   // Scan Next Track
	{0xB6, 1, 5},   // Scan Previous Track
	{0xB7, 1, 6},   // Stop ("CD Stop")
	{0xB8, 1, 7},   // Eject
	{0x18A, 2, 0},  // AL Email Reader
	{0x221, 2, 1},  // AC Search
	{0x22A, 2, 2},  // AC Bookmarks ("WWW Favorites")
	{0x223, 2, 3},  // AC Home
	{0x224, 2, 4},  // AC Back
	{0x225, 2, 5},  // AC Forward
	{0x226, 2, 6},  // AC Stop
	{0x227, 2, 7},  // AC Refresh
	{0x183, 3, 0},  // AL Consumer Control Configuration ("Media")
	{0x192, 3, 2},  // AL Calculator
	{0x194, 3, 4},  // AL Local Machine Browser ("My Computer")
	{0xB2, 3, 6},   // Record
	{0xB4, 3, 7},   // Rewind
};

} // namespace

bool consumer_supported(std::uint16_t usage)
{
	for (const auto &k : media_keys)
		if (k.usage == usage) return true;
	return false;
}

Convert consumer_payload(std::uint16_t usage, Payload &out, std::string &why)
{
	out.data = {0x02, 0, 0, 0, 0, 0, 0, 0};
	out.size = 4;
	if (!usage) return Convert::ok;
	for (const auto &k : media_keys) {
		if (k.usage != usage) continue;
		out.data[k.byte] = static_cast<std::uint8_t>(1u << k.bit);
		return Convert::ok;
	}
	why = "the CH9329 has no such media key";
	return Convert::unsupported;
}

Convert system_payload(std::uint8_t bits, Payload &out, std::string &why)
{
	if (bits & ~0x07) {
		why = "the CH9329 has the power, sleep and wake-up keys only";
		return Convert::unsupported;
	}
	out.data = {0x01, bits, 0, 0, 0, 0, 0, 0};
	out.size = 2;
	return Convert::ok;
}

} // namespace nkos::input::ch9329
