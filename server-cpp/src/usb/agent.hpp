#pragma once

// The agent on the computer: a program of the user that is signed in there, which shares its clipboard, takes files
// and runs a shell for the web page, over a USB interface of its own (the composition's "agent"). The program is
// JetKVM's IP-KVM OS Services (https://github.com/jetkvm/os-services); usb/agent_session.hpp speaks its protocol, and
// nkos-agent (firmware/services/nkos-agent.c) holds the interface.
//
// GET /api/vm/computer-agent: the state and the settings (any signed-in user but a viewer).
// PUT /api/vm/computer-agent {"clipboard","files","terminal"}: what is allowed (administrators).
// POST /api/vm/computer-agent/clipboard/read: {"text","truncated"}; .../clipboard/write {"text"}.
// WS /api/vm/computer-agent/files: the page sends {"files":[{"name","size"}]}, then for each file binary messages of a
// little-endian u32 (the file's index) and bytes, at most as many as {"type":"credit","file","bytes"} gave it. Each
// file ends with {"type":"done","file","status":"ok"|"failed"|"cancelled","path"}. Closing cancels the rest.
// WS /api/vm/computer-agent/terminal (administrators, recent password confirmation): binary messages are the shell's
// bytes, a text {"rows","cols"} resizes. It closes with 4411 and the reason when the shell ends.
//
// Settings and the key the computer knows this NanoKVM by: /etc/kvm/computer-agent.json (0600). Loop thread.

#include "http/router.hpp"

#include <string>

namespace nkos::usb::agent {

void add_routes(http::Router &router);
// Reads the settings and waits for the computer. Call once the loop runs.
void start();
void stop();
// For the live status: what the page may offer now.
std::string status_json();

} // namespace nkos::usb::agent
