#pragma once

// The log of the managed computer (docs/COMPUTER-LOG.md): what the computer sends through its agent, by syslog or by
// netconsole, kept in RAM apart from the NanoKVM's own logs (system/logs), 2 MiB at most, and shown to administrators.
// Off until it is turned on, and then its port is open only to the senders in its list.

#include "http/router.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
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

// The computer has crashed, as the screen or its silence tells: kind is one of "bsod", "panic" and "silent". The id of the
// crash for the event (notify::Event::crash), by which the page shows the log of that time; "" while the log is off. The
// log is saved some seconds later when that is on. Any thread.
std::string crashed(std::string_view kind);
// Whether a crash is to be looked for on the screen.
bool saves_crashes();

// For the assistant's tool (ai/mcp.hpp), with what may be a secret hidden. Blocking.
struct Question {
	int level = 7;
	std::size_t limit = 100;
	std::optional<std::uint64_t> before;
	std::string source, text, crash;
};
struct Reply {
	std::string error, text;
	bool more = false;
	std::uint64_t begin = 0;
	std::vector<std::string> crashes;  // those with a saved log
};
Reply for_assistant(const Question &question);

// Opens the log, and the port when it is on (the server runs).
void start();
void stop();

// GET /api/computer-log, /api/computer-log/file, GET and POST /api/computer-log/settings, POST
// /api/computer-log/saved/delete (administrators).
void add_routes(http::Router &router);

} // namespace nkos::system::computer_log
