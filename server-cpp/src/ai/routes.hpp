#pragma once

// The AI families on the server: router/control.go (/api/ai/control), router/mcp.go (/api/mcp) and the agent
// (/api/agent), with the devices, the HID writes, the capture leases and the chat relay they use.

#include "http/router.hpp"

namespace nkos::ai {

// The routes; also makes manual input yield to an agent chat. Before http::run.
void add_routes(http::Router &router);

// The plain-HTTP listener's handler while HTTPS serves (http::on_plain_http): the agent's loopback MCP for a
// loopback caller with the internal token; false for anything else (redirected).
bool plain_http(const http::Request &request, http::Response &response);
// Whether an opted-in MCP request can use the normal router on the redirect listener.
bool route_plain_http(const http::Request &request);

// The token the agent calls back with exists. Before the listeners.
bool ensure_internal_token();

// Once the server listens (nothing to restore: the agent starts with a chat).
void start();
// Before the loop ends, on it: the agent's chats close and their cleanup is waited for (a few seconds at most).
void stop();

} // namespace nkos::ai
