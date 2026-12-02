// The AI tools' permissions (ai/tools.cpp) and the tools as a caller gets them (ai/mcp.cpp's serve_local, which the
// built-in agent uses): a denied tool is neither listed nor run, an allowed one writes its reports through the
// caller's own operation and mode, and the caller is told what a call did. This is the boundary between what the
// administrator allowed an AI client and what reaches the computer.
#include "ai/mcp.hpp"
#include "ai/tools.hpp"
#include "check.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace nkos;
using namespace nkos::ai;
namespace control = input::control;

// The US layout's keys are with the keyboard routes (input/keyboard_routes.cpp), which this test does not link;
// type_text is not among the tools it calls.
namespace nkos::input {
bool us_key(char32_t, std::uint8_t &, std::uint8_t &) { return false; }
} // namespace nkos::input

namespace {

// The reports a caller's tools wrote, as "device:hex".
struct Recorder : HidSink {
	std::vector<std::string> reports;
	static const char *name(HidDevice d) { return d == HidDevice::keyboard ? "kbd" : d == HidDevice::relative ? "rel" : d == HidDevice::absolute ? "abs" : "media"; }
	bool write(HidDevice d, const std::vector<std::uint8_t> &report, const std::shared_ptr<control::Cancel> &, std::string &) override
	{
		std::string hex;
		char h[4];
		for (auto b : report) {
			std::snprintf(h, sizeof h, "%02x", b);
			hex += h;
		}
		reports.push_back(std::string(name(d)) + ":" + hex);
		return true;
	}
	HidWrite write_checked(HidDevice d, const std::vector<std::uint8_t> &report, const std::shared_ptr<control::Cancel> &operation,
	                       std::string &error) override
	{
		return write(d, report, operation, error) ? HidWrite::written : HidWrite::failed;
	}
	void post(HidDevice d, std::vector<std::uint8_t> report) override
	{
		std::string error;
		write(d, report, nullptr, error);
	}
};

std::string file_text(const std::string &path)
{
	std::ifstream f(path);
	std::stringstream s;
	s << f.rdbuf();
	return s.str();
}

std::string call(mcp::Devices &devices, const mcp::Caller &caller, const std::string &tool, const std::string &arguments = "{}")
{
	return mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":")" + tool + R"(","arguments":)" + arguments + "}}",
	                        devices, caller)
	    .body;
}

