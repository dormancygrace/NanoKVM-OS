#pragma once

// The AI tools and who may use them. One catalogue serves both AI clients: the built-in agent (ZeroClaw, over the
// loopback MCP of agent.cpp) and the external MCP clients (mcp.cpp); the tools themselves are mcp.cpp's. The
// administrator allows or denies each tool for each of the two (Settings > AI > Tools); what is not chosen follows
// the tool's default. A denied tool is not listed to that client and is refused if called. For the agent there is
// a third choice, ask: the tool is listed, and each call waits for the user's yes in the chat (agent_acp.cpp). An
// MCP client has nobody to ask.
//
// /etc/kvm/ai-tools.json (0600) holds only the choices: {"agent":{"power":"ask"},"mcp":{"type_text":"deny"}}.
// A name or a value this server does not know is kept in the file and ignored.

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::ai::tools {

inline std::string permissions_file = "/etc/kvm/ai-tools.json";

// The clients.
enum class Who { agent, mcp };
const char *who_name(Who who);

// What a tool does, for the page's grouping: look at the computer, send keyboard and mouse input, act on its power,
// change its virtual disk, use its text console, change or use the NanoKVM itself.
enum class Group { view, input, power, media, console, device };
const char *group_name(Group group);

// A choice for a tool.
enum class Choice { allow, ask, deny };
const char *choice_name(Choice choice);

struct Info {
	const char *name;
	Group group;
	// What applies unless the administrator chose otherwise. The agent decides by itself what to do next, so what
	// can switch the computer off, change its disk, run commands on it or send text out of the device asks the
	// user first; an MCP client's host tools need the MCP's own host control switch instead.
	Choice agent_default;
	bool mcp_default;
};
// Every tool, in the page's order.
const std::vector<Info> &catalogue();
const Info *find(std::string_view name);

// The administrator's choices by tool name.
struct Permissions {
	std::map<std::string, Choice, std::less<>> agent;
	std::map<std::string, bool, std::less<>> mcp;
	// The file is there and its choices could not be read: nothing is allowed, since a tool the administrator
	// switched off must not come back because the file broke.
	bool unknown = false;
	// Whether who has the tool at all (the agent: allowed or asked for): the choice, else the default; an unknown
	// tool is nobody's.
	bool allows(Who who, std::string_view tool) const;
	// The agent's choice for the tool (deny for an unknown one).
	Choice agent_choice(std::string_view tool) const;
};
// The saved choices; an absent file is none. false with error when the file cannot be read or is not such a file:
// permissions then allow nothing.
bool load(Permissions &permissions, std::string &error);
// The choices now, for one request: a file that cannot be read allows nothing, with the error logged.
Permissions current();
// Changes choices and saves: changes maps a tool to "allow", "deny", for the agent also "ask", or "default" (the
// choice is forgotten). "" or the error; nothing is saved when a name or a value is not known. A file that is not
// a permissions file is replaced by the changes alone, which is how the page repairs it.
std::string change(Who who, const std::map<std::string, std::string> &changes);
// "" when change would take these changes, else its error for the first name or value it would not: for a caller
// that saves two sections and must refuse both when either is wrong.
std::string check(Who who, const std::map<std::string, std::string> &changes);
// Whether the tool is allowed for who now.
bool allowed(Who who, std::string_view tool);

// The catalogue with the choices, as the page reads it:
// {"tools":[{"name":"power","group":"power","agent":"ask","agentDefault":"ask","mcp":"allow","mcpDefault":"allow",
// "available":true}]}, with "damaged":true when the choices could not be read (every tool then shows as off).
// available: the names of the tools this device has now (mcp::available_tools).
std::string json(const Permissions &permissions, const std::vector<std::string> &available);

} // namespace nkos::ai::tools
