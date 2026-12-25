#pragma once

// The pieces of the RFB protocol (VNC) that need no connection: the sign-in, the encodings of a client, the
// rectangles of a picture, and key and pointer events as USB HID reports. The protocol as in RFC 6143 and the
// community's rfbproto (https://github.com/rfbproto/rfbproto).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::vnc::rfb {

using Report = std::vector<std::uint8_t>;

// Encodings and pseudo-encodings the server uses.
enum : std::int32_t {
	encoding_tight = 7,
	encoding_jpeg = 21,
	encoding_h264 = 50,
	encoding_desktop_size = -223,
	encoding_qemu_keys = -258,
	encoding_led_state = -261,
	encoding_fence = -312,
	encoding_continuous_updates = -313,
	encoding_mouse_buttons = -316,
};

// What a client's SetEncodings lists.
struct Encodings {
	bool tight = false, jpeg = false, h264 = false, desktop_size = false, qemu_keys = false, leds = false,
	     fence = false, continuous_updates = false, mouse_buttons = false;
	// Some way to send it the picture.
	bool picture() const { return tight || jpeg || h264; }
	bool operator==(const Encodings &) const = default;
};
// The big-endian 32-bit numbers of the message.
Encodings parse_encodings(std::string_view numbers);

void put16(std::string &out, std::uint32_t v);
void put32(std::string &out, std::uint32_t v);
std::uint16_t get16(const char *p);
std::uint32_t get32(const char *p);

// The header of a FramebufferUpdate of n rectangles, and of a rectangle.
void put_update(std::string &out, std::uint32_t rectangles);
void put_rectangle(std::string &out, std::uint32_t x, std::uint32_t y, std::uint32_t w, std::uint32_t h,
                   std::int32_t encoding);
// What comes before the JPEG of a Tight rectangle: the compression control byte and the compact length. The length
// has 22 bits.
inline constexpr std::size_t max_tight_jpeg = (1u << 22) - 1;
void put_tight_jpeg(std::string &out, std::size_t length);

// A tile message of the MJPEG capture (docs/VIDEO.md).
struct Tile {
	std::uint16_t x = 0, y = 0, w = 0, h = 0;
	std::string_view jpeg;
};
bool parse_tiles(std::string_view message, std::uint16_t &width, std::uint16_t &height, std::vector<Tile> &tiles);

// The Plain sign-in of VeNCrypt, which goes through TLS: a name and a password, each after its length.
struct Login {
	std::string name, password;
};
inline constexpr std::size_t max_login_field = 255;
enum class LoginRead { more, invalid, done };
// Takes it off the beginning of in once it is complete.
LoginRead take_login(std::string &in, Login &out);
// Compares both in a time that does not tell how much of them is right.
bool same_login(const Login &got, const Login &wanted);

// The HID usage of an XT scan code as the QEMU extended key event carries it (0xe0-prefixed codes with bit 7 set);
// 0 for a key without one.
std::uint8_t scancode_usage(std::uint32_t code);
// The HID usage of a keysym that is not a character: function, editing, keypad and modifier keys; 0 for others.
std::uint8_t keysym_usage(std::uint32_t keysym);
// The character of a keysym; 0 when it is none.
char32_t keysym_character(std::uint32_t keysym);

// The keys a client holds, as keyboard reports.
class Keyboard {
public:
	// The keyboard layout of the computer, for clients that send characters rather than key positions
	// (input/keyboard_routes.hpp).
	std::string layout = "en";

	// The reports of a key event, none when it changes nothing. scancode 0: the client sent only the keysym. caps:
	// the computer's Caps Lock is on.
	std::vector<Report> key(bool down, std::uint32_t keysym, std::uint32_t scancode, bool caps);
	bool holding() const { return !held_.empty(); }
	void clear() { held_.clear(); }

private:
	struct Held {
		std::uint64_t id = 0;
		std::uint8_t usage = 0;
		std::optional<std::uint8_t> modifiers;  // Shift and AltGr as the character needs them
	};
	Report report() const;
	std::vector<Held> held_;  // in the order they were pressed
};

// A client's pointer: the buttons of its last event as HID buttons, and the wheel steps that event added.
class Pointer {
public:
	struct Event {
		std::uint8_t buttons = 0;      // HID: left, right, middle, back, forward
		std::int32_t x = 0, y = 0;     // 0..32767
		std::int8_t wheel = 0, pan = 0;
	};
	// buttons: RFB's bits 0..8 (left, middle, right, wheel up, down, left, right, back, forward).
	Event event(std::uint16_t buttons, std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height);

private:
	std::uint16_t buttons_ = 0;
};

} // namespace nkos::vnc::rfb
