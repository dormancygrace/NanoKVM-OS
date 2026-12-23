#include "vnc/rfb.hpp"

#include "input/keyboard_routes.hpp"

#include <openssl/evp.h>

#include <algorithm>
#include <memory>

namespace nkos::vnc::rfb {

namespace {

constexpr std::uint8_t left_control = 0x01, left_shift = 0x02, left_alt = 0x04, left_gui = 0x08, right_control = 0x10,
                       right_shift = 0x20, right_alt = 0x40, right_gui = 0x80;
constexpr std::uint8_t shifts = left_shift | right_shift;
constexpr std::uint8_t usage_modifiers = 0xe0, usage_rollover = 0x01;
constexpr std::size_t report_keys = 6;

bool is_modifier(std::uint8_t usage) { return usage >= usage_modifiers && usage < usage_modifiers + 8; }

// Letters: Caps Lock swaps their case.
bool is_letter(char32_t c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xff && c != 0xd7 && c != 0xf7) ||
	       (c >= 0x400 && c <= 0x45f) || c == 0x490 || c == 0x491;
}

// The keys that type c on the computer's layout. A character the layout does not have goes by its place on the US or
// the Russian keyboard, for a computer whose active layout has it.
std::vector<input::KeyChar> character_keys(const std::string &layout, char32_t c)
{
	std::vector<input::KeyChar> keys;
	for (const std::string &name : {layout, std::string("en"), std::string("ru")})
		if (input::layout_keys(name, c, keys) && !keys.empty()) return keys;
	return {};
}

std::uint16_t le16(const unsigned char *p) { return static_cast<std::uint16_t>(p[0] | p[1] << 8); }

} // namespace

void put16(std::string &out, std::uint32_t v)
{
	out += static_cast<char>(v >> 8);
	out += static_cast<char>(v);
}

void put32(std::string &out, std::uint32_t v)
{
	put16(out, v >> 16);
	put16(out, v);
}

std::uint16_t get16(const char *p)
{
	auto *u = reinterpret_cast<const unsigned char *>(p);
	return static_cast<std::uint16_t>(u[0] << 8 | u[1]);
}

std::uint32_t get32(const char *p) { return static_cast<std::uint32_t>(get16(p)) << 16 | get16(p + 2); }

Encodings parse_encodings(std::string_view numbers)
{
	Encodings e;
	for (std::size_t at = 0; at + 4 <= numbers.size(); at += 4) {
		switch (static_cast<std::int32_t>(get32(numbers.data() + at))) {
		case encoding_tight: e.tight = true; break;
		case encoding_jpeg: e.jpeg = true; break;
		case encoding_h264: e.h264 = true; break;
		case encoding_desktop_size: e.desktop_size = true; break;
		case encoding_qemu_keys: e.qemu_keys = true; break;
		case encoding_led_state: e.leds = true; break;
		case encoding_fence: e.fence = true; break;
		case encoding_continuous_updates: e.continuous_updates = true; break;
		case encoding_mouse_buttons: e.mouse_buttons = true; break;
		default: break;
		}
	}
	return e;
}

void put_update(std::string &out, std::uint32_t rectangles)
{
	out += '\0';  // FramebufferUpdate
	out += '\0';
	put16(out, rectangles);
}

void put_rectangle(std::string &out, std::uint32_t x, std::uint32_t y, std::uint32_t w, std::uint32_t h,
                   std::int32_t encoding)
{
	put16(out, x);
	put16(out, y);
	put16(out, w);
	put16(out, h);
	put32(out, static_cast<std::uint32_t>(encoding));
}

void put_tight_jpeg(std::string &out, std::size_t length)
{
	out += static_cast<char>(0x90);  // JPEG
	out += static_cast<char>((length & 0x7f) | (length > 0x7f ? 0x80 : 0));
	if (length <= 0x7f) return;
	out += static_cast<char>((length >> 7 & 0x7f) | (length > 0x3fff ? 0x80 : 0));
	if (length > 0x3fff) out += static_cast<char>(length >> 14 & 0xff);
}

bool parse_tiles(std::string_view message, std::uint16_t &width, std::uint16_t &height, std::vector<Tile> &tiles)
{
	constexpr std::size_t header = 8, record = 12;
	auto *p = reinterpret_cast<const unsigned char *>(message.data());
	if (message.size() < header || p[0] != 1) return false;
	std::size_t count = le16(p + 2);
	width = le16(p + 4);
	height = le16(p + 6);
	std::size_t at = header + count * record;
	if (message.size() < at || width == 0 || height == 0) return false;
	for (std::size_t i = 0; i < count; i++) {
		const unsigned char *r = p + header + i * record;
		std::size_t bytes = le16(r + 8) | static_cast<std::size_t>(le16(r + 10)) << 16;
		if (bytes > message.size() - at || bytes > max_tight_jpeg) return false;
		tiles.push_back({le16(r), le16(r + 2), le16(r + 4), le16(r + 6), message.substr(at, bytes)});
		at += bytes;
	}
	return true;
}

