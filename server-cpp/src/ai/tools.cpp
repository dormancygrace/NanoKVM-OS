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
	if (v.is_null()) return Read::ok;
	if (!v.is_object()) {
		error = permissions_file + ": not an object";
		return Read::damaged;
	}
	root = std::move(v);
	return Read::ok;
}

void choices(const Value &root, Permissions &out)
{
	for (Who who : {Who::agent, Who::mcp}) {
		const Value *section = root.get(who_name(who));
		if (!section || !section->is_object()) continue;
		for (const auto &[name, value] : section->obj) {
			if (!value.is_string() || !find(name)) continue;
			bool allow = value.str == "allow", deny = value.str == "deny", ask = value.str == "ask";
			if (who == Who::mcp) {
				if (allow || deny) out.mcp[name] = allow;
			} else if (allow || deny || ask) {
				out.agent[name] = allow ? Choice::allow : ask ? Choice::ask : Choice::deny;
			}
		}
	}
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
	}
	return "";
}

const std::vector<Info> &catalogue()
{
	const Choice yes = Choice::allow, ask = Choice::ask;
	static const std::vector<Info> all = {
	    {"screenshot", Group::view, yes, true},      {"screen_text", Group::view, yes, true},
	    {"screen_state", Group::view, yes, true},    {"wait_for_screen", Group::view, yes, true},
	    {"host_status", Group::view, yes, true},     {"host_sensors", Group::view, yes, true},
	    {"type_text", Group::input, yes, true},      {"press_keys", Group::input, yes, true},
	    {"click_mouse", Group::input, yes, true},    {"move_mouse", Group::input, yes, true},
	    {"drag_mouse", Group::input, yes, true},     {"scroll_mouse", Group::input, yes, true},
	    {"press_media_key", Group::input, yes, true},
	    {"power", Group::power, ask, true},          {"press_system_key", Group::power, ask, true},
	    {"wake_on_lan", Group::power, ask, true},    {"virtual_media", Group::media, ask, true},
	    {"serial_console", Group::console, ask, true},
	    {"capture", Group::device, ask, true},       {"notify_user", Group::device, ask, true},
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
	choices(root, permissions);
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

std::string change(Who who, const std::map<std::string, std::string> &changes)
{
	if (auto e = check(who, changes); !e.empty()) return e;
	std::lock_guard lock(file_mu);
	Value root;
	std::string error;
	// A file that is not a permissions file is replaced: nothing in it can be kept.
	if (read(root, error) == Read::unreadable) return error;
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
	auto q = [](const char *text) { return json::quote(text); };
	auto mcp = [](bool allowed) { return allowed ? "allow" : "deny"; };
	std::string out = "{\"tools\":[";
	bool first = true;
	for (const auto &info : catalogue()) {
		out += std::string(first ? "" : ",") + "{\"name\":" + q(info.name) + ",\"group\":" + q(group_name(info.group)) + ",\"agent\":" +
		       q(choice_name(permissions.agent_choice(info.name))) + ",\"agentDefault\":" + q(choice_name(info.agent_default)) + ",\"mcp\":" +
		       q(mcp(permissions.allows(Who::mcp, info.name))) + ",\"mcpDefault\":" + q(mcp(info.mcp_default)) + ",\"available\":" +
		       b(has(info.name)) + "}";
		first = false;
	}
	return out + (permissions.unknown ? "],\"damaged\":true}" : "]}");
}

} // namespace nkos::ai::tools
