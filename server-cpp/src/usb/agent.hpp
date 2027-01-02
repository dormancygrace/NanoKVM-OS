#pragma once

// NanoKVM OS Agent on the computer (addons/host-sensors/agent): a program of the user that is signed in there, which
// shares its clipboard, takes files, runs a shell for the web page and sends the computer's sensors, over a USB
// interface of its own (the composition's "agent"). usb/agent_session.hpp speaks its protocol, and nkos-agent
// (firmware/services/nkos-agent.c) holds the interface.
//
// GET /api/vm/computer-agent: the state and the settings (any signed-in user but a viewer).
// PUT /api/vm/computer-agent {"clipboard","files","terminal"}: what is allowed (administrators).
// POST /api/vm/computer-agent/clipboard/read: {"text","truncated"}; .../clipboard/write {"text","since"}:
// {"kept"}, true when a later copy at the computer stays.
// POST /api/vm/computer-agent/clipboard/copy {"wait"}: what the computer copies; GET .../clipboard/content/:offer: a
// long text or files of it.
// WS /api/vm/computer-agent/files: the page sends {"files":[{"name","size"}]}, then for each file binary messages of a
// little-endian u32 (the file's index) and bytes, at most as many as {"type":"credit","file","bytes"} gave it. Each
// file ends with {"type":"done","file","status":"ok"|"failed"|"cancelled","path"}. Closing cancels the rest.
// With a "key" it pauses it instead: the next socket with the same key gets {"type":"resume","file","sent"} and goes on.
// "target":"files"|"text" puts them into the clipboard, which ends with {"type":"placed","status"}.
// WS /api/vm/computer-agent/terminal (administrators, recent password confirmation): binary messages are the shell's
// bytes, a text {"rows","cols"} resizes. It closes with 4411 and the reason when the shell ends.
//
// Settings and the key the computer knows this NanoKVM by: /etc/nkos/computer-agent.json (0600). Loop thread.

#include "http/router.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace nkos::usb::agent {

void add_routes(http::Router &router);
// Reads the settings and waits for the computer. Call once the loop runs.
void start();
void stop();
// The sensors of the computer (usb/host_sensors.cpp): whether the agent is to send them, and where a report goes. Any
// thread.
void want_sensors(bool wanted);
void on_sensors(std::function<void(std::string_view json)> report);
// The computer's own log (system/computer_log.cpp): what to ask for next (Session::read_logs), and where the answers go, on
// the loop thread. Any thread.
void read_logs(std::optional<std::string> request);
void on_logs(std::function<void(std::string_view json)> batch);
// Whether the agent is there, and whether it can read the log.
enum class Logs { absent, old, able };
Logs logs_state();
// For the live status: what the page may offer now.
std::string status_json();

} // namespace nkos::usb::agent
