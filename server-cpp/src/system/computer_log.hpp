#pragma once

// The log of the managed computer (docs/COMPUTER-LOG.md): what the computer sends by syslog or netconsole, kept in RAM
// apart from the NanoKVM's own logs (system/logs), 2 MiB at most, and shown to administrators. Off until it is turned
// on, and then open only to the senders in its list.

#include "http/router.hpp"

#include <string>
#include <vector>

namespace nkos::system::computer_log {

// Who may reach the UDP port, for the firewall: none while nothing is received.
struct Access {
	int port = 0;
	std::vector<std::string> senders;
	bool usb = false;
};
Access access();

// Opens the log, and the port when it is on (the server runs).
void start();
void stop();

// GET /api/computer-log, /api/computer-log/file, GET and POST /api/computer-log/settings (administrators).
void add_routes(http::Router &router);

} // namespace nkos::system::computer_log
