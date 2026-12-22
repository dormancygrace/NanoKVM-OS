// The CH9329's protocol (input/ch9329_proto.cpp) against the frames of WCH's protocol document, and the link
// (input/ch9329.cpp) against an emulated chip on a pseudo-terminal (ch9329_emulator.hpp): what is sent for each
// report, what each kind of answer (or none) makes of a report, and that a late answer never confirms a later
// command. Everything here is checked against the document and the emulator, not against a chip.
#include "ch9329_emulator.hpp"
#include "check.hpp"
#include "input/ch9329.hpp"

#include <filesystem>
#include <future>

using namespace nkos;
using namespace nkos::input;
using namespace std::chrono_literals;
namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;
using hid::Delivery;
using hid::Stream;

namespace {

std::string hex(std::span<const std::uint8_t> bytes)
{
	std::string out;
	char h[4];
	for (auto b : bytes) {
		std::snprintf(h, sizeof h, "%02X", b);
		out += (out.empty() ? "" : " ") + std::string(h);
	}
	return out;
}

std::string built(std::uint8_t command, const Bytes &data, std::uint8_t address = 0)
{
	std::array<std::uint8_t, ch9329::max_frame> f;
	std::size_t n = ch9329::build(address, command, data, f);
	return hex({f.data(), n});
}

Bytes unhex(const std::string &text)
{
	Bytes out;
	for (std::size_t i = 0; i + 1 < text.size(); i += 3) out.push_back(static_cast<std::uint8_t>(std::stoi(text.substr(i, 2), nullptr, 16)));
	return out;
}

// Every frame the parser finds in the pieces, as hex of command and data.
std::vector<std::string> parse(ch9329::Parser &parser, const std::vector<Bytes> &pieces)
{
	std::vector<std::string> frames;
	for (const auto &piece : pieces) {
		std::span<const std::uint8_t> rest(piece);
		ch9329::Frame f;
		std::size_t used = 0;
		while (parser.feed(rest, used, f)) {
			Bytes b = {f.command};
			b.insert(b.end(), f.data.begin(), f.data.begin() + f.length);
			frames.push_back(hex(b));
			rest = rest.subspan(used);
		}
	}
	return frames;
}

void protocol()
{
	using namespace ch9329;
	// The command frames of the document's examples.
	CHECK(built(get_info, {}) == "57 AB 00 01 00 03");
	CHECK(built(send_keyboard, {0, 0, 4, 0, 0, 0, 0, 0}) == "57 AB 00 02 08 00 00 04 00 00 00 00 00 10");
	CHECK(built(send_keyboard, {0, 0, 0, 0, 0, 0, 0, 0}) == "57 AB 00 02 08 00 00 00 00 00 00 00 00 0C");
	CHECK(built(send_keyboard, {2, 0, 4, 0, 0, 0, 0, 0}) == "57 AB 00 02 08 02 00 04 00 00 00 00 00 12");
	CHECK(built(send_media, {2, 4, 0, 0}) == "57 AB 00 03 04 02 04 00 00 0F");
	CHECK(built(send_media, {2, 0, 0, 0}) == "57 AB 00 03 04 02 00 00 00 0B");
	CHECK(built(send_absolute, {2, 1, 0, 0, 0, 0, 0}) == "57 AB 00 04 07 02 01 00 00 00 00 00 10");
	CHECK(built(send_absolute, {2, 0, 0x40, 0x01, 0x15, 0x02, 0}) == "57 AB 00 04 07 02 00 40 01 15 02 00 67");
	CHECK(built(send_absolute, {2, 0, 0x19, 0x0C, 0x6B, 0x0A, 0}) == "57 AB 00 04 07 02 00 19 0C 6B 0A 00 A9");
	CHECK(built(send_relative, {1, 1, 0, 0, 0}) == "57 AB 00 05 05 01 01 00 00 00 0E");
	CHECK(built(send_relative, {1, 0, 0xFD, 0, 0}) == "57 AB 00 05 05 01 00 FD 00 00 0A");
	CHECK(built(send_relative, {1, 0, 0, 5, 0}) == "57 AB 00 05 05 01 00 00 05 00 12");
	CHECK(built(get_config, {}) == "57 AB 00 08 00 0A");
	// The sum wraps at 256; the longest frame; one byte too many.
	CHECK(built(send_custom_hid, Bytes(64, 0xFF)).ends_with("08") && built(send_custom_hid, Bytes(64, 0xFF)).size() == 70 * 3 - 1);
	CHECK(built(send_custom_hid, Bytes(65, 0)).empty());
	CHECK(checksum(Bytes{0x57, 0xAB, 0xFF, 0xFF}) == 0x00);
	// Never the broadcast address (no answer comes), never a command that changes the chip.
	CHECK(built(get_info, {}, 0xFF).empty());
	for (std::uint8_t c : {set_config, set_usb_string, set_default_config, reset}) CHECK(built(c, {}).empty() && changes_device(c));
	std::array<std::uint8_t, max_frame> f;
	CHECK(build_persistent(0, reset, {}, f) == 6 && hex({f.data(), 6}) == "57 AB 00 0F 00 11");
	CHECK(build_persistent(0, send_keyboard, {}, f) == 0);
	CHECK(built(get_info, {}, 0x05) == "57 AB 05 01 00 08");

	// The parser: whole, in pieces of one byte, two in one read.
	Parser p;
	Bytes ack = unhex("57 AB 00 82 01 00 85"), info = unhex("57 AB 00 81 08 30 01 03 00 00 00 00 00 BF");
	CHECK(parse(p, {ack}) == std::vector<std::string>{"82 00"});
	std::vector<Bytes> single;
	for (auto b : info) single.push_back({b});
	CHECK(parse(p, single) == std::vector<std::string>{"81 30 01 03 00 00 00 00 00"} && !p.partial());
	Bytes two = ack;
	two.insert(two.end(), info.begin(), info.end());
	CHECK(parse(p, {two}).size() == 2);
	// Garbage, a header that leads nowhere, a bad sum, a length over 64: the frame behind them is found.
	CHECK(parse(p, {unhex("00 FF 57 13 57 AB 00 82 7F 57"), ack}) == std::vector<std::string>{"82 00"});
	CHECK(p.discarded > 0);
	Bytes bad = ack;
	bad.back() ^= 1;
	auto before = p.bad_sums;
	CHECK(parse(p, {bad, ack}) == std::vector<std::string>{"82 00"} && p.bad_sums == before + 1);
	// A frame cut short, then a whole one: the cut one's bytes do not swallow it for good.
	Bytes cut(info.begin(), info.begin() + 9);
	CHECK(parse(p, {cut}).empty() && p.partial());
	CHECK(parse(p, {ack, ack, ack}).size() >= 2);
	p.reset();
	// A header inside a frame's data does not split it.
	Bytes tricky = unhex("57 AB 00 86 03 57 AB 00");
	tricky.push_back(checksum(tricky));
	CHECK(parse(p, {tricky}) == std::vector<std::string>{"86 57 AB 00"});
	// Never more than a frame is held, whatever comes.
	Bytes noise(5000, 0x57);
	CHECK(parse(p, {noise}).empty());
	CHECK(parse(p, {Bytes(3, 0x00), ack}) == std::vector<std::string>{"82 00"});
	// The longest answer.
	Bytes longest = unhex("57 AB 00 86 40");
	longest.insert(longest.end(), 64, 0xEE);
	longest.push_back(checksum(longest));
	CHECK(parse(p, {longest}).size() == 1);

	// What an answer is to a command.
	auto answer = [](const std::string &text) {
		Parser q;
		Frame fr;
		std::size_t used;
		Bytes b = unhex(text);
		CHECK(q.feed(b, used, fr));
		return fr;
	};
	std::uint8_t status = 0;
	CHECK(match(answer("57 AB 00 82 01 00 85"), send_keyboard, status) == Match::ok);
	CHECK(match(answer("57 AB 00 82 01 00 85"), send_relative, status) == Match::other);
	CHECK(match(answer("57 AB 00 C2 01 E4 A9"), send_keyboard, status) == Match::error && status == err_sum);
	CHECK(match(answer("57 AB 00 82 01 E6 6B"), send_keyboard, status) == Match::error && status == err_operate);
	CHECK(match(answer("57 AB 00 87 02 DE AD 16"), send_keyboard, status) == Match::other);
	CHECK(address_matches(0, 0) && address_matches(5, 5) && address_matches(5, 0) && !address_matches(5, 6));
	Info i;
	CHECK(parse_info(answer("57 AB 00 81 08 30 01 03 00 00 00 00 00 BF"), i) && i.usb_connected && i.num_lock && i.caps_lock && !i.scroll_lock);
	CHECK(version_text(0x30) == "V1.0" && version_text(0x31) == "V1.1");
	CHECK(!parse_info(answer("57 AB 00 82 01 00 85"), i));
	// The configuration a factory chip was read to hold (the capture of pych9329's tests).
	Config c;
	CHECK(parse_config(answer("57 AB 00 88 32 80 80 00 00 00 25 80 08 00 00 03 86 1A 29 E1 00 00 00 01 00 0D 00 00 00 00 00 00 00 00 00 00 "
	                          "00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 24"), c));
	CHECK(c.baud == 9600 && c.vid == 0x1A86 && c.pid == 0xE129 && c.mode() == 0 && c.mouse() && c.keyboard() && c.protocol_mode() && c.packet_interval_ms == 3);

	// The absolute scale: the ends, the middle, never backwards, never above 4095.
	CHECK(scale_absolute(0) == 0 && scale_absolute(32767) == 4095 && scale_absolute(65535) == 4095);
	CHECK(scale_absolute(16384) == 2048 && scale_absolute(4) == 0 && scale_absolute(5) == 1);
	int previous = 0;
	bool monotonic = true, every = true;
	std::vector<bool> hit(4096, false);
	for (int v = 0; v <= 32767; v++) {
		int s = scale_absolute(v);
		monotonic = monotonic && s >= previous && s - previous <= 1;
		previous = s;
		hit[s] = true;
	}
	for (bool h : hit) every = every && h;
	CHECK(monotonic && every);

	// The reports.
	Payload out;
	std::string why;
	CHECK(keyboard_payload(Bytes{2, 0x55, 4, 0, 0, 0, 0, 0}, 0x91, out, why) == Convert::ok && hex(out.bytes()) == "02 00 04 00 00 00 00 00");
	CHECK(keyboard_payload(Bytes{0, 0, 0x91, 0, 0, 0, 0, 0}, 0x91, out, why) == Convert::ok);
	CHECK(keyboard_payload(Bytes{0, 0, 4, 0x92, 0, 0, 0, 0}, 0x91, out, why) == Convert::unsupported && why.find("0x92") != std::string::npos);
	CHECK(keyboard_payload(Bytes{0, 0, 4}, 0x91, out, why) == Convert::invalid);
	CHECK(absolute_payload(Bytes{1, 0xFF, 0x7F, 0, 0, 0xFF, 0}, out, why) == Convert::ok && hex(out.bytes()) == "02 01 FF 0F 00 00 FF");
	CHECK(absolute_payload(Bytes{0x08, 0, 0, 0, 0, 0, 0}, out, why) == Convert::unsupported);  // the back button
	CHECK(absolute_payload(Bytes{0, 0, 0, 0, 0, 0, 1}, out, why) == Convert::unsupported);     // a pan
	CHECK(absolute_payload(Bytes{0, 0, 0, 0, 0, 0x80, 0}, out, why) == Convert::unsupported);
	std::array<Payload, 2> rel;
	int count = 0;
	CHECK(relative_payloads(Bytes{1, 0xFD, 5, 0xFF, 0}, rel, count, why) == Convert::ok && count == 1 && hex(rel[0].bytes()) == "01 01 FD 05 FF");
	CHECK(relative_payloads(Bytes{4, 0x80, 0x7F, 0x80, 0}, rel, count, why) == Convert::ok && count == 2);
	CHECK(hex(rel[0].bytes()) == "01 04 81 7F 81" && hex(rel[1].bytes()) == "01 04 FF 00 FF");
	CHECK(relative_payloads(Bytes{0x10, 0, 0, 0, 0}, rel, count, why) == Convert::unsupported);
	CHECK(relative_payloads(Bytes{0, 0, 0, 0, 0xFF}, rel, count, why) == Convert::unsupported && count == 0);
	CHECK(consumer_payload(0xE2, out, why) == Convert::ok && hex(out.bytes()) == "02 04 00 00");  // Mute, as the document's example
	CHECK(consumer_payload(0, out, why) == Convert::ok && hex(out.bytes()) == "02 00 00 00");
	CHECK(consumer_payload(0x6F, out, why) == Convert::unsupported && !consumer_supported(0x6F) && consumer_supported(0xE9));
	CHECK(system_payload(1, out, why) == Convert::ok && hex(out.bytes()) == "01 01");
	CHECK(system_payload(8, out, why) == Convert::unsupported);
	CHECK(wire_microseconds(14, 9600) == 14584 && wire_microseconds(7, 115200) == 608);
}

struct Rig {
	std::string path;
	Ch9329Emulator chip;
	std::atomic<int> resets{0}, led_known{-1}, led_bits{0};
	std::unique_ptr<ch9329::Link> link;
	explicit Rig(const std::string &root, ch9329::Settings settings = {}) : path(root + "/ttyCH"), chip(path)
	{
		settings.device = path;
		if (settings.response_timeout_ms == 500) settings.response_timeout_ms = 120;  // the checks need not wait the document's 500 ms
		ch9329::Events events;
		events.reset = [this] { resets++; };
		events.leds = [this](bool known, const ch9329::Info &info) {
			led_known = known;
			led_bits = info.num_lock | info.caps_lock << 1 | info.scroll_lock << 2;
		};
		link = std::make_unique<ch9329::Link>(settings, events);
	}
	Delivery send(Stream stream, const Bytes &report, bool keyboard_writer = false, std::string *error = nullptr)
	{
		std::string e;
		link->lock(keyboard_writer);
		Delivery d = link->write(stream, report, e);
		link->unlock();
		if (error) *error = e;
		return d;
	}
	bool state_is(ch9329::State s, std::chrono::milliseconds timeout = 3000ms)
	{
		auto deadline = std::chrono::steady_clock::now() + timeout;
		while (link->status().state != s) {
			if (std::chrono::steady_clock::now() >= deadline) return false;
			std::this_thread::sleep_for(2ms);
		}
		return true;
	}
};

void link(const std::string &root)
{
	// The start: the port leased, the chip asked, everything brought up, then ready.
	{
		Rig r(root);
		// A chip that was left with keys down by whoever used it before.
		r.chip.with([&] { r.chip.keyboard[2] = 4, r.chip.absolute_buttons = 1, r.chip.media[0] = 4; });
		CHECK(r.link->start().empty());
		CHECK(system::serial_ports::owner(r.path) == "CH9329 HID backend");
		CHECK(r.link->wait_ready(3s));
		CHECK(r.chip.all_up());
		CHECK(r.resets == 1 && r.led_known == 1);
		auto s = r.link->status();
		CHECK(s.info_known && s.info.version == 0x31 && s.info.usb_connected && s.config_known && s.config.vid == 0x1A86);
		auto caps = r.link->capabilities();
		CHECK(caps.keyboard && caps.relative && caps.absolute && caps.buttons == 7 && caps.wheel && !caps.pan && caps.consumer && caps.system && caps.leds);
		CHECK(caps.keyboard_max_usage == 0x91);
		// A second link on the same port is refused, by name.
		ch9329::Settings same;
		same.device = r.path;
		ch9329::Link second(same, {});
		CHECK(second.start() == r.path + " is reserved by CH9329 HID backend");

		// Each stream, as the chip gets it.
		r.chip.with([&] { r.chip.history.clear(); });
		CHECK(r.send(Stream::keyboard, {2, 0, 4, 5, 0, 0, 0, 0}, true) == Delivery::acknowledged);
		CHECK(r.send(Stream::relative, {1, 0xFD, 5, 1, 0}) == Delivery::acknowledged);
		CHECK(r.send(Stream::absolute, {2, 0xFF, 0x3F, 0xFF, 0x7F, 0xFE, 0}) == Delivery::acknowledged);
		CHECK(r.send(Stream::consumer, {0xE9, 0x00}) == Delivery::acknowledged);
		CHECK(r.send(Stream::system, {0x02}) == Delivery::acknowledged);
		r.chip.with([&] {
			CHECK(r.chip.history.size() == 5);
			CHECK(hex(r.chip.history[0]) == "02 02 00 04 05 00 00 00 00");
			CHECK(hex(r.chip.history[1]) == "05 01 01 FD 05 01");
			CHECK(hex(r.chip.history[2]) == "04 02 02 FF 07 FF 0F FE");
			CHECK(hex(r.chip.history[3]) == "03 02 01 00 00");
			CHECK(hex(r.chip.history[4]) == "03 01 02");
			CHECK(r.chip.relative_dx == -3 && r.chip.relative_dy == 5 && r.chip.wheel == -1 && r.chip.absolute_x == 2047 && r.chip.absolute_y == 4095);
		});
		// -128 is two reports, moved and scrolled once.
		r.chip.with([&] { r.chip.relative_dx = r.chip.relative_dy = r.chip.wheel = 0, r.chip.relative_reports = 0; });
		CHECK(r.send(Stream::relative, {0, 0x80, 0, 0x80, 0}) == Delivery::acknowledged);
		r.chip.with([&] { CHECK(r.chip.relative_dx == -128 && r.chip.wheel == -128 && r.chip.relative_reports == 2); });
		// What the chip cannot say is not sent and not called sent.
		std::string error;
		int before = r.chip.with([&] { return r.chip.commands; });
		CHECK(r.send(Stream::relative, {0x08, 0, 0, 0, 0}, false, &error) == Delivery::unsupported && !error.empty());
		CHECK(r.send(Stream::relative, {0, 0, 0, 0, 1}, false, &error) == Delivery::unsupported);
		CHECK(r.send(Stream::keyboard, {0, 0, 0xA0, 0, 0, 0, 0, 0}, true, &error) == Delivery::unsupported);
		CHECK(r.send(Stream::consumer, {0x6F, 0x00}, false, &error) == Delivery::unsupported);
		CHECK(r.chip.with([&] { return r.chip.commands; }) == before);
		// A report outside a turn is a bug of the caller, not a write.
		CHECK(r.link->write(Stream::keyboard, Bytes(8, 0), error) == Delivery::not_sent);

		// Answers that come oddly are still this command's answers.
		r.chip.with([&] { r.chip.split_answers = 1; });
		CHECK(r.send(Stream::keyboard, {0, 0, 6, 0, 0, 0, 0, 0}, true) == Delivery::acknowledged);
		r.chip.with([&] { r.chip.garbage_before = 1; });
		CHECK(r.send(Stream::keyboard, {0, 0, 7, 0, 0, 0, 0, 0}, true) == Delivery::acknowledged);
		r.chip.with([&] { r.chip.extra_frame_after = 1; });
		CHECK(r.send(Stream::keyboard, {0, 0, 8, 0, 0, 0, 0, 0}, true) == Delivery::acknowledged);
		// (the chip's own frame behind that answer is thrown away before the next command)
		CHECK(r.send(Stream::keyboard, {0, 0, 9, 0, 0, 0, 0, 0}, true) == Delivery::acknowledged);
		CHECK(r.link->status().state == ch9329::State::ready);

		// The chip refuses: nothing was done, and the link is as it was.
		r.chip.with([&] { r.chip.refuse = 1, r.chip.refuse_status = 0xE6; });
		CHECK(r.send(Stream::keyboard, {0, 0, 10, 0, 0, 0, 0, 0}, true, &error) == Delivery::rejected);
		CHECK(error.find("could not carry out") != std::string::npos, error);
		CHECK(r.chip.with([&] { return r.chip.keyboard[2]; }) == 9 && r.link->status().state == ch9329::State::ready);

		// The answer is lost: the key did go down. The report is uncertain, nothing is sent again by the link, and
		// reports are refused until the line is known clean.
		r.chip.with([&] { r.chip.lose_answers = 1, r.chip.keyboard_reports = 0; });
		CHECK(r.send(Stream::keyboard, {0, 0, 11, 0, 0, 0, 0, 0}, true, &error) == Delivery::uncertain);
		CHECK(r.link->status().state == ch9329::State::recovering && r.led_known == 0);
		CHECK(r.send(Stream::keyboard, Bytes(8, 0), true, &error) == Delivery::not_sent && error.find("recovering") != std::string::npos, error);
		CHECK(r.state_is(ch9329::State::ready));
		CHECK(r.chip.with([&] { return r.chip.keyboard_reports; }) == 1 && r.chip.with([&] { return r.chip.keyboard[2]; }) == 11);
		CHECK(r.send(Stream::keyboard, Bytes(8, 0), true) == Delivery::acknowledged && r.chip.keys_up());

		// A late answer. The command is uncertain when its time is over; its answer then arrives while the next
		// command would be waiting. It must confirm nothing: the next command, lost on its way to the chip, is not
		// acknowledged by it.
		r.chip.with([&] { r.chip.delay_answer_ms = 200; });
		CHECK(r.send(Stream::relative, {0, 1, 0, 0, 0}, false) == Delivery::uncertain);
		r.chip.with([&] { r.chip.ignore_commands = 50; });  // whatever is sent now never reaches the chip
		auto until = std::chrono::steady_clock::now() + 400ms;
		bool acknowledged = false;
		while (std::chrono::steady_clock::now() < until) {
			if (r.send(Stream::relative, {0, 1, 0, 0, 0}, false) == Delivery::acknowledged) acknowledged = true;
			std::this_thread::sleep_for(5ms);
		}
		CHECK(!acknowledged);
		CHECK(r.chip.with([&] { return r.chip.relative_dx; }) == -128 + 1);  // moved once, by the first
		r.chip.with([&] { r.chip.ignore_commands = 0; });
		CHECK(r.state_is(ch9329::State::ready, 8s));
		CHECK(r.send(Stream::relative, {0, 1, 0, 0, 0}, false) == Delivery::acknowledged);

		// An answer with a bad sum, another command's code: neither is this command's. (Another chip's address:
		// below, with a link that has an address to compare with.)
		for (int kind = 0; kind < 2; kind++) {
			r.chip.with([&] { (kind == 0 ? r.chip.corrupt_answers : r.chip.wrong_command) = 1; });
			Delivery d = r.send(Stream::relative, {0, 0, 1, 0, 0}, false);
			CHECK(d == Delivery::uncertain, "kind " + std::to_string(kind) + " delivery " + std::to_string(static_cast<int>(d)));
			CHECK(r.state_is(ch9329::State::ready));
		}

		// The LEDs and the computer's connection, read while the wire is idle.
		r.chip.with([&] { r.chip.leds = 0x03; });
		r.link->poll_now();
		for (int i = 0; i < 300 && r.led_bits != 3; i++) std::this_thread::sleep_for(10ms);
		CHECK(r.led_bits == 3 && r.led_known == 1);
		int resets = r.resets;
		r.chip.with([&] { r.chip.usb_connected = false; });
		r.link->poll_now();
		for (int i = 0; i < 300 && r.led_known != 0; i++) std::this_thread::sleep_for(10ms);
		CHECK(r.led_known == 0 && r.resets == resets + 1 && !r.link->status().info.usb_connected);
		// The computer is back: all up again before anything else, and the writers are told.
		r.chip.with([&] { r.chip.usb_connected = true, r.chip.keyboard[3] = 9; });
		r.link->poll_now();
		for (int i = 0; i < 300 && r.resets != resets + 2; i++) std::this_thread::sleep_for(10ms);
		CHECK(r.resets == resets + 2 && r.chip.keys_up());

		// The cable is pulled: offline, reports are not sent; plugged again: all up, ready, the writers told.
		resets = r.resets;
		r.chip.disconnect();
		CHECK(r.send(Stream::keyboard, {0, 0, 4, 0, 0, 0, 0, 0}, true, &error) != Delivery::acknowledged);
		CHECK(r.state_is(ch9329::State::offline));
		CHECK(r.send(Stream::keyboard, {0, 0, 4, 0, 0, 0, 0, 0}, true, &error) == Delivery::not_sent && error.find("not connected") != std::string::npos, error);
		CHECK(r.led_known == 0 && !r.link->status().last_error.empty());
		r.chip.reconnect();
		r.chip.with([&] { r.chip.keyboard[2] = 4; });
		CHECK(r.state_is(ch9329::State::ready, 8s));
		CHECK(r.chip.all_up() && r.resets == resets + 1);
		CHECK(r.send(Stream::keyboard, {0, 0, 4, 0, 0, 0, 0, 0}, true) == Delivery::acknowledged);

		// The chip dies with the cable in place: a report is uncertain, the link goes back to the start and comes
		// up by itself when the chip answers again.
		r.chip.with([&] { r.chip.dead = true; });
		CHECK(r.send(Stream::keyboard, Bytes(8, 0), true) == Delivery::uncertain);
		CHECK(r.state_is(ch9329::State::offline, 8s));
		r.chip.with([&] { r.chip.dead = false, r.chip.keyboard[2] = 5; });
		r.chip.reset_chip();
		CHECK(r.state_is(ch9329::State::ready, 10s));
		CHECK(r.chip.all_up());
		r.link->stop();
		CHECK(system::serial_ports::owner(r.path).empty());
		CHECK(r.send(Stream::keyboard, Bytes(8, 0), true) == Delivery::not_sent);
	}

	// A chip in its keyboard-only mode, whose configuration answer is the odd long one: what it refuses at the
	// start it does not have.
	{
		Rig r(root);
		r.chip.with([&] { r.chip.work_mode = 0x81, r.chip.config_extra_bytes = true; });
		CHECK(r.link->start().empty() && r.link->wait_ready(8s));
		auto caps = r.link->capabilities();
		CHECK(caps.keyboard && !caps.relative && !caps.absolute && !caps.consumer && caps.buttons == 0);
		std::string error;
		CHECK(r.send(Stream::relative, {0, 1, 1, 0, 0}, false, &error) == Delivery::unsupported && error.find("without a mouse") != std::string::npos);
		CHECK(r.send(Stream::keyboard, {0, 0, 4, 0, 0, 0, 0, 0}, true) == Delivery::acknowledged);
	}
	// A chip with an address: commands carry it, a chip at another address never answers.
	{
		ch9329::Settings s;
		s.address = 0x21;
		Rig r(root, s);
		r.chip.with([&] { r.chip.address = 0x21; });
		CHECK(r.link->start().empty() && r.link->wait_ready(3s));
		CHECK(r.send(Stream::keyboard, {0, 0, 4, 0, 0, 0, 0, 0}, true) == Delivery::acknowledged);
		r.chip.with([&] { r.chip.foreign_address = 1; });
		CHECK(r.send(Stream::keyboard, Bytes(8, 0), true) == Delivery::uncertain);
		CHECK(r.state_is(ch9329::State::ready));
		r.chip.with([&] { r.chip.address = 0x22; });
		CHECK(r.send(Stream::keyboard, Bytes(8, 0), true) == Delivery::uncertain);
	}
	// No chip at the start: offline with the reason, a pause that grows, and the port stays this owner's; the lease
	// ends with the link.
	{
		Rig r(root);
		r.chip.with([&] { r.chip.dead = true; });
		CHECK(r.link->start().empty());
		CHECK(!r.link->wait_ready(600ms));
		CHECK(r.state_is(ch9329::State::offline));
		CHECK(!r.link->status().last_error.empty() && system::serial_ports::owner(r.path) == "CH9329 HID backend");
		// Stopping does not wait for the chip.
		auto t0 = std::chrono::steady_clock::now();
		r.link.reset();
		CHECK(std::chrono::steady_clock::now() - t0 < 1s);
		CHECK(system::serial_ports::owner(r.path).empty());
	}
	// Settings that cannot be used start nothing and lease nothing.
	{
		ch9329::Settings s;
		s.device = root + "/none";
		s.baud = 12345;
		CHECK(!ch9329::validate(s).empty());
		ch9329::Link l(s, {});
		CHECK(!l.start().empty() && system::serial_ports::owner(s.device).empty());
		s.baud = 9600, s.address = 0xFF;
		CHECK(ch9329::validate(s).find("broadcast") != std::string::npos);
		// The port is the terminal's: the link says so and does not start.
		s.address = 0;
		std::string e;
		auto terminal = system::serial_ports::acquire(s.device, "the serial terminal", system::serial_ports::Hold::session, e);
		ch9329::Link l2(s, {});
		CHECK(l2.start() == s.device + " is in use by the serial terminal");
	}
	// The stop comes while a command waits for its answer: the writer gets its report back at once, uncertain.
	{
		ch9329::Settings s;
		s.response_timeout_ms = 2000;
		Rig r(root, s);
		CHECK(r.link->start().empty() && r.link->wait_ready(3s));
		r.chip.with([&] { r.chip.lose_answers = 1000; });
		auto sent = std::async(std::launch::async, [&] { return r.send(Stream::keyboard, {0, 0, 4, 0, 0, 0, 0, 0}, true); });
		std::this_thread::sleep_for(100ms);
		auto t0 = std::chrono::steady_clock::now();
		r.link->stop();
		CHECK(sent.get() == Delivery::uncertain);
		CHECK(std::chrono::steady_clock::now() - t0 < 1s);
	}
	// The two writers on one wire: with the mouse sending without pause, a keyboard report waits for one mouse
	// report at most.
	{
		Rig r(root);
		r.chip.with([&] { r.chip.baud = 9600; });
		CHECK(r.link->start().empty() && r.link->wait_ready(5s));
		r.chip.with([&] { r.chip.history.clear(); });
		std::atomic<bool> stop{false};
		std::thread mouse([&] {
			while (!stop) r.send(Stream::relative, {0, 1, 1, 0, 0}, false);
		});
		std::this_thread::sleep_for(100ms);
		std::chrono::microseconds worst{0};
		for (int i = 0; i < 10; i++) {
			auto t0 = std::chrono::steady_clock::now();
			CHECK(r.send(Stream::keyboard, {0, 0, static_cast<std::uint8_t>(4 + i), 0, 0, 0, 0, 0}, true) == Delivery::acknowledged);
			worst = std::max(worst, std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0));
			std::this_thread::sleep_for(15ms);
		}
		stop = true;
		mouse.join();
		// One mouse exchange (about 19 ms at 9600) and the keyboard's own (about 22 ms), with room for the machine.
		CHECK(worst < 120ms, std::to_string(worst.count()) + " us");
		// And the mouse was not starved by the keyboard either: its reports went on between the keyboard's.
		CHECK(r.chip.with([&] { return r.chip.relative_reports; }) > 10);
	}
}

