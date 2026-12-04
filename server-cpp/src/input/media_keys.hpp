#pragma once

// The media and system keys the absolute mouse function sends in the normal USB profile (input/hid.hpp): Consumer
// Control usages (playback, volume, brightness, browser and launch keys) and the System Control keys Power, Sleep and
// Wake Up. Names are KeyboardEvent.code values, as the web page and the MCP tools use them.

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace nkos::input::media {

struct Key {
	std::string_view name;
	bool system = false;     // a System Control key: usage is its bit in the system report
	std::uint16_t usage = 0; // a Consumer Control usage, or the system bit
};

enum class HostOs { windows, linux_os, macos };

std::optional<HostOs> parse_host_os(std::string_view name);
std::string_view host_os_name(HostOs os);
HostOs host_os();
bool set_host_os(HostOs os);

struct Tap {
	std::vector<std::uint8_t> down, up;
	bool keyboard = false;
	std::optional<std::chrono::milliseconds> default_hold = std::nullopt;
};

bool is_lock_key(std::string_view name);
std::optional<Tap> host_key(HostOs os, std::string_view name);

std::span<const Key> keys();
const Key *find(std::string_view name);

// The reports with their report IDs: the key down, and the one that lets it up.
std::vector<std::uint8_t> press(const Key &key);
std::vector<std::uint8_t> release(const Key &key);

} // namespace nkos::input::media
