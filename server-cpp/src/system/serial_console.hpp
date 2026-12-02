#pragma once

// The headless-Linux console helper, as the Go server's service/vm/serial_console.go: GET /api/vm/serial-console
// (the gadget's identity, the setup script and the helper disk), POST /api/vm/serial-console/test (an Enter on
// ttyGS0 and what the host answers: login, password, shell, text, silent, busy, unavailable, error), and the public
// GET /nanokvm-serial-console.sh the host fetches with curl or wget over the LAN or the USB network.

#include "http/router.hpp"

#include <chrono>
#include <functional>
#include <string>

namespace nkos::system::serial_console {

void add_routes(http::Router &router);

// For the AI tools' serial console. A blocking thread (never the loop).
//
// The gadget's serial port exists (the USB profile has the serial function).
bool port_present();
// One exchange on the port (serial_exchange::run): send is written as it is and what the host sends back within
// wait comes back as text. state: "ok"; "busy" (a terminal page, the console test, the host's sensors in serial
// mode or another program has the port); "unavailable" (no serial function, or the host is not connected);
// "error". prompt: what the text ends with (login, password, shell, text or silent), as the console test says it.
struct Exchange {
	std::string state, text, prompt;
	bool truncated = false;
};
Exchange exchange(const std::string &send, std::chrono::milliseconds wait, std::size_t max_bytes,
                  const std::function<bool()> &cancelled = {});

// The helper disk image (the one built with the computer sensors' agents, else the shipped serial console disk),
// and whether the virtual drive's second LUN holds it (and whether that is an older, replaced image).
std::string helper_disk_image();
void helper_disk_lun(bool &attached, bool &stale);

} // namespace nkos::system::serial_console