// How long a report takes at each rate with a chip that answers at once: the wire alone. Printed, and checked only
// against the arithmetic of the frames (no machine's speed decides the check's result).
void rates(const std::string &root)
{
	std::printf("ch9329: reports a second on the emulated wire (chip latency 0), per baud rate\n");
	std::printf("  %7s %10s %10s %10s %14s\n", "baud", "keyboard", "relative", "absolute", "round trip ms");
	for (int baud : {9600, 38400, 57600, 115200}) {
		ch9329::Settings s;
		s.baud = baud;
		Rig r(root, s);
		r.chip.with([&] { r.chip.baud = baud; });
		CHECK(r.link->start().empty() && r.link->wait_ready(5s));
		double rate[3] = {}, trip = 0;
		for (int kind = 0; kind < 3; kind++) {
			int n = 0;
			auto t0 = std::chrono::steady_clock::now();
			while (std::chrono::steady_clock::now() - t0 < 400ms) {
				Delivery d = kind == 0   ? r.send(Stream::keyboard, {0, 0, 4, 0, 0, 0, 0, 0}, true)
				             : kind == 1 ? r.send(Stream::relative, {0, 1, 1, 0, 0})
				                         : r.send(Stream::absolute, {0, 1, 1, 1, 1, 0, 0});
				CHECK(d == Delivery::acknowledged);
				n++;
			}
			double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			rate[kind] = n / seconds;
			if (kind == 0) trip = 1000.0 * seconds / n;
		}
		std::printf("  %7d %10.0f %10.0f %10.0f %14.1f\n", baud, rate[0], rate[1], rate[2], trip);
		// No faster than the wire allows: a keyboard exchange is 14 + 7 bytes.
		double wire = 1e6 / (ch9329::wire_microseconds(14, baud) + ch9329::wire_microseconds(7, baud));
		CHECK(rate[0] <= wire * 1.02, std::to_string(rate[0]) + " > " + std::to_string(wire));
		CHECK(rate[0] > wire * 0.3);
	}
}

} // namespace

int main(int argc, char **argv)
{
	std::string root = std::string(argc > 1 ? argv[1] : "/tmp") + "/ch9329";
	fs::remove_all(root);
	fs::create_directories(root);
	protocol();
	link(root);
	rates(root);
	return finish("ch9329");
}
