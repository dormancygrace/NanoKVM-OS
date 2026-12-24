// The VNC server's protocol pieces: the sign-in, encodings, picture rectangles, and key and pointer
// events as HID reports.
#include "check.hpp"
#include "vnc/rfb.hpp"

#include <format>

using namespace nkos::vnc::rfb;

namespace {

std::string hex(std::string_view s)
{
	std::string out;
	for (unsigned char c : s) out += std::format("{:02x}", c);
	return out;
}

std::string text(const std::vector<Report> &reports)
{
	std::string out;
	for (const auto &r : reports) out += (out.empty() ? "" : " ") + hex({reinterpret_cast<const char *>(r.data()), r.size()});
	return out;
}

constexpr std::uint32_t shift_l = 0xffe1, control_l = 0xffe3, level3 = 0xfe03;

void logins()
{
	auto message = [](std::string_view name, std::string_view password) {
		std::string m;
		put32(m, static_cast<std::uint32_t>(name.size()));
		put32(m, static_cast<std::uint32_t>(password.size()));
		return m.append(name).append(password);
	};
	const std::string whole = message("vnc", "Secret12");
	Login got;
	for (std::size_t n = 0; n < whole.size(); n++) {
		std::string in = whole.substr(0, n);
		CHECK(take_login(in, got) == LoginRead::more && in.size() == n, std::to_string(n));
	}
	std::string in = whole + "\1";
	CHECK(take_login(in, got) == LoginRead::done && got.name == "vnc" && got.password == "Secret12" && in == "\1");
	in = message("", "");
	CHECK(take_login(in, got) == LoginRead::done && got.name.empty() && got.password.empty());
	in = message(std::string(max_login_field, 'n'), std::string(max_login_field, 'p'));
	CHECK(take_login(in, got) == LoginRead::done);
	// A length beyond the limit is refused before what it announces comes.
	in = message("vnc", std::string(max_login_field + 1, 'p')).substr(0, 8);
	CHECK(take_login(in, got) == LoginRead::invalid);
	in = "\xff\xff\xff\xff\xff\xff\xff\xff";
	CHECK(take_login(in, got) == LoginRead::invalid);

	const Login right{"vnc", "Secret12"};
	CHECK(same_login(right, right));
	for (const Login &wrong : {Login{"vnc", "Secret13"}, Login{"vnc", "Secret1"}, Login{"vnc", "Secret12 "}, Login{"vnc", ""}, Login{"", "Secret12"},
	                           Login{"admin", "Secret12"}, Login{"", ""}})
		CHECK(!same_login(wrong, right), wrong.name + "/" + wrong.password);
}

void encodings()
{
	std::string m;
	for (std::int32_t e : {7, 16, 5, 0, 50, -223, -258, -261, -312, -313, -316, -26}) put32(m, static_cast<std::uint32_t>(e));
	auto e = parse_encodings(m);
	CHECK(e.tight && e.h264 && !e.jpeg && e.desktop_size && e.qemu_keys && e.leds && e.fence && e.continuous_updates &&
	      e.mouse_buttons && e.picture());
	std::string raw;
	for (std::int32_t v : {16, 5, 0, -223}) put32(raw, static_cast<std::uint32_t>(v));
	CHECK(!parse_encodings(raw).picture());
	CHECK(parse_encodings(m.substr(0, 3)) == Encodings{});
}

void rectangles()
{
	auto tight = [](std::size_t n) {
		std::string s;
		put_tight_jpeg(s, n);
		return hex(s);
	};
	CHECK(tight(5) == "9005");
	CHECK(tight(127) == "907f");
	CHECK(tight(128) == "908001");
	CHECK(tight(10000) == "90904e");  // the example of the protocol's text
	CHECK(tight(16383) == "90ff7f");
	CHECK(tight(16384) == "90808001");
	CHECK(tight(max_tight_jpeg) == "90ffffff");
	std::string s;
	put_update(s, 2);
	put_rectangle(s, 1, 2, 300, 4, encoding_desktop_size);
	CHECK(hex(s) == "00000002" "00010002012c0004" "ffffff21");

	// Two tiles of a 640x480 picture.
	std::string m("\x01\x00\x02\x00\x80\x02\xe0\x01" "\x00\x00\x00\x00\x80\x00\x80\x00\x03\x00\x00\x00"
	              "\x80\x00\x10\x00\x80\x00\x80\x00\x02\x00\x00\x00" "abcde", 37);
	std::uint16_t w = 0, h = 0;
	std::vector<Tile> tiles;
	CHECK(parse_tiles(m, w, h, tiles));
	CHECK(w == 640 && h == 480 && tiles.size() == 2);
	if (tiles.size() == 2) {
		CHECK(tiles[0].jpeg == "abc" && tiles[1].jpeg == "de");
		CHECK(tiles[1].x == 128 && tiles[1].y == 16 && tiles[1].w == 128 && tiles[1].h == 128);
	}
	for (std::size_t n = 0; n < m.size(); n++) {
		tiles.clear();
		CHECK(!parse_tiles(std::string_view(m).substr(0, n), w, h, tiles), std::to_string(n));
	}
}

void scancodes()
{
	CHECK(scancode_usage(0x1e) == 0x04);  // A
	CHECK(scancode_usage(0x2c) == 0x1d);  // Z
	CHECK(scancode_usage(0x32) == 0x10);  // M
	CHECK(scancode_usage(0x02) == 0x1e);  // 1
	CHECK(scancode_usage(0x39) == 0x2c);  // Space
	CHECK(scancode_usage(0x3b) == 0x3a);  // F1
	CHECK(scancode_usage(0x44) == 0x43);  // F10
	CHECK(scancode_usage(0x57) == 0x44);  // F11
	CHECK(scancode_usage(0x58) == 0x45);  // F12
	CHECK(scancode_usage(0x45) == 0x53);  // Num Lock
	CHECK(scancode_usage(0x47) == 0x5f);  // keypad 7
	CHECK(scancode_usage(0x53) == 0x63);  // keypad .
	CHECK(scancode_usage(0x56) == 0x64);  // the key beside the left Shift
	CHECK(scancode_usage(0x54) == 0x46 && scancode_usage(0xb7) == 0x46);  // Print Screen, both codes
	CHECK(scancode_usage(0xc8) == 0x52);  // Up
	CHECK(scancode_usage(0xdb) == 0xe3);  // left GUI
	CHECK(scancode_usage(0) == 0 && scancode_usage(0x5a) == 0 && scancode_usage(0xffffffff) == 0);
}

void keyboard()
{
	{
		Keyboard k;  // positions: the characters do not matter
		CHECK(text(k.key(true, 'q', 0x1e, false)) == "0000040000000000");
		CHECK(text(k.key(true, 'q', 0x1e, false)).empty());  // auto-repeat
		CHECK(text(k.key(true, shift_l, 0x2a, false)) == "0200040000000000");
		CHECK(text(k.key(false, 'Q', 0x1e, false)) == "0200000000000000");
		CHECK(text(k.key(false, shift_l, 0x2a, false)) == "0000000000000000");
		CHECK(text(k.key(false, shift_l, 0x2a, false)).empty());
		CHECK(!k.holding());
	}
	{
		Keyboard k;  // characters on a US layout
		CHECK(text(k.key(true, 'a', 0, false)) == "0000040000000000");
		CHECK(text(k.key(false, 'a', 0, false)) == "0000000000000000");
		// A capital with no Shift event before it (a phone's keyboard), and with one.
		CHECK(text(k.key(true, 'A', 0, false)) == "0200040000000000");
		k.key(false, 'A', 0, false);
		k.key(true, 0xffe2, 0, false);
		CHECK(text(k.key(true, 'A', 0, false)) == "2000040000000000");
		k.key(false, 'A', 0, false);
		// '/' typed with Shift on another layout: the US one has it without.
		CHECK(text(k.key(true, '/', 0, false)) == "0000380000000000");
		CHECK(text(k.key(false, '/', 0, false)) == "2000000000000000");
		k.key(false, 0xffe2, 0, false);
		// Caps Lock of the computer swaps letters only.
		CHECK(text(k.key(true, 'a', 0, true)) == "0200040000000000");
		k.key(false, 'a', 0, true);
		CHECK(text(k.key(true, 'A', 0, true)) == "0000040000000000");
		k.key(false, 'A', 0, true);
		CHECK(text(k.key(true, '1', 0, true)) == "00001e0000000000");
		k.key(false, '1', 0, true);
		// '@' with AltGr held on the viewer's side.
		CHECK(text(k.key(true, level3, 0, false)) == "4000000000000000");
		CHECK(text(k.key(true, '@', 0, false)) == "02001f0000000000");
		k.key(false, '@', 0, false);
		k.key(false, level3, 0, false);
		// A shortcut keeps the modifiers that are held.
		k.key(true, control_l, 0, false);
		CHECK(text(k.key(true, 'c', 0, true)) == "0100060000000000");
		k.key(false, 'c', 0, false);
		k.key(false, control_l, 0, false);
		CHECK(!k.holding());
		// Down as '!', up as '1' (Shift went up first): nothing stays down.
		k.key(true, shift_l, 0, false);
		k.key(true, '!', 0, false);
		k.key(false, shift_l, 0, false);
		CHECK(text(k.key(false, '1', 0, false)) == "0000000000000000");
		CHECK(!k.holding());
	}
	{
		Keyboard k;
		// Cyrillic by its place on the keyboard: the old keysym and the Unicode one.
		CHECK(text(k.key(true, 0x6c6, 0, false)) == "0000040000000000");  // ф
		k.key(false, 0x6c6, 0, false);
		CHECK(text(k.key(true, 0x1000424, 0, false)) == "0200040000000000");  // Ф
		k.key(false, 0x1000424, 0, false);
		CHECK(text(k.key(true, 0x6a3, 0, false)) == "0000350000000000");  // ё
		k.key(false, 0x6a3, 0, false);
		CHECK(text(k.key(true, 0x10065e5, 0, false)).empty());  // no key has it
		CHECK(!k.holding());
		k.layout = "de";
		CHECK(text(k.key(true, 'z', 0, false)) == "00001c0000000000");
		k.key(false, 'z', 0, false);
		CHECK(text(k.key(true, '@', 0, false)) == "4000140000000000");
		k.key(false, '@', 0, false);
	}
	{
		Keyboard k;  // more keys than a report holds
		std::string last;
		for (std::uint32_t code = 0x10; code < 0x17; code++) last = text(k.key(true, 0, code, false));
		CHECK(last == "0000010101010101");
		CHECK(text(k.key(false, 0, 0x10, false)) == "00001a0815171c18");
	}
	{
		Keyboard k;
		k.layout = "es";  // á is a dead key and a letter
		auto typed = k.key(true, 0xe1, 0, false);
		CHECK(typed.size() == 5 && typed.back() == Report(8, 0), text(typed));
		CHECK(!k.holding());
	}
}

void pointer()
{
	Pointer p;
	auto e = p.event(0, 0, 0, 1920, 1080);
	CHECK(e.x == 0 && e.y == 0 && e.buttons == 0);
	e = p.event(0, 1919, 1079, 1920, 1080);
	CHECK(e.x == 32767 && e.y == 32767);
	e = p.event(0, 5000, 540, 1920, 1080);
	CHECK(e.x == 32767 && e.y == 16399, std::to_string(e.y));
	CHECK(p.event(0x01, 0, 0, 100, 100).buttons == 1);
	CHECK(p.event(0x02, 0, 0, 100, 100).buttons == 4);
	CHECK(p.event(0x04, 0, 0, 100, 100).buttons == 2);
	CHECK(p.event(0x180, 0, 0, 100, 100).buttons == 0x18);
	e = p.event(0x08, 0, 0, 100, 100);
	CHECK(e.wheel == 1 && e.buttons == 0);
	CHECK(p.event(0x08, 1, 0, 100, 100).wheel == 0);  // still down: the same step
	p.event(0, 1, 0, 100, 100);
	CHECK(p.event(0x11, 1, 0, 100, 100).wheel == -1);
	CHECK(p.event(0x20, 1, 0, 100, 100).pan == -1);
	CHECK(p.event(0x40, 1, 0, 100, 100).pan == 1);
	CHECK(p.event(0, 3, 3, 0, 0).x == 0);
}

} // namespace

int main()
{
	logins();
	encodings();
	rectangles();
	scancodes();
	keyboard();
	pointer();
	return finish("vnc_rfb");
}
