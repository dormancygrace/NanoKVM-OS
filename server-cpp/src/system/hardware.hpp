#pragma once

// The board and its ATX lines, as the Go server's config/hardware.go. NanoKVM OS uses the GPIO character device
// (ABI v2) with controller-local offsets, written "gpio-v2:<controller label>:<offset>". An ATX pin assignment is
// never guessed: an unknown board has none.

#include <string>

namespace nkos::system {

struct Hardware {
	std::string board;    // device::Board::id, or "" when unknown
	std::string version;  // Alpha, Beta, PCIE, Pro
	std::string gpio_reset, gpio_power, gpio_power_led, gpio_hdd_led;
};

// Read once, from the description of the device (device/board.hpp).
const Hardware &hardware();

} // namespace nkos::system