bool has(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	std::string dir = std::string(argv[1]) + "/ai-tools";
	std::filesystem::remove_all(dir);
	std::filesystem::create_directories(dir);
	tools::permissions_file = dir + "/ai-tools.json";
	mcp::config_file = dir + "/mcp.json";
	control::mode_file = dir + "/ai-control.mode";
	using tools::Who;

	// --- Permissions ---

	// The defaults: both clients look and send input; what acts on the computer's power or disk is the MCP
	// client's (behind its own switch), not the agent's. An unknown tool is nobody's.
	tools::Permissions p = tools::current();
	for (const char *t : {"screenshot", "screen_text", "host_status", "type_text", "press_keys", "click_mouse", "move_mouse", "drag_mouse",
	                      "scroll_mouse", "press_media_key"})
		CHECK(p.allows(Who::agent, t) && p.allows(Who::mcp, t), t);
	for (const char *t : {"power", "press_system_key", "wake_on_lan", "virtual_media"}) CHECK(!p.allows(Who::agent, t) && p.allows(Who::mcp, t), t);
	CHECK(!p.allows(Who::agent, "shell") && !p.allows(Who::mcp, "shell"));
	CHECK(tools::catalogue().size() == 14);

	// A change is one client's, is saved, and "default" forgets it. A name or a value that is not known changes
	// nothing.
	CHECK(tools::change(Who::agent, {{"power", "allow"}, {"type_text", "deny"}}).empty());
	p = tools::current();
	CHECK(p.allows(Who::agent, "power") && !p.allows(Who::agent, "type_text") && p.allows(Who::mcp, "type_text"));
	CHECK(!tools::change(Who::agent, {{"screenshot", "deny"}, {"shell", "allow"}}).empty() && tools::current().allows(Who::agent, "screenshot"));
	CHECK(!tools::change(Who::mcp, {{"screenshot", "sometimes"}}).empty() && tools::current().allows(Who::mcp, "screenshot"));
	CHECK(tools::change(Who::agent, {{"power", "default"}}).empty() && !tools::current().allows(Who::agent, "power"));
	CHECK(has(tools::json(tools::current()), R"({"name":"type_text","group":"input","agent":false,"agentDefault":true,"mcp":true,"mcpDefault":true,"host":false})"),
	      tools::json(tools::current()));
	CHECK(has(tools::json(tools::current()), R"("name":"power","group":"power","agent":false,"agentDefault":false,"mcp":true,"mcpDefault":true,"host":true)"));
	// Both clients in one change: all of it is saved in one write, or none of it.
	tools::Changes both;
	both.agent = {{"power", "allow"}};
	both.mcp = {{"type_text", "sometimes"}};
	CHECK(!tools::change(both).empty() && !tools::current().allows(Who::agent, "power"));
	both.mcp = {{"type_text", "deny"}};
	CHECK(tools::change(both).empty() && tools::current().allows(Who::agent, "power") && !tools::current().allows(Who::mcp, "type_text"));

	// What a later version wrote for a tool of its own, or beside the clients, stays through a change and is no
	// permission meanwhile.
	std::ofstream(tools::permissions_file) << R"({"agent":{"shell":"allow","type_text":"deny"},"later":{"x":1}})";
	p = tools::current();
	CHECK(!p.unknown && !p.allows(Who::agent, "type_text") && !p.allows(Who::agent, "shell"));
	CHECK(tools::change(Who::mcp, {{"wake_on_lan", "deny"}}).empty());
	std::string saved = file_text(tools::permissions_file);
	CHECK(has(saved, R"("shell":"allow")") && has(saved, R"("later":{"x":1})") && has(saved, R"("wake_on_lan":"deny")"), saved);
	// A file that cannot be trusted allows nothing: not an object, null, a client's part that is not an object, a
	// known tool with anything but a choice. Reading any of them as "no choice" would give tools their defaults.
	std::string error;
	for (const char *damaged : {"[1]", "null", "{broken", R"({"agent":5})", R"({"mcp":{"power":"sometimes"}})", R"({"agent":{"type_text":false}})"}) {
		std::ofstream(tools::permissions_file) << damaged;
		CHECK(!tools::load(p, error) && !error.empty() && p.unknown, damaged);
		CHECK(!tools::current().allows(Who::agent, "screenshot") && !tools::current().allows(Who::mcp, "screenshot"), damaged);
		CHECK(has(tools::json(tools::current()), R"("damaged":true)"), damaged);
		// One tool changed would write the file anew with every other tool at its default: refused. Only a reset
		// writes it anew, and says so by being asked for.
		CHECK(!tools::change(Who::agent, {{"power", "allow"}}).empty() && file_text(tools::permissions_file) == damaged, damaged);
	}
	tools::Changes reset;
	reset.reset = true;
	reset.agent = {{"power", "allow"}};
	CHECK(tools::change(reset).empty() && file_text(tools::permissions_file) == "{\"agent\":{\"power\":\"allow\"}}\n", file_text(tools::permissions_file));
	CHECK(tools::current().allows(Who::agent, "power") && tools::current().allows(Who::mcp, "screenshot") && !has(tools::json(tools::current()), "damaged"));
	// A reset of a file that reads forgets the choices and keeps what is not this server's.
	std::ofstream(tools::permissions_file) << R"({"agent":{"shell":"allow","type_text":"deny"},"mcp":{"power":"deny"},"later":{"x":1}})";
	reset.agent.clear();
	CHECK(tools::change(reset).empty() && tools::current().allows(Who::agent, "type_text") && tools::current().allows(Who::mcp, "power"));
	saved = file_text(tools::permissions_file);
	CHECK(has(saved, R"("shell":"allow")") && has(saved, R"("later":{"x":1})") && !has(saved, "type_text") && !has(saved, "power"), saved);
	std::filesystem::remove(tools::permissions_file);

	// --- The tools of a caller ---

	Recorder hid;
	mcp::Devices devices;
	devices.hid = &hid;
	int captures = 0, power_presses = 0;
	devices.capture = [&](int, std::optional<int>, std::string &) {
		captures++;
		mcp::Snapshot s;
		s.ok = true;
		s.width = 960;
		s.height = 540;
		s.jpeg = "\xff\xd8jpeg";
		return s;
	};
	devices.power = [&](const std::string &) {
		power_presses++;
		return std::string();
	};

	// The built-in agent: its own mode and operations, its permissions, no MCP host control switch.
	std::vector<std::string> events;
	int begun = 0, ended = 0;
	std::string refusal;
	mcp::Caller agent;
	agent.mode = control::Mode::agent;
	agent.disabled = "the agent does not control the computer now";
	agent.host_switch = false;
	agent.allowed = [](const std::string &tool) { return tools::current().allows(Who::agent, tool); };
	agent.admit = [&](const std::string &) { return refusal; };
	agent.begin = [&](control::OperationKind, std::string &) {
		begun++;
		return std::make_shared<control::Cancel>();
	};
	agent.end = [&](const std::shared_ptr<control::Cancel> &) { ended++; };
	agent.done = [&](const std::string &tool, const json::Value &, bool ok, const std::string &image) {
		events.push_back(tool + (ok ? " ok" : " failed") + (image.empty() ? "" : " image"));
	};

	// Listed: what the agent is allowed, by the same descriptions the MCP clients get.
	std::string list = mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body;
	CHECK(has(list, R"("name":"screenshot")") && has(list, R"("name":"click_mouse")") && has(list, R"("name":"host_status")"), list);
	CHECK(!has(list, R"("name":"power")") && !has(list, R"("name":"virtual_media")") && !has(list, R"("name":"wake_on_lan")"));
	// (screen_text needs the reader, the media keys the USB profile: this fixture has neither)
	CHECK(!has(list, R"("name":"screen_text")") && !has(list, R"("name":"press_media_key")"));

	// A model provider refuses a tool whose input schema has oneOf at its top: the agent's list has none (the rule
	// is in the description), the MCP clients' list is as the Go server wrote it, and the call is validated against
	// the full schema either way.
	agent.plain_schemas = true;
	std::string plain = mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body;
	CHECK(has(list, R"("oneOf")") && !has(plain, R"("oneOf")") && !has(plain, R"("not":)") && has(plain, "either mode"), plain);
	CHECK(has(plain, R"("name":"click_mouse")") && has(plain, R"("x":{"type":"number")"), plain);
	CHECK(has(call(devices, agent, "click_mouse", R"({"x":0.5,"y":0.5})"), "validating") && hid.reports.empty());

	// A screenshot is the caller's own capture; the caller is told, with the picture.
	std::string shot = call(devices, agent, "screenshot");
	CHECK(captures == 1 && has(shot, R"("type":"image")") && !has(shot, "isError") && events.back() == "screenshot ok image", shot);

	// Input needs the caller's mode: off, the tool says so and nothing is written.
	std::ofstream(control::mode_file) << "off\n";
	std::string off = call(devices, agent, "click_mouse", R"({"mode":"absolute","x":0.5,"y":0.5})");
	CHECK(has(off, "isError") && has(off, "the agent does not control the computer now") && hid.reports.empty() && begun == 0, off);
	// In the MCP mode the agent's tools are still not the agent's to use.
	std::ofstream(control::mode_file) << "mcp\n";
	CHECK(has(call(devices, agent, "click_mouse", R"({"mode":"absolute","x":0.5,"y":0.5})"), "isError") && hid.reports.empty());

	// In its mode: one operation of the caller's, the button down and up at the place, the caller told.
	std::ofstream(control::mode_file) << "agent\n";
	std::string click = call(devices, agent, "click_mouse", R"({"mode":"absolute","x":0.5,"y":0.5})");
	CHECK(!has(click, "isError") && begun == 1 && ended == 1 && events.back() == "click_mouse ok", click);
	CHECK(hid.reports.size() == 2 && hid.reports[0] == "abs:01004000400000" && hid.reports[1] == "abs:00004000400000",
	      hid.reports.empty() ? "no reports" : hid.reports[0]);

	// The caller refuses a call (its prompt has ended): the tool answers that, nothing runs.
	hid.reports.clear();
	refusal = "the prompt this call belongs to has ended";
	std::string refused = call(devices, agent, "click_mouse", R"({"mode":"absolute","x":0.5,"y":0.5})");
	CHECK(has(refused, "isError") && has(refused, refusal) && hid.reports.empty() && begun == 1, refused);
	refusal.clear();

	// A tool the agent is denied: answered as not allowed, not run; allowed by the administrator, it runs without
	// the MCP's host control switch (which is off here).
	std::string denied = call(devices, agent, "power", R"({"action":"press"})");
	CHECK(has(denied, "isError") && has(denied, "not allowed") && power_presses == 0, denied);
	CHECK(tools::change(Who::agent, {{"power", "allow"}}).empty());
	CHECK(has(mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body, R"("name":"power")"));
	std::string pressed = call(devices, agent, "power", R"({"action":"press"})");
	CHECK(!has(pressed, "isError") && power_presses == 1, pressed);
	// A tool the administrator took from the agent is gone from its list and refused.
	CHECK(tools::change(Who::agent, {{"click_mouse", "deny"}}).empty());
	CHECK(!has(mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body, R"("name":"click_mouse")"));
	CHECK(has(call(devices, agent, "click_mouse", R"({"mode":"absolute","x":0.5,"y":0.5})"), "not allowed") && hid.reports.empty());

	// Arguments are checked before anything runs; a tool that does not exist is a protocol error.
	CHECK(has(call(devices, agent, "move_mouse", R"({"x":"left"})"), "validating") && hid.reports.empty());
	CHECK(has(call(devices, agent, "shell"), R"("error")") && has(call(devices, agent, "shell"), "unknown tool"));
	// A notification has no answer.
	CHECK(mcp::serve_local(R"({"jsonrpc":"2.0","method":"notifications/initialized"})", devices, agent).status == 202);

	return finish("ai_tools");
}
