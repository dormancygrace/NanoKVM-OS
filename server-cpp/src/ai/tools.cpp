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

std::map<std::string, bool, std::less<>> &of(Permissions &p, Who who) { return who == Who::agent ? p.agent : p.mcp; }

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

// The choices of one client. false with error when what this server knows in the file is not what it writes: a
// section that is not an object, or a tool of the catalogue with anything but a choice. Reading such a file as "no
// choice" would give the tool its default back. A name this server does not know is a later version's and is left.
bool choices(const Value &root, Who who, std::map<std::string, bool, std::less<>> &out, std::string &error)
{
	const Value *section = root.get(who_name(who));
	if (!section) return true;
	if (!section->is_object()) {
		error = permissions_file + ": \"" + who_name(who) + "\" is not an object";
		return false;
	}
	for (const auto &[name, value] : section->obj) {
		if (!find(name)) continue;
		if (value.is_string() && value.str == "allow") out[name] = true;
		else if (value.is_string() && value.str == "deny") out[name] = false;
		else {
			error = permissions_file + ": \"" + who_name(who) + "\" has no valid choice for " + name;
			return false;
		}
	}
	return true;
}

} // namespace

const char *who_name(Who who) { return who == Who::agent ? "agent" : "mcp"; }

const char *group_name(Group group)
{
	switch (group) {
	case Group::view: return "view";
	case Group::input: return "input";
	case Group::power: return "power";
	case Group::media: return "media";
	case Group::console: return "console";
	case Group::device: return "device";
	}
	return "";
}

const std::vector<Info> &catalogue()
{
	static const std::vector<Info> all = {
	    {"screenshot", Group::view, true, true, false},      {"screen_text", Group::view, true, true, false},
	    {"screen_state", Group::view, true, true, false},    {"wait_for_screen", Group::view, true, true, false},
	    {"host_status", Group::view, true, true, false},     {"host_sensors", Group::view, true, true, false},
	    {"type_text", Group::input, true, true, false},
	    {"press_keys", Group::input, true, true, false},     {"click_mouse", Group::input, true, true, false},
	    {"move_mouse", Group::input, true, true, false},     {"drag_mouse", Group::input, true, true, false},
	    {"scroll_mouse", Group::input, true, true, false},   {"press_media_key", Group::input, true, true, false},
	    {"power", Group::power, false, true, true},          {"press_system_key", Group::power, false, true, true},
	    {"wake_on_lan", Group::power, false, true, true},    {"virtual_media", Group::media, false, true, true},
	    {"serial_console", Group::console, false, true, true},
	    {"capture", Group::device, false, true, true},       {"notify_user", Group::device, false, true, false},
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
	const Info *info = find(tool);
	if (!info) return false;
	const auto &chosen = who == Who::agent ? agent : mcp;
	if (auto it = chosen.find(tool); it != chosen.end()) return it->second;
	return who == Who::agent ? info->agent_default : info->mcp_default;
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
	if (!choices(root, Who::agent, permissions.agent, error) || !choices(root, Who::mcp, permissions.mcp, error)) {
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
		if (value != "allow" && value != "deny" && value != "default") return "unknown permission for " + name + ": " + value;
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
	bool damaged = state == Read::damaged || !choices(root, Who::agent, before.agent, error) || !choices(root, Who::mcp, before.mcp, error);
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
	std::string out = "{\"tools\":[";
	bool first = true;
	for (const auto &info : catalogue()) {
		out += std::string(first ? "" : ",") + "{\"name\":" + json::quote(info.name) + ",\"group\":" + json::quote(group_name(info.group)) +
		       ",\"agent\":" + b(permissions.allows(Who::agent, info.name)) + ",\"agentDefault\":" + b(info.agent_default) +
		       ",\"mcp\":" + b(permissions.allows(Who::mcp, info.name)) + ",\"mcpDefault\":" + b(info.mcp_default) + ",\"host\":" + b(info.host) +
		       ",\"available\":" + b(has(info.name)) + "}";
		first = false;
	}
	return out + (permissions.unknown ? "],\"damaged\":true}" : "]}");
}

} // namespace nkos::ai::tools
