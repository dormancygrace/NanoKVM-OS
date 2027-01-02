#pragma once

// The log of the managed computer (docs/COMPUTER-LOG.md): what the computer sends through its agent, by syslog or by
// netconsole, kept in RAM apart from the NanoKVM's own logs (system/logs), 2 MiB at most, and shown to administrators.
// Off until it is turned on, and then its port is open only to the senders in its list.

#include "http/router.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace nkos::system::computer_log {

// Who may reach the UDP port, for the firewall: none while nothing is received.
struct Access {
	int port = 0;
	std::vector<std::string> senders;
	bool usb = false;
};
Access access();

// The agent on the computer (usb/agent.cpp) is asked by this itself. The sensors agent of the USB network sends by
// requests of its own (usb/host_sensors.cpp): what it is to send is in the answers to them, as "logs LEVEL CURSOR"; "" when
// nothing is wanted from it.
std::string wanted();
// The body of such a request. journal: as the one for Linux sends it. Any thread. False: the computer sends nonsense, or
// too much.
bool accept(std::string_view body, bool journal);

// Opens the log, and the port when it is on (the server runs).
void start();
void stop();

// GET /api/computer-log, /api/computer-log/file, GET and POST /api/computer-log/settings (administrators).
void add_routes(http::Router &router);

} // namespace nkos::system::computer_log
