#include "input/code_input.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <iterator>

namespace nkos::input {

namespace {

constexpr std::uint8_t left_ctrl = 0x01, left_shift = 0x02, left_alt = 0x04;
constexpr std::uint8_t keypad_plus = 0x57, keypad_1 = 0x59, keypad_0 = 0x62;

using States = std::vector<KeyChar>;

// The Windows code pages' upper halves; 0 where a byte has no character.
constexpr std::array<char16_t, 32> cp1252_80 = {
	0x20ac, 0, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017d, 0,
	0, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0, 0x017e, 0x0178};
constexpr std::array<char16_t, 64> cp1251_80 = {
	0x0402, 0x0403, 0x201a, 0x0453, 0x201e, 0x2026, 0x2020, 0x2021, 0x20ac, 0x2030, 0x0409, 0x2039, 0x040a, 0x040c, 0x040b, 0x040f,
	0x0452, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0, 0x2122, 0x0459, 0x203a, 0x045a, 0x045c, 0x045b, 0x045f,
	0x00a0, 0x040e, 0x045e, 0x0408, 0x00a4, 0x0490, 0x00a6, 0x00a7, 0x0401, 0x00a9, 0x0404, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x0407,
	0x00b0, 0x00b1, 0x0406, 0x0456, 0x0491, 0x00b5, 0x00b6, 0x00b7, 0x0451, 0x2116, 0x0454, 0x00bb, 0x0458, 0x0405, 0x0455, 0x0457};

template <std::size_t N>
std::optional<int> find_upper(const std::array<char16_t, N> &table, char32_t r)
{
	auto it = std::ranges::find(table, r);
	if (it == table.end()) return std::nullopt;
	return 0x80 + static_cast<int>(it - table.begin());
}

// The byte of r in the ANSI code page Windows uses with the layout.
std::optional<int> ansi_byte(const std::string &lang, char32_t r)
{
	if (r >= 0x20 && r < 0x7f) return static_cast<int>(r);
	if (r < 0x80 || lang == "ja") return std::nullopt;  // Shift JIS has no single bytes for more
	if (lang == "ru") {
		if (r >= 0x0410 && r <= 0x044f) return 0xc0 + static_cast<int>(r - 0x0410);
		return find_upper(cp1251_80, r);
	}
	if (r >= 0xa0 && r <= 0xff) return static_cast<int>(r);
	return find_upper(cp1252_80, r);
}

std::uint8_t keypad(char digit) { return digit == '0' ? keypad_0 : static_cast<std::uint8_t>(keypad_1 + (digit - '1')); }

// A key pressed and released while the modifiers stay down.
void tap(States &out, std::uint8_t held, KeyChar key)
{
	key.modifiers |= held;
	out.push_back(key);
	out.push_back({held, 0});
}

std::string utf16_hex(char32_t r)
{
	if (r < 0x10000) return std::format("{:04x}", static_cast<unsigned>(r));
	unsigned v = static_cast<unsigned>(r) - 0x10000;
	return std::format("{:04x}{:04x}", 0xd800 + (v >> 10), 0xdc00 + (v & 0x3ff));
}

// A single key of the layout for an ASCII letter or digit.
std::optional<KeyChar> layout_key(const std::string &lang, char c)
{
	std::vector<KeyChar> keys;
	if (!layout_keys(lang, static_cast<char32_t>(c), keys) || keys.size() != 1) return std::nullopt;
	return keys[0];
}

} // namespace

std::optional<CodeInput> parse_code_input(std::string_view name)
{
	if (name.empty() || name == "off") return CodeInput::off;
	if (name == "alt") return CodeInput::alt;
	if (name == "alt-hex") return CodeInput::alt_hex;
	if (name == "linux") return CodeInput::linux_hex;
	if (name == "mac") return CodeInput::mac_hex;
	return std::nullopt;
}

std::optional<std::vector<KeyChar>> code_input_keys(CodeInput method, const std::string &lang, char32_t r)
{
	// Control characters have no picture to insert, and U+FFFD stands for a broken byte of the text.
	if (r < 0x20 || (r >= 0x7f && r < 0xa0) || r == 0xfffd || r > 0x10ffff) return std::nullopt;
	States out;
	switch (method) {
	case CodeInput::off:
		return std::nullopt;
	case CodeInput::alt_hex:
	case CodeInput::alt: {
		// The code page's own code also works where the registry value is missing: it goes first in both.
		out.push_back({left_alt, 0});
		if (auto byte = ansi_byte(lang, r)) {
			for (char digit : std::format("{:04d}", *byte)) tap(out, left_alt, {0, keypad(digit)});
		} else if (method == CodeInput::alt_hex) {
			tap(out, left_alt, {0, keypad_plus});
			for (char digit : std::format("{:x}", static_cast<unsigned>(r))) {
				if (digit <= '9') {
					tap(out, left_alt, {0, keypad(digit)});
					continue;
				}
				// The letter's virtual key, which a Cyrillic layout keeps where the US one has it.
				auto key = layout_key(lang == "ru" ? "en" : lang, digit);
				if (!key) return std::nullopt;
				tap(out, left_alt, *key);
			}
		} else {
			return std::nullopt;
		}
		break;
	}
	case CodeInput::linux_hex: {
		auto u = layout_key(lang, 'u');
		if (!u) return std::nullopt;  // a layout without Latin letters
		out.push_back({left_ctrl | left_shift, 0});
		tap(out, left_ctrl | left_shift, *u);
		out.push_back({0, 0});
		for (char digit : std::format("{:x}", static_cast<unsigned>(r))) {
			auto key = layout_key(lang, digit);
			if (!key) return std::nullopt;
			tap(out, 0, *key);
		}
		tap(out, 0, {0, 0x2c});  // Space
		return out;
	}
	case CodeInput::mac_hex: {
		// The input source has the US layout.
		if (lang != "en") return std::nullopt;
		out.push_back({left_alt, 0});
		for (char digit : utf16_hex(r)) tap(out, left_alt, *layout_key("en", digit));
		break;
	}
	}
	out.push_back({0, 0});
	return out;
}

} // namespace nkos::input
