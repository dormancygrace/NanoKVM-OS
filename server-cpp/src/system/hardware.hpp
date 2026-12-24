#pragma once

// The board and its ATX lines, as the Go server's config/hardware.go. NanoKVM OS uses the GPIO character device
// (ABI v2) with controller-local offsets, written "gpio-v2:<controller label>:<offset>". An ATX pin assignment is
// never guessed: an unknown board has none.

#include <string>

namespace nkos::system {

struct Hardware {
	std::string board;  // alpha, beta, pcie, lite, pro, or "" when unknown
	std::string version;  // Alpha, Beta, PCIE (the native application's revision)
	std::string gpio_reset, gpio_power, gpio_power_led, gpio_hdd_led;
};

// Read once (soc::detect_hardware).
const Hardware &hardware();
std::string gpio_line(const char *controller, int offset);

} // namespace nkos::system
