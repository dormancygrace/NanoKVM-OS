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

// The file as it is, so that what this server does not know survives a change. An absent file is an empty object.
bool read(Value &root, std::string &error)
{
	root = Value::object();
	std::string data;
	int e = read_file(permissions_file, data);
	if (e == ENOENT) return true;
	if (e != 0) {
		error = "open " + permissions_file + ": " + errno_text(e);
		return false;
	}
	Value v;
	if (auto err = json::parse(data, v)) {
		error = permissions_file + ": " + err->message;
		return false;
	}
	if (v.is_null()) return true;
	if (!v.is_object()) {
		error = permissions_file + ": not an object";
		return false;
	}
	root = std::move(v);
	return true;
}

void choices(const Value &root, Who who, std::map<std::string, bool, std::less<>> &out)
{
	const Value *section = root.get(who_name(who));
	if (!section || !section->is_object()) return;
	for (const auto &[name, value] : section->obj) {
		if (!value.is_string() || !find(name)) continue;
		if (value.str == "allow") out[name] = true;
		else if (value.str == "deny") out[name] = false;
	}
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
	    {"screenshot", Group::view, true, true},      {"screen_text", Group::view, true, true},
	    {"screen_state", Group::view, true, true},    {"wait_for_screen", Group::view, true, true},
	    {"host_status", Group::view, true, true},     {"host_sensors", Group::view, true, true},
	    {"type_text", Group::input, true, true},
	    {"press_keys", Group::input, true, true},     {"click_mouse", Group::input, true, true},
	    {"move_mouse", Group::input, true, true},     {"drag_mouse", Group::input, true, true},
	    {"scroll_mouse", Group::input, true, true},   {"press_media_key", Group::input, true, true},
	    {"power", Group::power, false, true},         {"press_system_key", Group::power, false, true},
	    {"wake_on_lan", Group::power, false, true},   {"virtual_media", Group::media, false, true},
	    {"serial_console", Group::console, false, true},
	    {"capture", Group::device, false, true},      {"notify_user", Group::device, false, true},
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
		if (!read(root, error)) return false;
	}
	choices(root, Who::agent, permissions.agent);
	choices(root, Who::mcp, permissions.mcp);
	return true;
}

Permissions current()
{
	Permissions p;
	std::string error;
	if (!load(p, error)) log::error("AI tool permissions: {}; the defaults apply", error);
	return p;
}

std::string change(Who who, const std::map<std::string, std::string> &changes)
{
	for (const auto &[name, value] : changes) {
		if (!find(name)) return "unknown tool: " + name;
		if (value != "allow" && value != "deny" && value != "default") return "unknown permission for " + name + ": " + value;
	}
	std::lock_guard lock(file_mu);
	Value root;
	std::string error;
	if (!read(root, error)) return error;
	Value section = Value::object();
	if (const Value *old = root.get(who_name(who)); old && old->is_object()) section = *old;
	for (const auto &[name, value] : changes) {
		if (value == "default") {
			section.erase(name);
			continue;
		}
		section.set(name, Value::string(value));
	}
	root.set(who_name(who), section);
	return save_file(permissions_file, json::marshal(root) + "\n", ".ai-tools.json.", "AI tool permissions");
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
		       ",\"mcp\":" + b(permissions.allows(Who::mcp, info.name)) + ",\"mcpDefault\":" + b(info.mcp_default) + ",\"available\":" + b(has(info.name)) + "}";
		first = false;
	}
	return out + "]}";
}

} // namespace nkos::ai::tools
