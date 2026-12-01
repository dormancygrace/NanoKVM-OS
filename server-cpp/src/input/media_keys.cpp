#include "input/media_keys.hpp"

#include "input/hid.hpp"

#include <array>

namespace nkos::input::media {

namespace {

// HID Usage Tables 1.5, Consumer page (0x0C) and Generic Desktop System Control (0x81-0x83).
constexpr std::array<Key, 26> table = {{
	{"MediaPlayPause", false, 0xcd},
	{"MediaStop", false, 0xb7},
	{"MediaTrackNext", false, 0xb5},
	{"MediaTrackPrevious", false, 0xb6},
	{"MediaFastForward", false, 0xb3},
	{"MediaRewind", false, 0xb4},
	{"Eject", false, 0xb8},
	{"AudioVolumeMute", false, 0xe2},
	{"AudioVolumeUp", false, 0xe9},
	{"AudioVolumeDown", false, 0xea},
	{"BrightnessUp", false, 0x6f},
	{"BrightnessDown", false, 0x70},
	{"BrowserSearch", false, 0x221},
	{"BrowserHome", false, 0x223},
	{"BrowserBack", false, 0x224},
	{"BrowserForward", false, 0x225},
	{"BrowserStop", false, 0x226},
	{"BrowserRefresh", false, 0x227},
	{"BrowserFavorites", false, 0x22a},
	{"LaunchMail", false, 0x18a},
	{"LaunchApp1", false, 0x194},  // the file browser ("My Computer")
	{"LaunchApp2", false, 0x192},  // the calculator
	{"MediaSelect", false, 0x183}, // the media player
	{"Power", true, hid::system_power},
	{"Sleep", true, hid::system_sleep},
	{"WakeUp", true, hid::system_wake},
}};

} // namespace

std::span<const Key> keys() { return table; }

const Key *find(std::string_view name)
{
	for (const auto &k : table)
		if (k.name == name) return &k;
	return nullptr;
}

std::vector<std::uint8_t> press(const Key &key)
{
	if (key.system) return {hid::system_report_id, static_cast<std::uint8_t>(key.usage)};
	return {hid::consumer_report_id, static_cast<std::uint8_t>(key.usage), static_cast<std::uint8_t>(key.usage >> 8)};
}

std::vector<std::uint8_t> release(const Key &key)
{
	if (key.system) return {hid::system_report_id, 0};
	return {hid::consumer_report_id, 0, 0};
}

} // namespace nkos::input::media
