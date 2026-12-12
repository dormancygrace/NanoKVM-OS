#pragma once

// The serial terminal (GET /api/vm/terminal?port=...): the page's bytes go to a tty device and back, without a pty
// or a program. The device is held across brief page disconnects with exclusive access (flock against another server, TIOCEXCL
// against other programs) and raw line settings; one holder per device within the server (claim_serial_port, the
// registry of system/serial_ports.hpp), as the console probe and the functions configured on a port also open it. Loop thread only.

#include "http/router.hpp"
#include "http/websocket.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace nkos::system::serial_terminal {

struct Settings {
	std::string device;
	int baud = 9600;
	std::string parity = "none";  // none, even, odd
	std::string flow = "none";    // none, hard, soft
	int data_bits = 8;
	int stop_bits = 1;
	bool operator==(const Settings &) const = default;
};

// The terminal's serial parameters from the query, or the error text for a 400. The gadget port (ttyGS) is a USB
// byte stream whose line coding is nominal: it always gets 9600 8N1 without flow control, so inherited termios
// cannot swallow stream bytes.
std::optional<Settings> settings_from_query(const http::Request &request, std::string &error);

std::shared_ptr<http::WsHandler> make_page(Settings settings, std::string resume_id);

// Takes the device for owner in the server's registry of serial ports (system/serial_ports.hpp) for as long as it
// is used; nullopt while another owner has it (a page, the console probe, a function configured on the port), with
// who in conflict. The returned function releases it, once the device is closed. Any thread.
std::optional<std::function<void()>> claim_serial_port(const std::string &device, const std::string &owner,
                                                       std::string *conflict = nullptr);

} // namespace nkos::system::serial_terminal