std::optional<std::string> challenge_response(std::string_view password, std::string_view challenge)
{
	if (challenge.size() != challenge_size) return std::nullopt;
	std::array<unsigned char, password_size> des{};
	for (std::size_t i = 0; i < std::min(password.size(), password_size); i++)
		for (int bit = 0; bit < 8; bit++)
			if (static_cast<unsigned char>(password[i]) >> bit & 1) des[i] |= static_cast<unsigned char>(0x80 >> bit);
	// Triple DES with one key three times is DES, which OpenSSL has only in its legacy provider.
	std::array<unsigned char, 3 * password_size> key{};
	for (std::size_t i = 0; i < key.size(); i++) key[i] = des[i % password_size];
	std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> cipher(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
	std::string out(challenge_size, '\0');
	int n = 0;
	if (!cipher || EVP_EncryptInit_ex(cipher.get(), EVP_des_ede3_ecb(), nullptr, key.data(), nullptr) != 1 ||
	    EVP_CIPHER_CTX_set_padding(cipher.get(), 0) != 1 ||
	    EVP_EncryptUpdate(cipher.get(), reinterpret_cast<unsigned char *>(out.data()), &n,
	                      reinterpret_cast<const unsigned char *>(challenge.data()), static_cast<int>(challenge.size())) != 1 ||
	    n != static_cast<int>(challenge_size))
		return std::nullopt;
	return out;
}

// ---------------------------------------------------------------------------------------------------------------
// Keys

std::uint8_t scancode_usage(std::uint32_t code)
{
	// Set 1 make codes 0x00..0x59.
	static constexpr std::uint8_t plain[] = {
		0,    0x29, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2d, 0x2e, 0x2a, 0x2b,  // Esc 1..0 - = Backspace Tab
		0x14, 0x1a, 0x08, 0x15, 0x17, 0x1c, 0x18, 0x0c, 0x12, 0x13, 0x2f, 0x30, 0x28, 0xe0, 0x04, 0x16,  // Q..P [ ] Enter Ctrl A S
		0x07, 0x09, 0x0a, 0x0b, 0x0d, 0x0e, 0x0f, 0x33, 0x34, 0x35, 0xe1, 0x31, 0x1d, 0x1b, 0x06, 0x19,  // D..L ; ' ` Shift \ Z X C V
		0x05, 0x11, 0x10, 0x36, 0x37, 0x38, 0xe5, 0x55, 0xe2, 0x2c, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e,  // B N M , . / Shift KP* Alt Space Caps F1..F5
		0x3f, 0x40, 0x41, 0x42, 0x43, 0x53, 0x47, 0x5f, 0x60, 0x61, 0x56, 0x5c, 0x5d, 0x5e, 0x57, 0x59,  // F6..F10 Num Scroll KP7..KP1
		0x5a, 0x5b, 0x62, 0x63, 0x46, 0,    0x64, 0x44, 0x45, 0x67,                                      // KP2 KP3 KP0 KP. SysRq - ISO\ F11 F12 KP=
	};
	if (code < sizeof plain) return plain[code];
	switch (code) {
	case 0x70: return 0x88;  // Katakana/Hiragana
	case 0x71: return 0x91;  // Hanja
	case 0x72: return 0x90;  // Hangul
	case 0x73: return 0x87;  // Ro
	case 0x79: return 0x8a;  // Henkan
	case 0x7b: return 0x8b;  // Muhenkan
	case 0x7d: return 0x89;  // Yen
	case 0x7e: return 0x85;  // keypad comma
	case 0x9c: return 0x58;  // keypad Enter
	case 0x9d: return 0xe4;  // right Ctrl
	case 0xb5: return 0x54;  // keypad /
	case 0xb7: return 0x46;  // Print Screen
	case 0xb8: return 0xe6;  // right Alt
	case 0xc6: return 0x48;  // Pause
	case 0xc7: return 0x4a;  // Home
	case 0xc8: return 0x52;  // Up
	case 0xc9: return 0x4b;  // Page Up
	case 0xcb: return 0x50;  // Left
	case 0xcd: return 0x4f;  // Right
	case 0xcf: return 0x4d;  // End
	case 0xd0: return 0x51;  // Down
	case 0xd1: return 0x4e;  // Page Down
	case 0xd2: return 0x49;  // Insert
	case 0xd3: return 0x4c;  // Delete
	case 0xdb: return 0xe3;  // left GUI
	case 0xdc: return 0xe7;  // right GUI
	case 0xdd: return 0x65;  // Menu
	default: return 0;
	}
}

std::uint8_t keysym_usage(std::uint32_t k)
{
	if (k >= 0xffbe && k <= 0xffc9) return static_cast<std::uint8_t>(0x3a + (k - 0xffbe));  // F1..F12
	if (k >= 0xffca && k <= 0xffd5) return static_cast<std::uint8_t>(0x68 + (k - 0xffca));  // F13..F24
	if (k >= 0xffb1 && k <= 0xffb9) return static_cast<std::uint8_t>(0x59 + (k - 0xffb1));  // keypad 1..9
	switch (k) {
	case 0xff08: return 0x2a;  // BackSpace
	case 0xff09: case 0xfe20: case 0xff89: return 0x2b;  // Tab, ISO_Left_Tab, KP_Tab
	case 0xff0a: case 0xff0d: return 0x28;  // Linefeed, Return
	case 0xff13: case 0xff6b: return 0x48;  // Pause, Break
	case 0xff14: return 0x47;  // Scroll_Lock
	case 0xff15: case 0xff61: return 0x46;  // Sys_Req, Print
	case 0xff1b: return 0x29;  // Escape
	case 0xff50: return 0x4a;  // Home
	case 0xff51: return 0x50;  // Left
	case 0xff52: return 0x52;  // Up
	case 0xff53: return 0x4f;  // Right
	case 0xff54: return 0x51;  // Down
	case 0xff55: return 0x4b;  // Page_Up
	case 0xff56: return 0x4e;  // Page_Down
	case 0xff57: return 0x4d;  // End
	case 0xff63: return 0x49;  // Insert
	case 0xffff: return 0x4c;  // Delete
	case 0xff67: return 0x65;  // Menu
	case 0xff7f: return 0x53;  // Num_Lock
	case 0xff8d: return 0x58;  // KP_Enter
	case 0xff95: return 0x5f;  // KP_Home
	case 0xff96: return 0x5c;  // KP_Left
	case 0xff97: return 0x60;  // KP_Up
	case 0xff98: return 0x5e;  // KP_Right
	case 0xff99: return 0x5a;  // KP_Down
	case 0xff9a: return 0x61;  // KP_Page_Up
	case 0xff9b: return 0x5b;  // KP_Page_Down
	case 0xff9c: return 0x59;  // KP_End
	case 0xff9d: return 0x5d;  // KP_Begin
	case 0xff9e: case 0xffb0: return 0x62;  // KP_Insert, KP_0
	case 0xff9f: case 0xffae: case 0xffac: return 0x63;  // KP_Delete, KP_Decimal, KP_Separator
	case 0xffaa: return 0x55;  // KP_Multiply
	case 0xffab: return 0x57;  // KP_Add
	case 0xffad: return 0x56;  // KP_Subtract
	case 0xffaf: return 0x54;  // KP_Divide
	case 0xffbd: return 0x67;  // KP_Equal
	case 0xffe1: return 0xe1;  // Shift_L
	case 0xffe2: return 0xe5;  // Shift_R
	case 0xffe3: return 0xe0;  // Control_L
	case 0xffe4: return 0xe4;  // Control_R
	case 0xffe5: return 0x39;  // Caps_Lock
	case 0xffe9: return 0xe2;  // Alt_L
	case 0xffea: case 0xfe03: case 0xff7e: return 0xe6;  // Alt_R, ISO_Level3_Shift, Mode_switch
	case 0xffe7: case 0xffeb: return 0xe3;  // Meta_L, Super_L
	case 0xffe8: case 0xffec: return 0xe7;  // Meta_R, Super_R
	default: return 0;
	}
}

char32_t keysym_character(std::uint32_t k)
{
	if ((k >= 0x20 && k <= 0x7e) || (k >= 0xa0 && k <= 0xff)) return k;
	if (k > 0x01000000 && k <= 0x0110ffff) return k & 0xffffff;
	if (k == 0x20ac) return 0x20ac;  // EuroSign
	// Cyrillic, in the order of KOI8-R.
	if (k >= 0x6c0 && k <= 0x6ff) {
		static constexpr char32_t letters[] = U"юабцдефгхийклмнопярстужвьызшэщчъ";
		char32_t c = letters[(k - 0x6c0) & 0x1f];
		return k >= 0x6e0 ? c - 0x20 : c;
	}
	switch (k) {
	case 0x6a3: return U'ё';
	case 0x6b3: return U'Ё';
	case 0x6a4: return U'є';
	case 0x6b4: return U'Є';
	case 0x6a6: return U'і';
	case 0x6b6: return U'І';
	case 0x6a7: return U'ї';
	case 0x6b7: return U'Ї';
	case 0x6ad: return U'ґ';
	case 0x6bd: return U'Ґ';
	case 0x6b0: return U'№';
	default: return 0;
	}
}

Report Keyboard::report() const
{
	Report r(8, 0);
	const std::optional<std::uint8_t> *wanted = nullptr;
	std::size_t keys = 0;
	for (const Held &h : held_) {
		if (is_modifier(h.usage)) {
			r[0] |= static_cast<std::uint8_t>(1 << (h.usage - usage_modifiers));
			continue;
		}
		if (h.modifiers) wanted = &h.modifiers;
		if (keys < report_keys) r[2 + keys] = h.usage;
		keys++;
	}
	if (keys > report_keys) std::fill(r.begin() + 2, r.end(), usage_rollover);
	// A shortcut keeps the modifiers as they are held; a character gets the ones it needs.
	constexpr std::uint8_t shortcut = left_control | right_control | left_alt | left_gui | right_gui;
	if (wanted && !(r[0] & shortcut)) {
		std::uint8_t shift = r[0] & shifts;
		r[0] = static_cast<std::uint8_t>(**wanted & right_alt);
		if (**wanted & shifts) r[0] |= shift ? shift : left_shift;
	}
	return r;
}

std::vector<Report> Keyboard::key(bool down, std::uint32_t keysym, std::uint32_t scancode, bool caps)
{
	Held key;
	std::vector<Report> out;
	key.id = scancode ? std::uint64_t{1} << 32 | scancode : keysym;
	char32_t character = 0;
	if (scancode) key.usage = scancode_usage(scancode);
	if (!key.usage) key.usage = keysym_usage(keysym);
	if (!key.usage) character = keysym_character(keysym);

	auto same = std::find_if(held_.begin(), held_.end(), [&](const Held &h) { return h.id == key.id; });
	if (!down) {
		if (same != held_.end()) {
			held_.erase(same);
		} else {
			// The key went down as another character (Shift changed in between). Which one is not known on another
			// layout: every character key goes up rather than one staying down.
			if (!character) return out;
			if (std::erase_if(held_, [](const Held &h) { return h.modifiers.has_value(); }) == 0) return out;
		}
		out.push_back(report());
		return out;
	}
	if (same != held_.end()) return out;  // the client's auto-repeat: the computer repeats by itself
	if (character) {
		auto keys = character_keys(layout, character);
		if (keys.empty()) return out;
		if (keys.size() > 1) {
			// A dead key and the letter after it: typed at once.
			for (const auto &k : keys) {
				Report press(8, 0);
				press[0] = k.modifiers;
				press[2] = k.code;
				out.push_back(std::move(press));
				out.push_back(Report(8, 0));
			}
			out.push_back(report());
			return out;
		}
		key.usage = keys[0].code;
		std::uint8_t modifiers = keys[0].modifiers;
		if (caps && is_letter(character)) modifiers ^= left_shift;
		key.modifiers = modifiers;
	}
	if (!key.usage) return out;
	// The same key under another character: it goes up first.
	if (std::erase_if(held_, [&](const Held &h) { return h.usage == key.usage; }) > 0) out.push_back(report());
	held_.push_back(key);
	out.push_back(report());
	return out;
}

Pointer::Event Pointer::event(std::uint16_t buttons, std::uint32_t x, std::uint32_t y, std::uint32_t width,
                              std::uint32_t height)
{
	auto scale = [](std::uint32_t v, std::uint32_t size) {
		if (size < 2) return 0;
		return static_cast<std::int32_t>((std::uint64_t{std::min(v, size - 1)} * 32767 + (size - 1) / 2) / (size - 1));
	};
	Event e;
	e.x = scale(x, width);
	e.y = scale(y, height);
	// RFB's order to HID's: left, middle, right, then back and forward.
	static constexpr struct {
		std::uint16_t rfb;
		std::uint8_t hid;
	} map[] = {{0x01, 0x01}, {0x02, 0x04}, {0x04, 0x02}, {0x80, 0x08}, {0x100, 0x10}};
	for (auto &m : map)
		if (buttons & m.rfb) e.buttons |= m.hid;
	// A wheel step is a press of its button.
	std::uint16_t pressed = buttons & static_cast<std::uint16_t>(~buttons_);
	e.wheel = static_cast<std::int8_t>((pressed & 0x08 ? 1 : 0) - (pressed & 0x10 ? 1 : 0));
	e.pan = static_cast<std::int8_t>((pressed & 0x40 ? 1 : 0) - (pressed & 0x20 ? 1 : 0));
	buttons_ = buttons;
	return e;
}

} // namespace nkos::vnc::rfb
