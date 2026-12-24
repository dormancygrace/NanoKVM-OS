#pragma once

// The model and the board this device is, from devices/<model>/device.yaml (scripts/device-boards.py). The code asks
// for a property here and never for a model's name.

#include <string>
#include <string_view>

namespace nkos::device {

struct Board {
	std::string_view id, model, version;
	std::string_view monitor;     // whose monitor profiles it takes (video/edid_profiles.hpp)
	std::string_view port_power;  // what feeds the USB port as a host: none, board, shared or pro
	bool lcd;                     // a colour panel with touch and a knob, instead of the OLED
	bool atx_by_default;
	// ATX lines: a Device Tree line name or "<GPIO controller>:<offset>"; "" when there is none.
	std::string_view power, reset, power_led, hdd_led;
};

// This device's board. While the chip cannot tell which one it is, the board with the wiring all its devices share
// (soc::chip.system.unidentified_board), or null.
const Board *board();
// The model's name; "" while the board is not identified.
std::string model();

} // namespace nkos::device
