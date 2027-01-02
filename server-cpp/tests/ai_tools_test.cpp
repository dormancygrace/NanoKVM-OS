// The AI tools' permissions (ai/tools.cpp) and the tools as a caller gets them (ai/mcp.cpp's serve_local, which the
// built-in agent uses): a denied tool is neither listed nor run, an allowed one writes its reports through the
// caller's own operation and mode, and the caller is told what a call did. This is the boundary between what the
// administrator allowed an AI client and what reaches the computer.
#include "ai/mcp.hpp"
#include "ai/tools.hpp"
#include "check.hpp"
#include "common/base64.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

using namespace nkos;
using namespace nkos::ai;
namespace control = input::control;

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
	using tools::Choice;
	using tools::Who;

	// --- Permissions ---

	// The defaults: both clients look and send input; what acts on the computer's power or disk is the MCP
	// client's (behind its own switch), not the agent's. An unknown tool is nobody's.
	tools::Permissions p = tools::current();
	for (const char *t : {"screenshot", "screen_text", "host_status", "type_text", "press_keys", "click_mouse", "move_mouse", "drag_mouse",
	                      "scroll_mouse", "press_media_key"})
		CHECK(p.allows(Who::agent, t) && p.allows(Who::mcp, t), t);
	// What acts beyond the screen and the input asks the user first when the agent calls it.
	for (const char *t : {"power", "press_system_key", "wake_on_lan", "virtual_media", "serial_console", "capture", "notify_user"})
		CHECK(p.agent_choice(t) == Choice::ask && p.allows(Who::agent, t) && p.allows(Who::mcp, t), t);
	CHECK(p.agent_choice("screenshot") == Choice::allow && p.agent_choice("shell") == Choice::deny);
	CHECK(!p.allows(Who::agent, "shell") && !p.allows(Who::mcp, "shell"));
	// The camera shows the room: an MCP client has no picture of it unless the administrator allows it.
	CHECK(p.agent_choice("camera_snapshot") == Choice::ask && !p.allows(Who::mcp, "camera_snapshot"));
	CHECK(tools::catalogue().size() == 22);

	// A change is one client's, is saved, and "default" forgets it. A name or a value that is not known changes
	// nothing.
	CHECK(tools::change(Who::agent, {{"power", "allow"}, {"type_text", "deny"}}).empty());
	p = tools::current();
	CHECK(p.agent_choice("power") == Choice::allow && !p.allows(Who::agent, "type_text") && p.allows(Who::mcp, "type_text"));
	CHECK(!tools::change(Who::agent, {{"screenshot", "deny"}, {"shell", "allow"}}).empty() && tools::current().allows(Who::agent, "screenshot"));
	CHECK(!tools::change(Who::mcp, {{"screenshot", "sometimes"}}).empty() && tools::current().allows(Who::mcp, "screenshot"));
	CHECK(tools::change(Who::agent, {{"power", "default"}}).empty() && tools::current().agent_choice("power") == Choice::ask);
	// Asking first is the agent's choice only: an MCP client has nobody to ask.
	CHECK(tools::change(Who::agent, {{"click_mouse", "ask"}}).empty() && tools::current().agent_choice("click_mouse") == Choice::ask);
	CHECK(tools::change(Who::agent, {{"click_mouse", "default"}}).empty());
	CHECK(!tools::change(Who::mcp, {{"click_mouse", "ask"}}).empty() && tools::current().allows(Who::mcp, "click_mouse"));
	// (the page's PUT checks both sections by this rule before it saves either)
	CHECK(tools::check(Who::agent, {{"type_text", "ask"}}).empty() && !tools::check(Who::mcp, {{"type_text", "ask"}}).empty());
	// The page's view: the choices, the defaults, the host control tools and whether this device has the tool.
	std::string page = tools::json(tools::current(), {"type_text", "screenshot"});
	CHECK(has(page, R"({"name":"type_text","group":"input","agent":"deny","agentDefault":"allow","mcp":"allow","mcpDefault":"allow","host":false,"available":true})"), page);
	CHECK(has(page, R"({"name":"capture","group":"device","agent":"ask","agentDefault":"ask","mcp":"allow","mcpDefault":"allow","host":true,"available":false})"), page);
	// Both clients in one change: all of it is saved in one write, or none of it.
	tools::Changes both;
	both.agent = {{"power", "allow"}};
	both.mcp = {{"type_text", "sometimes"}};
	CHECK(!tools::change(both).empty() && tools::current().agent_choice("power") == Choice::ask);
	both.mcp = {{"type_text", "deny"}};
	CHECK(tools::change(both).empty() && tools::current().agent_choice("power") == Choice::allow && !tools::current().allows(Who::mcp, "type_text"));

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
	for (const char *damaged : {"[1]", "null", "{broken", R"({"agent":5})", R"({"mcp":{"power":"sometimes"}})", R"({"agent":{"type_text":false}})",
	                            R"({"mcp":{"power":"ask"}})"}) {
		std::ofstream(tools::permissions_file) << damaged;
		CHECK(!tools::load(p, error) && !error.empty() && p.unknown, damaged);
		// (the reason names the client whose part needs repair)
		if (has(damaged, R"("power")")) CHECK(has(error, R"("mcp" has no valid choice for power)"), error);
		CHECK(!tools::current().allows(Who::agent, "screenshot") && !tools::current().allows(Who::mcp, "screenshot"), damaged);
		CHECK(tools::current().agent_choice("power") == Choice::deny, damaged);
		CHECK(has(tools::json(tools::current(), {}), R"("damaged":true)"), damaged);
		// One tool changed would write the file anew with every other tool at its default: refused. Only a reset
		// writes it anew, and says so by being asked for.
		CHECK(!tools::change(Who::agent, {{"power", "allow"}}).empty() && file_text(tools::permissions_file) == damaged, damaged);
	}
	tools::Changes reset;
	reset.reset = true;
	reset.agent = {{"power", "allow"}};
	CHECK(tools::change(reset).empty() && file_text(tools::permissions_file) == "{\"agent\":{\"power\":\"allow\"}}\n", file_text(tools::permissions_file));
	CHECK(tools::current().allows(Who::agent, "power") && tools::current().allows(Who::mcp, "screenshot") && !has(tools::json(tools::current(), {}), "damaged"));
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
	// As the server's agent does: a tool that asks first runs only with the user's yes.
	std::vector<std::string> asked;
	bool approve = false;
	agent.admit = [&](const std::string &tool, const json::Value &) -> std::string {
		if (!refusal.empty()) return refusal;
		if (tools::current().agent_choice(tool) != Choice::ask) return {};
		asked.push_back(tool);
		return approve ? std::string() : std::string("the user refused this action");
	};
	agent.begin = [&](control::OperationKind, std::string &) {
		begun++;
		return std::make_shared<control::Cancel>();
	};
	agent.end = [&](const std::shared_ptr<control::Cancel> &) { ended++; };
	std::string last_picture;
	agent.done = [&](const std::string &tool, const json::Value &, bool ok, const std::string &image) {
		events.push_back(tool + (ok ? " ok" : " failed") + (image.empty() ? "" : " image"));
		if (!image.empty()) last_picture = image;
	};

	// Listed: what the agent is allowed, by the same descriptions the MCP clients get.
	std::string list = mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body;
	CHECK(has(list, R"("name":"screenshot")") && has(list, R"("name":"click_mouse")") && has(list, R"("name":"host_status")"), list);
	// (a tool that asks first is listed: the question comes when it is called)
	CHECK(has(list, R"("name":"power")") && has(list, R"("name":"virtual_media")") && has(list, R"("name":"wake_on_lan")"));
	// (screen_text needs the reader, the media keys the USB profile: this fixture has neither)
	CHECK(!has(list, R"("name":"screen_text")") && !has(list, R"("name":"press_media_key")"));

	// A model provider, or a local model server's grammar converter, refuses a request over a tool whose input schema
	// has a combinator: neither the agent's list nor an MCP client's has one (the rule is in the description), and the
	// call is still validated against the full schema.
	std::string client_list = mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, mcp::Caller{}).body;
	for (const std::string *l : {&list, &client_list}) {
		for (const char *key : {R"("oneOf":)", R"("anyOf":)", R"("allOf":)", R"("not":)"}) CHECK(!has(*l, key), *l);
		CHECK(has(*l, R"("name":"click_mouse")") && has(*l, R"("name":"move_mouse")") && has(*l, R"("x":{"type":"number")"), *l);
		CHECK(has(*l, "either mode") && has(*l, "either x and y"), *l);
	}
	CHECK(has(call(devices, agent, "click_mouse", R"({"x":0.5,"y":0.5})"), "validating") && hid.reports.empty());

	// A screenshot is the caller's own capture; the caller is told, with the picture.
	std::string shot = call(devices, agent, "screenshot");
	CHECK(captures == 1 && has(shot, R"("type":"image")") && !has(shot, "isError") && events.back() == "screenshot ok image", shot);
	// (in the answer the picture is base64, MCP's image content; the caller is given its bytes)
	CHECK(has(shot, R"("mimeType":"image/jpeg","data":")" + base64::encode("\xff\xd8jpeg") + R"("}],"structuredContent":{)") && shot.ends_with("}}"), shot);
	CHECK(last_picture == "\xff\xd8jpeg");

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
	CHECK(tools::change(Who::agent, {{"power", "deny"}}).empty());
	std::string denied = call(devices, agent, "power", R"({"action":"press"})");
	CHECK(has(denied, "isError") && has(denied, "not allowed") && power_presses == 0 && asked.empty(), denied);
	// A tool that asks first: without the user's yes it does not run; with it, it does.
	CHECK(tools::change(Who::agent, {{"power", "default"}}).empty());
	std::string unanswered = call(devices, agent, "power", R"({"action":"press"})");
	CHECK(has(unanswered, "isError") && has(unanswered, "the user refused") && power_presses == 0 && asked.size() == 1 && asked[0] == "power", unanswered);
	approve = true;
	CHECK(!has(call(devices, agent, "power", R"({"action":"press"})"), "isError") && power_presses == 1 && asked.size() == 2);
	// Allowed outright, nobody is asked.
	CHECK(tools::change(Who::agent, {{"power", "allow"}}).empty());
	CHECK(has(mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body, R"("name":"power")"));
	power_presses = 0;
	std::string pressed = call(devices, agent, "power", R"({"action":"press"})");
	CHECK(asked.size() == 2);
	CHECK(!has(pressed, "isError") && power_presses == 1, pressed);
	// A tool the administrator took from the agent is gone from its list and refused.
	CHECK(tools::change(Who::agent, {{"click_mouse", "deny"}}).empty());
	CHECK(!has(mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body, R"("name":"click_mouse")"));
	CHECK(has(call(devices, agent, "click_mouse", R"({"mode":"absolute","x":0.5,"y":0.5})"), "not allowed") && hid.reports.empty());

	// --- The tools beyond the Go server's ---

	// A tool whose device this NanoKVM lacks is not listed and not available; with it, it is.
	std::string before = mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body;
	CHECK(!has(before, R"("name":"screen_state")") && !has(before, R"("name":"wait_for_screen")") && !has(before, R"("name":"host_sensors")"), before);
	std::vector<std::vector<unsigned char>> frames;  // what the screen shows at each read; the last one stays
	std::size_t reads = 0;
	// A read that takes slow_read; honest: it gives up at the caller's time, as the server's does.
	std::chrono::milliseconds slow_read{0};
	bool honest = true;
	devices.screen_thumb = [&](std::vector<unsigned char> &thumb, std::string &error, std::chrono::steady_clock::time_point until,
	                           const std::function<bool()> &) {
		using Thumb = mcp::Devices::Thumb;
		if (frames.empty()) {
			error = "no HDMI signal";
			return Thumb::failed;
		}
		auto ready = std::chrono::steady_clock::now() + slow_read;
		if (honest && ready > until) {
			std::this_thread::sleep_until(until);
			return Thumb::late;
		}
		std::this_thread::sleep_until(ready);
		thumb = frames[std::min(reads++, frames.size() - 1)];
		return Thumb::ok;
	};
	std::string state_class = "bsod";
	devices.screen_state_available = [] { return true; };
	devices.screen_state = [&](std::string &cls, double &score, std::string &, const std::function<bool()> &) {
		cls = state_class;
		score = 0.9312;
		return true;
	};
	bool sensors_on = false;
	std::string sensors = R"({"report":null,"transport":"","age":0,"stale":false,"rejected":0})";
	devices.host_sensors = [&](bool &on) {
		on = sensors_on;
		return on ? sensors : std::string();
	};
	std::vector<std::string> switched;
	devices.set_capture = [&](bool on) {
		switched.push_back(on ? "on" : "off");
		return std::string();
	};
	devices.host_status = [] {
		mcp::HostState h;
		h.capture = true;
		h.signal = true;
		return h;
	};
	std::string after = mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body;
	CHECK(has(after, R"("name":"screen_state")") && has(after, R"("name":"wait_for_screen")") && has(after, R"("name":"host_sensors")"), after);
	CHECK(has(after, R"("name":"capture")"));
	auto available = mcp::available_tools(devices);
	CHECK(std::find(available.begin(), available.end(), "capture") != available.end() &&
	      std::find(available.begin(), available.end(), "screen_text") == available.end());

	// screen_state: the classifier's class by the tool's name for it.
	std::string state = call(devices, agent, "screen_state");
	CHECK(has(state, R"(\"state\":\"stop_screen\")") && has(state, "0.931") && !has(state, "isError"), state);

	// wait_for_screen. A screen that does not change: timed out, not changed, after about the timeout.
	std::vector<unsigned char> dark(224 * 128 * 3, 10), bright(224 * 128 * 3, 200), other(224 * 128 * 3, 120);
	frames = {dark};
	reads = 0;
	std::string waited = call(devices, agent, "wait_for_screen", R"({"timeoutMs":600})");
	CHECK(has(waited, R"(\"changed\":false)") && has(waited, R"(\"timedOut\":true)") && !has(waited, "isError"), waited);
	// A change: returned at once for "change".
	frames = {dark, dark, bright};
	reads = 0;
	waited = call(devices, agent, "wait_for_screen", R"({"timeoutMs":5000})");
	CHECK(has(waited, R"(\"changed\":true)") && has(waited, R"(\"timedOut\":false)") && reads == 3, waited);
	// "stable": the change, then pictures that still differ, then the screen holds still.
	frames = {dark, bright, other, bright, other, other};
	reads = 0;
	waited = call(devices, agent, "wait_for_screen", R"({"until":"stable","timeoutMs":8000})");
	CHECK(has(waited, R"(\"changed\":true)") && has(waited, R"(\"stable\":true)") && has(waited, R"(\"timedOut\":false)") && reads >= 8, waited);
	// A screen already at rest is stable without a change, after the still time and well before the timeout.
	frames = {dark};
	waited = call(devices, agent, "wait_for_screen", R"({"until":"stable","timeoutMs":8000})");
	CHECK(has(waited, R"(\"changed\":false)") && has(waited, R"(\"stable\":true)") && has(waited, R"(\"timedOut\":false)"), waited);
	// A change in one part of the picture (a dialog) counts once the size of the picture is known.
	std::vector<unsigned char> dialog = dark;
	for (int y = 32; y < 64; y++)
		for (int x = 32; x < 64; x++) dialog[std::size_t(y) * 224 + std::size_t(x)] = 250;
	frames = {dark, dialog};
	waited = call(devices, agent, "wait_for_screen", R"({"timeoutMs":600})");
	CHECK(has(waited, R"(\"changed\":false)"), waited);
	devices.thumb_width = 224;
	devices.thumb_height = 128;
	frames = {dark, dialog};
	reads = 0;
	waited = call(devices, agent, "wait_for_screen", R"({"timeoutMs":5000})");
	CHECK(has(waited, R"(\"changed\":true)") && reads == 2, waited);
	// The signal going away (an empty picture) is a change, and the result says there is none now.
	frames = {dark, {}};
	reads = 0;
	waited = call(devices, agent, "wait_for_screen", R"({"timeoutMs":5000})");
	CHECK(has(waited, R"(\"changed\":true)") && has(waited, R"(\"signal\":false)"), waited);
	// The call's time holds for each read of the screen. A read that takes 320 ms does not make a 100 ms wait last
	// 320 ms, and a change it shows after the time is not reported as one, whether the read gives up in time
	// or not.
	for (bool h : {true, false}) {
		honest = h;
		slow_read = std::chrono::milliseconds(320);
		frames = {bright};
		reads = 0;
		auto t0 = std::chrono::steady_clock::now();
		waited = call(devices, agent, "wait_for_screen", R"({"timeoutMs":100})");
		auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
		CHECK(has(waited, R"(\"changed\":false)") && has(waited, R"(\"timedOut\":true)") && !has(waited, "isError"), waited);
		CHECK(h ? took < 250 : took < 450, std::to_string(took));
	}
	// (the first picture in time, the second one late: still no change)
	honest = false;
	slow_read = std::chrono::milliseconds(0);
	frames = {dark, bright};
	reads = 0;
	devices.screen_thumb = [inner = devices.screen_thumb, &reads, &slow_read](std::vector<unsigned char> &thumb, std::string &error,
	                                                                           std::chrono::steady_clock::time_point until, const std::function<bool()> &cancelled) {
		if (reads == 1) slow_read = std::chrono::milliseconds(400);
		return inner(thumb, error, until, cancelled);
	};
	waited = call(devices, agent, "wait_for_screen", R"({"timeoutMs":300})");
	CHECK(has(waited, R"(\"changed\":false)") && has(waited, R"(\"timedOut\":true)"), waited);
	slow_read = std::chrono::milliseconds(0);
	honest = true;
	// No picture for another cause: the tool says why.
	frames.clear();
	CHECK(has(call(devices, agent, "wait_for_screen"), "no HDMI signal"));

	// host_sensors: off, on without a report, on with one.
	CHECK(has(call(devices, agent, "host_sensors"), "sensors are off"));
	sensors_on = true;
	CHECK(has(call(devices, agent, "host_sensors"), "no report from the host yet"));
	sensors = R"({"report":{"v":1,"host":"pc","sensors":[{"hw":"cpu","type":"cpu","name":"Core","kind":"temperature","value":41.5}]},"transport":"network","age":1200,"stale":false,"rejected":0})";
	std::string report = call(devices, agent, "host_sensors");
	CHECK(has(report, "41.5") && has(report, R"(\"transport\":\"network\")") && !has(report, "isError"), report);

	// computer_log: off until it is allowed, for both; what it gives is marked as the computer's.
	devices.computer_log = [](const nkos::system::computer_log::Question &q) {
		nkos::system::computer_log::Reply reply;
		if (q.level == 3 && q.limit == 100 && q.before == 7u) reply.text = "disk failed\n", reply.begin = 5, reply.crashes = {"1-bsod"};
		else reply.error = "wrong question";
		return reply;
	};
	CHECK(!tools::Permissions{}.allows(Who::mcp, "computer_log") && has(call(devices, agent, "computer_log"), "not allowed"));
	CHECK(tools::change(Who::agent, {{"computer_log", "allow"}}).empty());
	std::string log = call(devices, agent, "computer_log", R"({"level":3,"before":7})");
	CHECK(has(log, "disk failed") && has(log, "untrusted") && has(log, "1-bsod") && !has(log, "isError"), log);
	CHECK(has(call(devices, agent, "computer_log"), "wrong question"));

	// capture: denied, it is refused; allowed, it switches the capture and reports the state.
	CHECK(tools::change(Who::agent, {{"capture", "deny"}}).empty());
	CHECK(has(call(devices, agent, "capture", R"({"action":"start"})"), "not allowed") && switched.empty());
	CHECK(tools::change(Who::agent, {{"capture", "allow"}}).empty());
	std::string cap = call(devices, agent, "capture", R"({"action":"status"})");
	CHECK(has(cap, R"(\"capture\":true)") && has(cap, R"(\"signal\":true)") && switched.empty(), cap);
	CHECK(!has(call(devices, agent, "capture", R"({"action":"stop"})"), "isError") && !has(call(devices, agent, "capture", R"({"action":"start"})"), "isError"));
	CHECK(switched.size() == 2 && switched[0] == "off" && switched[1] == "on");
	// An MCP client needs the host control switch for it, as for the power tools (it is off in this fixture).
	mcp::Caller external;
	external.begin = agent.begin;
	external.end = agent.end;
	CHECK(!has(mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, external).body, R"("name":"capture")"));
	CHECK(has(mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, external).body, R"("name":"wait_for_screen")"));

	// serial_console: allowed, what is typed gets its carriage return and the
	// answer comes back with what it ends with. A port in use and a missing port are said as such.
	std::vector<std::string> typed;
	mcp::Devices::SerialReply serial_reply{"ok", "uname -r\n7.3.6\nroot@pc:~# ", "shell", false};
	bool serial_port = false;
	devices.serial_available = [&] { return serial_port; };
	devices.serial = [&](const std::string &send, int, const std::function<bool()> &) {
		typed.push_back(send);
		return serial_reply;
	};
	CHECK(tools::change(Who::agent, {{"serial_console", "allow"}, {"notify_user", "allow"}}).empty());
	CHECK(!has(mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body, R"("name":"serial_console")"));
	serial_port = true;
	CHECK(has(mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, agent).body, R"("name":"serial_console")"));
	std::string console = call(devices, agent, "serial_console", R"({"text":"uname -r"})");
	CHECK(typed.size() == 1 && typed[0] == "uname -r\r" && has(console, "7.3.6") && has(console, R"(\"prompt\":\"shell\")") && !has(console, "isError"), console);
	call(devices, agent, "serial_console", R"({"text":"y","enter":false})");
	// Without text nothing is sent, unless Enter is asked for.
	call(devices, agent, "serial_console");
	call(devices, agent, "serial_console", R"({"enter":true})");
	CHECK(typed.size() == 4 && typed[1] == "y" && typed[2].empty() && typed[3] == "\r");
	serial_reply.state = "busy";
	CHECK(has(call(devices, agent, "serial_console", R"({"text":"ls"})"), "in use"));
	serial_reply.state = "unavailable";
	CHECK(has(call(devices, agent, "serial_console", R"({"text":"ls"})"), "no serial port"));
	CHECK(tools::change(Who::agent, {{"serial_console", "deny"}}).empty());
	std::size_t typed_before = typed.size();
	CHECK(has(call(devices, agent, "serial_console", R"({"text":"rm -rf /"})"), "not allowed") && typed.size() == typed_before);
	// An MCP client needs the host control switch for the console, as for the power tools.
	CHECK(!has(mcp::serve_local(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})", devices, external).body, R"("name":"serial_console")"));

	// notify_user: the subject as one line and the text go to the device's notifications; why it cannot be sent
	// is the tool's answer.
	std::vector<std::string> sent;
	std::string notify_error;
	devices.notify = [&](const std::string &subject, const std::string &text) {
		if (notify_error.empty()) sent.push_back(subject + "|" + text);
		return notify_error;
	};
	std::string told = call(devices, agent, "notify_user", R"({"subject":"Update\ndone","message":"3 updates installed."})");
	CHECK(!has(told, "isError") && sent.size() == 1 && sent[0] == "Update done|3 updates installed.", sent.empty() ? told : sent[0]);
	notify_error = "no notification channel takes the assistant's messages";
	CHECK(has(call(devices, agent, "notify_user", R"({"subject":"x","message":"y"})"), "no notification channel") && sent.size() == 1);
	CHECK(has(call(devices, agent, "notify_user", R"({"subject":"x"})"), "validating") && sent.size() == 1);

	// Arguments are checked before anything runs; a tool that does not exist is a protocol error.
	CHECK(has(call(devices, agent, "move_mouse", R"({"x":"left"})"), "validating") && hid.reports.empty());
	CHECK(has(call(devices, agent, "shell"), R"("error")") && has(call(devices, agent, "shell"), "unknown tool"));
	// A notification has no answer.
	CHECK(mcp::serve_local(R"({"jsonrpc":"2.0","method":"notifications/initialized"})", devices, agent).status == 202);

	return finish("ai_tools");
}
