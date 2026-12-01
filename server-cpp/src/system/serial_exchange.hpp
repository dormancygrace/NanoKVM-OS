#pragma once

// One exchange on a serial device, for the AI tools' serial console: text is written, and what the other end sends
// back within a time is returned as text. No http, no server state: serial_console.cpp arranges the use of the
// gadget's port (one holder at a time) around it. Blocking.

#include <chrono>
#include <functional>
#include <string>

namespace nkos::system::serial_exchange {

struct Result {
	// "ok"; "unavailable" (the device does not exist or is not connected); "error"; "cancelled" (given up before
	// all of send was written: none or only a part of it reached the host; or before the answer to a cursor query
	// of the host was written).
	std::string state;
	// What came back, as text: the terminal's control sequences removed, line ends as \n, at most max_bytes (the
	// end is kept: the latest output and the prompt).
	std::string text;
	bool truncated = false;
};

// Opens the device raw (8 bits, no echo, no translation; its settings are put back at the end), drops what was
// pending when something is sent, writes send as it is, and reads until wait has passed, or until the other end
// has been quiet for quiet after sending something (a prompt is complete then). A terminal's question for the
// cursor position (ESC [ 6 n) is answered, as a terminal would: some login programs wait for it. cancelled, when
// set, ends the read early.
Result run(const std::string &device, const std::string &send, std::chrono::milliseconds wait, std::size_t max_bytes,
           const std::function<bool()> &cancelled = {}, std::chrono::milliseconds quiet = std::chrono::milliseconds(400));

// The text of terminal output: CSI, OSC and other ESC sequences removed.
std::string strip_sequences(const std::string &data);
// Then as lines: \r\n and a lone \r are \n, other control characters but the tab are dropped.
std::string plain_text(const std::string &data);

} // namespace nkos::system::serial_exchange
