#include "ai/tools.hpp"

#include "ai/files.hpp"
#include "ai/json.hpp"
#include "common/log.hpp"

#include <algorithm>
#include <cerrno>
#include <mutex>

namespace nkos::ai::tools {

using json::Value;

namespace {

std::mutex file_mu;  // a change reads, edits and writes the file as one step

enum class Read { ok, unreadable, damaged };

// The file as it is, so that what this server does not know survives a change. An absent file is an empty object.
// damaged: the file is there and is not such a file (root stays an empty object).
Read read(Value &root, std::string &error)
{
	root = Value::object();
	std::string data;
	int e = read_file(permissions_file, data);
	if (e == ENOENT) return Read::ok;
	if (e != 0) {
		error = "open " + permissions_file + ": " + errno_text(e);
		return Read::unreadable;
	}
	Value v;
	if (auto err = json::parse(data, v)) {
		error = permissions_file + ": " + err->message;
		return Read::damaged;
	}
	if (!v.is_object()) {
		error = permissions_file + ": not an object";
		return Read::damaged;
	}
	root = std::move(v);
	return Read::ok;
}

// The choices of both clients. false with error when what this server knows in the file is not what it writes: a
// client's part that is not an object, or a tool of the catalogue with anything but a choice of that client ("ask"
// is the agent's only). Reading such a file as "no choice" would give the tool its default back. A name this
// server does not know is a later version's and is left.
bool choices(const Value &root, Permissions &out, std::string &error)
{
	for (Who who : {Who::agent, Who::mcp}) {
		const Value *section = root.get(who_name(who));
		if (!section) continue;
		if (!section->is_object()) {
			error = permissions_file + ": \"" + who_name(who) + "\" is not an object";
			return false;
		}
		for (const auto &[name, value] : section->obj) {
			if (!find(name)) continue;
			bool allow = value.is_string() && value.str == "allow", deny = value.is_string() && value.str == "deny";
			bool ask = who == Who::agent && value.is_string() && value.str == "ask";
			if (!allow && !deny && !ask) {
				error = permissions_file + ": \"" + who_name(who) + "\" has no valid choice for " + name;
				return false;
			}
			if (who == Who::mcp) out.mcp[name] = allow;
			else out.agent[name] = allow ? Choice::allow : ask ? Choice::ask : Choice::deny;
		}
	}
	return true;
}

} // namespace

const char *who_name(Who who) { return who == Who::agent ? "agent" : "mcp"; }

const char *choice_name(Choice choice) { return choice == Choice::allow ? "allow" : choice == Choice::ask ? "ask" : "deny"; }

const char *group_name(Group group)
{
	switch (group) {
	case Group::view: return "view";
	case Group::input: return "input";
	case Group::power: return "power";
	case Group::media: return "media";
	case Group::console: return "console";
	case Group::device: return "device";
	case Group::camera: return "camera";
	}
	return "";
}

const std::vector<Info> &catalogue()
{
	const Choice yes = Choice::allow, ask = Choice::ask;
	static const std::vector<Info> all = {
	    {"screenshot", Group::view, yes, true, false},      {"screen_text", Group::view, yes, true, false},
	    {"screen_state", Group::view, yes, true, false},    {"wait_for_screen", Group::view, yes, true, false},
	    {"host_status", Group::view, yes, true, false},     {"host_sensors", Group::view, yes, true, false},
	    {"type_text", Group::input, yes, true, false},      {"press_keys", Group::input, yes, true, false},
	    {"click_mouse", Group::input, yes, true, false},    {"move_mouse", Group::input, yes, true, false},
	    {"drag_mouse", Group::input, yes, true, false},     {"scroll_mouse", Group::input, yes, true, false},
	    {"press_media_key", Group::input, yes, true, false},
	    {"power", Group::power, ask, true, true},           {"press_system_key", Group::power, ask, true, true},
	    {"wake_on_lan", Group::power, ask, true, true},     {"virtual_media", Group::media, ask, true, true},
	    {"serial_console", Group::console, ask, true, true},
	    {"capture", Group::device, ask, true, true},        {"notify_user", Group::device, ask, true, false},
	    // The computer's log may hold what a program should not have written there: off for everyone until it is allowed.
	    {"computer_log", Group::view, Choice::deny, false, false},
	    // The camera shows the room, not the computer: off for MCP clients until the administrator allows it.
	    {"camera_snapshot", Group::camera, ask, false, false},
	};
	return all;
}

const Info *find(std::string_view name)
{
	for (const auto &info : catalogue())
		if (name == info.name) return &info;
	return nullptr;
}

bool Permissions::allows(Who who, std::string_view tool) const
{
	if (unknown) return false;
	if (who == Who::agent) return agent_choice(tool) != Choice::deny;
	const Info *info = find(tool);
	if (!info) return false;
	if (auto it = mcp.find(tool); it != mcp.end()) return it->second;
	return info->mcp_default;
}

Choice Permissions::agent_choice(std::string_view tool) const
{
	const Info *info = find(tool);
	if (!info || unknown) return Choice::deny;
	if (auto it = agent.find(tool); it != agent.end()) return it->second;
	return info->agent_default;
}

bool load(Permissions &permissions, std::string &error)
{
	permissions = {};
	Value root;
	{
		std::lock_guard lock(file_mu);
		if (read(root, error) != Read::ok) {
			permissions.unknown = true;
			return false;
		}
	}
	if (!choices(root, permissions, error)) {
		permissions = {};
		permissions.unknown = true;
		return false;
	}
	return true;
}

Permissions current()
{
	Permissions p;
	std::string error;
	if (!load(p, error)) log::error("AI tool permissions: {}; every tool is off until they are saved again", error);
	return p;
}

std::string check(Who who, const std::map<std::string, std::string> &changes)
{
	for (const auto &[name, value] : changes) {
		if (!find(name)) return "unknown tool: " + name;
		bool known = value == "allow" || value == "deny" || value == "default" || (value == "ask" && who == Who::agent);
		if (!known) return "unknown permission for " + name + ": " + value;
	}
	return {};
}

std::string change(const Changes &c)
{
	if (auto e = check(Who::agent, c.agent); !e.empty()) return e;
	if (auto e = check(Who::mcp, c.mcp); !e.empty()) return e;
	std::lock_guard lock(file_mu);
	Value root;
	std::string error;
	Read state = read(root, error);
	if (state == Read::unreadable) return error;
	// Whether what this server knows in the file can be read: a change to one tool of a file that cannot would
	// write the file anew with every other tool at its default.
	Permissions before;
	bool damaged = state == Read::damaged || !choices(root, before, error);
	if (damaged && !c.reset) return "the saved choices cannot be read (" + error + "): restore the defaults first";
	if (damaged) root = Value::object();
	for (Who who : {Who::agent, Who::mcp}) {
		const auto &changes = who == Who::agent ? c.agent : c.mcp;
		Value section = Value::object();
		// (a reset forgets this client's choices; what a later version wrote for a tool of its own stays)
		if (const Value *old = root.get(who_name(who)); old && old->is_object())
			for (const auto &[name, value] : old->obj)
				if (!c.reset || !find(name)) section.set(name, value);
		for (const auto &[name, value] : changes) {
			if (value == "default") section.erase(name);
			else section.set(name, Value::string(value));
		}
		if (!section.obj.empty() || root.get(who_name(who))) root.set(who_name(who), section);
	}
	// One write for both clients: either all of the request is saved or none of it.
	return save_file(permissions_file, json::marshal(root) + "\n", ".ai-tools.json.", "AI tool permissions");
}

std::string change(Who who, const std::map<std::string, std::string> &changes)
{
	Changes c;
	(who == Who::agent ? c.agent : c.mcp) = changes;
	return change(c);
}

bool allowed(Who who, std::string_view tool) { return current().allows(who, tool); }

std::string json(const Permissions &permissions, const std::vector<std::string> &available)
{
	auto has = [&](const char *name) { return std::find(available.begin(), available.end(), name) != available.end(); };
	auto b = [](bool v) { return v ? "true" : "false"; };
	auto q = [](const char *text) { return json::quote(text); };
	auto mcp = [](bool allowed) { return allowed ? "allow" : "deny"; };
	std::string out = "{\"tools\":[";
	bool first = true;
	for (const auto &info : catalogue()) {
		out += std::string(first ? "" : ",") + "{\"name\":" + q(info.name) + ",\"group\":" + q(group_name(info.group)) + ",\"agent\":" +
		       q(choice_name(permissions.agent_choice(info.name))) + ",\"agentDefault\":" + q(choice_name(info.agent_default)) + ",\"mcp\":" +
		       q(mcp(permissions.allows(Who::mcp, info.name))) + ",\"mcpDefault\":" + q(mcp(info.mcp_default)) + ",\"host\":" +
		       b(info.host) + ",\"available\":" + b(has(info.name)) + "}";
		first = false;
	}
	return out + (permissions.unknown ? "],\"damaged\":true}" : "]}");
}

} // namespace nkos::ai::tools
