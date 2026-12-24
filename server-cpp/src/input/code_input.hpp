#pragma once

// Characters the keyboard layout has no key for, typed by their code as the computer's system takes it:
//   alt       Windows: Alt and 0 with the decimal code in the layout's ANSI code page, on the numeric keypad.
//   alt-hex   Windows: Alt, keypad plus and the hexadecimal code point; needs EnableHexNumpad in the registry.
//   linux     Ctrl+Shift+U, the hexadecimal code point and Space, as IBus and GTK take it.
//   mac       Option held over the four hexadecimal digits, in the input source "Unicode Hex Input".

#include "input/keyboard_routes.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::input {

enum class CodeInput { off, alt, alt_hex, linux_hex, mac_hex };

// "" and "off" are off; nullopt for a name that is none.
std::optional<CodeInput> parse_code_input(std::string_view name);

// The keyboard's states, one after another, that type r on layout lang; the last one is empty (all released).
// nullopt when the method cannot type it there.
std::optional<std::vector<KeyChar>> code_input_keys(CodeInput method, const std::string &lang, char32_t r);

} // namespace nkos::input
