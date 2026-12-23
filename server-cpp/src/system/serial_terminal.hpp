#pragma once

// The serial terminal (GET /api/vm/terminal?port=...): the page's bytes go to a tty device and back, without a pty
// or a program. The device is held across brief page disconnects with exclusive access (flock against another server, TIOCEXCL
// against other programs) and raw line settings; one holder per device within the server (claim_serial_port, the
// registry of system/serial_ports.hpp), as the console probe and the functions configured on a port also open it.
// IPMI's Serial over LAN is the one reader and writer that shares the port with a page (Tap). Loop thread only.

#include "http/router.hpp"
#include "http/websocket.hpp"

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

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

// A second user of a port beside its page: both read everything the device sends, and what either sends goes to the
// device in the order it arrives. Whoever comes first opens the port with its own line settings; the page can leave
// and return while the tap stays, and the other way round.
struct Tap {
	virtual ~Tap() = default;
	// Bytes for the device; false when it does not take them now (nothing of data was kept).
	virtual bool write(std::string_view data) = 0;
	// A break condition of break_time, during which nothing should be written; false when bytes written before it are
	// still on their way, unless it is to go at_once.
	virtual bool send_break(bool at_once) = 0;
	// Ends it; neither callback runs afterwards.
	virtual void close() = 0;
};
inline constexpr auto break_time = std::chrono::milliseconds(250);
struct TapCallbacks {
	std::function<void(std::string_view)> output;
	std::function<void()> ended;  // the device went away
};
// Joins the page that has the device with the same line settings, or opens the device for owner; nullptr with error
// when it is not to be had.
std::shared_ptr<Tap> open_tap(const Settings &settings, const std::string &owner, TapCallbacks callbacks, std::string &error);

// Takes the device for owner in the server's registry of serial ports (system/serial_ports.hpp) for as long as it
// is used; nullopt while another owner has it (a page, the console probe, a function configured on the port), with
// who in conflict. The returned function releases it, once the device is closed. Any thread.
std::optional<std::function<void()>> claim_serial_port(const std::string &device, const std::string &owner,
                                                       std::string *conflict = nullptr);

} // namespace nkos::system::serial_terminal
