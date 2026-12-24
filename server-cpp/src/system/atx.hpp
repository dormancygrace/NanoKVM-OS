#pragma once

// The ATX switches (System > Device), as the Go server's service/vm/atx.go, in two parts:
// - the host's power and reset buttons: whether the board's lines press them (/etc/nkos/atx: on/off; absent: the
//   board's default, written at the first start: on for PCIe, off for Cube and Lite, which need the KVM-B board);
// - the host's power and HDD LEDs: whether the board's lines are read (/etc/nkos/atx-leds: on/off; written at the first
//   start from /etc/nkos/atx, which switched both before). The LED monitor runs while they are on.

#include "http/router.hpp"
#include "system/hardware.hpp"

#include <chrono>
#include <string>

namespace nkos::system::atx {

bool available();
// One press of a line (held for duration); "" or the error. The page's presses, the sensors watchdog and the BMC share
// it, so presses never overlap.
std::string pulse_line(const std::string &device, std::chrono::milliseconds duration);
// The same; reached: the line was told to go active, so that after an error too what is wired to it may have been
// pressed.
std::string pulse_line(const std::string &device, std::chrono::milliseconds duration, bool &reached);
// The host's buttons are pressed through the board.
bool enabled();
// The host's LEDs are read through the board.
bool leds_enabled();
// The board's ATX lines that are in use: no button lines while the buttons are off, no LED lines while the LEDs are.
Hardware lines();
// Writes the board's defaults at the first start; starts the LED monitor when the LEDs are on.
void start();
void stop();

// GET /api/vm/atx, POST /api/vm/atx (administrators).
void add_routes(http::Router &router);

} // namespace nkos::system::atx
