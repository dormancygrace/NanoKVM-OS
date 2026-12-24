#pragma once

// Which transport carries the HID reports, as the administrator set it: the USB gadget (the default) or a CH9329 on
// a UART. The setting is kept in /etc/nkos/hid-backend.json and applied at the server's start and when it is
// changed.
//
// A change is all or nothing. The new transport's serial port is taken first (a port another function has is a
// refusal that names it, and nothing changes); the setting is saved once the port is held; only then do the
// writers move over. A failure on the way puts back what was there. Before the writers move, what the computer of
// the old transport holds down is released; when that cannot be done (its transport does not answer) the change is
// refused unless it is forced, since the keys would stay down there.
//
// Nothing ever falls back to the other transport by itself: with a CH9329 that does not answer, input fails and
// says so. The two transports may lead to different computers, and input must not reach one it was not meant for.

#include "http/router.hpp"
#include "input/ch9329.hpp"

#include <memory>
#include <string>

namespace nkos::input::hid_setup {

inline std::string config_file = "/etc/nkos/hid-backend.json";
// The gadget controller's state file ("configured" when a computer has enumerated it); "" to find it under
// /sys/class/udc. A variable for the checks.
inline std::string udc_state_file;

struct Config {
	std::string backend = "gadget";  // "gadget" or "ch9329"
	ch9329::Settings ch9329;
	bool operator==(const Config &) const = default;
};

// The saved setting; the defaults (the gadget) when there is none. A file that cannot be used gives the defaults
// and says why in error.
Config load(std::string *error = nullptr);
std::string validate(const Config &config);

// After hid::start(): applies the saved setting. A CH9329 whose port cannot be taken stays the transport, not
// connected: input fails until the setting is changed.
void start();
// Before hid::stop().
void stop();

// The setting in force.
Config current();
// Changes the transport and saves the setting; "" or why not (nothing changed then). force: go on although the
// keys held on the old transport's computer could not be released. Blocking: not from the loop thread.
std::string apply(const Config &next, bool force = false);

// The CH9329's link when it is the transport (for the switch of computers, which waits for it), else nullptr.
std::shared_ptr<ch9329::Link> link();

// {"backend","device","baud","address","keyboardMaxUsage","responseTimeoutMs","state","lastError","chip":{...},
// "capabilities":{...},"bauds":[...]}.
std::string status_json();

// GET and POST /api/hid/backend (administrators).
void add_routes(http::Router &router);

} // namespace nkos::input::hid_setup
