#include "input/media_keys.hpp"

#include "input/hid.hpp"
#include "config/config.hpp"

#include <array>
#include <atomic>
#include <fstream>
#include <map>
#include <mutex>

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

constexpr const char *host_os_file = "/etc/nkos/host-os";
constexpr std::uint8_t shift = 0x02, option = 0x04, command = 0x08;

const std::map<std::string_view, std::uint8_t> lock_keys = {
	{"CapsLock", 0x39}, {"NumLock", 0x53}, {"ScrollLock", 0x47}, {"Clear", 0x53},
};

struct Chord {
	std::uint8_t modifiers, usage;
};

// Chrome on macOS does not act on the browser usages from a consumer report.
const std::map<std::string_view, Chord> mac_browser = {
	{"BrowserSearch", {command, 0x0f}}, // Cmd+L
	{"BrowserHome", {command | shift, 0x0b}}, // Cmd+Shift+H
	{"BrowserBack", {command, 0x2f}}, // Cmd+[
	{"BrowserForward", {command, 0x30}}, // Cmd+]
	{"BrowserStop", {0, 0x29}}, // Esc
	{"BrowserRefresh", {command, 0x15}}, // Cmd+R
	{"BrowserFavorites", {command | option, 0x05}}, // Cmd+Option+B
};

std::atomic<HostOs> &saved_host_os()
{
	static std::atomic<HostOs> os{[] {
		std::ifstream in(host_os_file);
		std::string value;
		in >> value;
		return parse_host_os(value).value_or(HostOs::windows);
	}()};
	return os;
}

Tap keyboard_tap(std::uint8_t modifiers, std::uint8_t usage)
{
	return {{modifiers, 0, usage, 0, 0, 0, 0, 0}, std::vector<std::uint8_t>(8, 0), true};
}

} // namespace

std::optional<HostOs> parse_host_os(std::string_view name)
{
	if (name == "win") return HostOs::windows;
	if (name == "linux") return HostOs::linux_os;
	if (name == "mac") return HostOs::macos;
	return std::nullopt;
}

std::string_view host_os_name(HostOs os)
{
	switch (os) {
	case HostOs::linux_os: return "linux";
	case HostOs::macos: return "mac";
	case HostOs::windows: return "win";
	}
	return "win";
}

HostOs host_os() { return saved_host_os().load(); }

bool set_host_os(HostOs os)
{
	static std::mutex writer;
	std::lock_guard lock(writer);
	bool replaced = false;
	const bool durable = config::atomic_write(host_os_file, std::string(host_os_name(os)) + '\n', 0644, &replaced);
	if (replaced) saved_host_os().store(os);
	return durable;
}

bool is_lock_key(std::string_view name) { return lock_keys.contains(name); }

std::optional<Tap> host_key(HostOs os, std::string_view name)
{
	if (os == HostOs::macos) {
		if (name == "ScrollLock" || name == "MediaStop") return std::nullopt;
		if (auto it = mac_browser.find(name); it != mac_browser.end())
			return keyboard_tap(it->second.modifiers, it->second.usage);
	}
	if (auto it = lock_keys.find(name); it != lock_keys.end()) {
		auto tap = keyboard_tap(0, it->second);
		// macOS filters brief Caps Lock taps. This duration toggled the LED in both directions.
		if (os == HostOs::macos && name == "CapsLock") tap.default_hold = std::chrono::milliseconds(145);
		return tap;
	}
	if (auto key = find(name)) return Tap{press(*key), release(*key), false};
	return std::nullopt;
}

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
