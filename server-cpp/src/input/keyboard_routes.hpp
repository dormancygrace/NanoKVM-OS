#pragma once

// The HTTP input routes, as the Go server's service/hid: paste text (in one of layout_names(); normal or slow), key sequences (Ctrl+Alt+Del, a SysRq key, REISUB), the keyboard LEDs, the shortcuts and the leader key,
// and resetting the USB PHY. Routes that type ask for the input lease of the tab with input control
// (X-NanoKVM-Input-Lease) and check it again before every key press.

#include "http/router.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nkos::input {

void add_keyboard_routes(http::Router &router);

// A key press of a keyboard layout: modifiers and HID usage.
struct KeyChar {
	std::uint8_t modifiers;
	std::uint8_t code;
};

// The keyboard layouts that paste and the AI typing tool know, by code: en (US, also ""), en-GB, de, fr, es, it, ru
// (Russian, without Latin letters), ja (JIS). The layout has to be the one the host has active.
const std::vector<std::string> &layout_names();
bool layout_known(const std::string &lang);
// The presses that type r in the layout lang: one, or two where a dead key comes first (the Spanish accented
// letters, and an accent itself: its dead key and Space). False when the layout has no key for r, or none that
// types it the same on Windows and in xkb, or lang is unknown.
bool layout_keys(const std::string &lang, char32_t r, std::vector<KeyChar> &out);

} // namespace nkos::input
