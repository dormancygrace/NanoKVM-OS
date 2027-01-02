#pragma once

// The MCP server of the Go server's router/mcp.go and service/mcp: POST /api/mcp speaks MCP (JSON-RPC 2.0 over the
// streamable HTTP transport, stateless, JSON answers) to external AI clients with the API key of /etc/nkos/mcp.json,
// while the AI control mode is mcp. Its tools type, press keys, move, click, drag and scroll the mouse, take
// screenshots, read the screen text and the host's state, and, while the administrator allows host control, press
// the power button, press the host's Power, Sleep and Wake Up keys, change the virtual disk's medium and send
// Wake-on-LAN. Media keys (playback, volume, brightness) need no host control. The answers are those of the Go MCP SDK
// (modelcontextprotocol/go-sdk with google/jsonschema-go) for the protocol versions up to 2025-11-25: the same
// status codes, tool list, argument validation and results. A request that is not a JSON-RPC message, or whose
// params have the wrong type, is refused with the same status and code but in this server's own words.
//
// Version 2026-07-28 has no initialize: each call carries the version and the client's capabilities in
// params._meta, the version also in MCP-Protocol-Version, the method in Mcp-Method and a tool call's tool in
// Mcp-Name. Such calls get server/discover, tools/list, tools/call and subscriptions/listen (acknowledged with no
// notifications: this server sends none), results with resultType and the server in _meta, and the errors and
// HTTP statuses of that version (-32020 header mismatch, -32022 unsupported version, 404 for other methods).
//
// This file is the protocol and the tools on top of Devices; mcp_routes.cpp connects them to the server.

#include "ai/hid_sink.hpp"
#include "ai/json.hpp"
#include "http/router.hpp"
#include "input/control.hpp"
#include "system/computer_log.hpp"

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace nkos::ai::mcp {

// --- /etc/nkos/mcp.json ---

inline std::string config_file = "/etc/nkos/mcp.json";

struct Config {
	std::string api_key;
	bool allow_host_control = false;
	bool allow_plain_http = false;
};
// loadConfig: an absent file is the empty config; error set otherwise.
bool load_config(Config &config, std::string &error);
// updateConfig with ensureAPIKey / regenerateAPIKey / the host control switch.
bool ensure_api_key(Config &config, std::string &error);
bool regenerate_api_key(Config &config, std::string &error);
// setHostControl: saved once the host control operations running are done.
bool set_host_control(bool allowed, Config &config, std::string &error);
bool set_plain_http(bool allowed, Config &config, std::string &error);
// May run on the HTTP loop; performs no file access or config locking.
bool plain_http_routable();

// --- What the tools use ---

struct Snapshot {
	bool ok = false;
	int ret_code = 0;
	std::string message;
	int width = 0, height = 0;
	std::string jpeg;
};

struct ScreenBox {
	double x = 0, y = 0, w = 0, h = 0;
};
struct ScreenTextPiece {
	std::string text;
	double score = 0;
	ScreenBox box;
};
struct ScreenText {
	std::string language;
	int width = 0, height = 0;
	std::string text;
	std::vector<ScreenTextPiece> pieces;
	bool pieces_null = true;  // Go's nil slice (an empty reply has "pieces": [])
};

struct HostState {
	bool power_button = false, reset_button = false, known = false, on = false, disk_activity = false;
	std::string power_error;
	bool capture = false, signal = false;
	bool keys_known = false, caps_lock = false, num_lock = false, scroll_lock = false;
	std::string keyboard_protocol;  // "boot", "report" or "" (unknown)
};

struct Devices {
	HidSink *hid = nullptr;
	// Snapshotter.Capture: quality 0 = default, timeout_ms nullopt = default. error set: the capture failed outright.
	std::function<Snapshot(int quality, std::optional<int> timeout_ms, std::string &error)> capture;
	// ScreenTextReader; available() false leaves screen_text out.
	std::function<bool()> text_available;
	std::function<std::vector<std::string>()> text_languages;
	std::function<bool(const std::string &language, const std::optional<ScreenBox> &area, ScreenText &out, std::string &error)> read_text;
	// HostStatusReader.
	std::function<HostState()> host_status;
	// HostControl: power runs a BMC power action ("On", "ForceOff", ...); an empty one leaves its tool out.
	std::function<std::string(const std::string &action)> power;
	std::function<std::vector<std::string>(std::string &error)> media_images;
	std::function<std::string(bool &cdrom, std::string &error)> media_mounted;
	std::function<std::string(const std::string &name, bool cdrom)> media_mount;
	std::function<std::string(const std::string &mac, const std::string &iface)> wake;
	// Whether the USB profile has the media and system keys now; false or empty leaves their tools out.
	std::function<bool()> keyboard_keys, media_keys;
	// screen_state: what the classifier says the screen shows (normal, bsod, console, blank, firmware) and its
	// score; false with error. available() false or either unset leaves the tool out.
	std::function<bool()> screen_state_available;
	// cancelled: asked while it waits; true gives the answer up (false with error).
	std::function<bool(std::string &cls, double &score, std::string &error, const std::function<bool()> &cancelled)> screen_state;
	// wait_for_screen: a small picture of the screen as it is now, the same size each time, empty while the
	// computer sends no signal. failed with error (the capture is off, the read failed); late when there is none
	// by `until` or cancelled() said to give up: the read may still be going on and its picture is dropped. Unset
	// leaves the tool out. thumb_width x thumb_height: the size of one plane of the picture, for finding a
	// change in a part of it; 0 compares whole pictures only.
	enum class Thumb { ok, failed, late };
	std::function<Thumb(std::vector<unsigned char> &thumb, std::string &error, std::chrono::steady_clock::time_point until,
	                    const std::function<bool()> &cancelled)>
	    screen_thumb;
	int thumb_width = 0, thumb_height = 0;
	// host_sensors: the sensors' status JSON; on false when the feature is off. Unset leaves the tool out.
	std::function<std::string(bool &on)> host_sensors;
	// computer_log: the computer's own log (system/computer_log.hpp), secrets hidden. Unset leaves the tool out.
	std::function<system::computer_log::Reply(const system::computer_log::Question &)> computer_log;
	// capture: switches the HDMI capture on or off, "" or the error. Unset leaves the tool out.
	std::function<std::string(bool on)> set_capture;
	// serial_console: one exchange on the gadget's serial port (system/serial_console.hpp): state "ok", "busy",
	// "unavailable" or "error", the text that came back and what it ends with. available() false or either unset
	// leaves the tool out.
	struct SerialReply {
		std::string state, text, prompt;
		bool truncated = false;
	};
	std::function<bool()> serial_available;
	std::function<SerialReply(const std::string &send, int wait_ms, const std::function<bool()> &cancelled)> serial;
	// notify_user: queues a notification of the assistant's for the user's channels; "" or why it cannot be sent
	// (no channel takes them). Unset leaves the tool out.
	std::function<std::string(const std::string &subject, const std::string &text)> notify;
	// camera_snapshot: one picture of the USB camera (video/camera.hpp snapshot) within timeout_ms; false with error.
	// cancelled: asked while it waits. Unset leaves the tool out.
	struct CameraPicture {
		std::string jpeg;
		int width = 0, height = 0;
	};
	std::function<bool(int quality, int timeout_ms, CameraPicture &out, std::string &error, const std::function<bool()> &cancelled)>
	    camera_snapshot;
};

// --- Who calls the tools ---

// The tools serve two clients: the external MCP clients (serve) and the built-in agent (serve_local), each in its
// own AI control mode, with its own permissions (ai/tools.hpp) and its own way of running an operation.
struct Caller {
	input::control::Mode mode = input::control::Mode::mcp;
	// What a tool answers when the mode is not the caller's.
	std::string disabled = "MCP service is disabled";
	// Whether the caller may use the tool; unset: every tool.
	std::function<bool(const std::string &tool)> allowed;
	// Whether the host control tools also need the MCP's own switch (allowHostControl of mcp.json).
	bool host_switch = true;
	// The tools are listed with schemas a model provider takes as they are: no oneOf, anyOf, allOf or not at the
	// top of a tool's input schema (Anthropic and OpenAI refuse those), the rule said in the description instead.
	// The arguments are still validated against the full schema.
	bool plain_schemas = false;
	// A tool call that passed its checks is about to run: "" to let it, else the refusal the tool answers (the
	// caller may wait here, for its user's confirmation). Unset: it runs.
	std::function<std::string(const std::string &tool, const json::Value &arguments)> admit;
	// The operation of a tool call: it sends input (hid) or only reads. nullptr with error when it cannot start;
	// end is called with it when the call is over. Unset: the AI operation slot (input/control.hpp).
	std::function<std::shared_ptr<input::control::Cancel>(input::control::OperationKind kind, std::string &error)> begin;
	std::function<void(const std::shared_ptr<input::control::Cancel> &operation)> end;
	// A tool call ended: its arguments, whether it succeeded and the picture a screenshot gave (the JPEG's bytes).
	std::function<void(const std::string &tool, const json::Value &arguments, bool ok, const std::string &jpeg)> done;
};

// --- The endpoint ---

struct HttpRequest {
	std::string method, body, host;
	// Request headers by name (case-insensitive lookup by the caller): first value, and all values.
	std::function<std::string(std::string_view)> header;
	std::function<std::vector<std::string>(std::string_view)> header_values;
	bool loopback = false;  // the connection came in on a loopback address
	bool plain_http = false;
	bool body_over_limit = false;
};

struct HttpResponse {
	int status = 200;
	std::string content_type, allow, cache_control, body;
};

// Any /api/mcp: the API key middleware, the cross-origin check and the MCP handler. Blocking (tools wait for the
// computer): never on the loop thread.
HttpResponse serve(const HttpRequest &request, Devices &devices);

// The tools this device has now, whoever may use them: what the Tools page marks as available.
std::vector<std::string> available_tools(const Devices &devices);

// One JSON-RPC message of a caller that is already authenticated (the built-in agent, on loopback): the same
// methods, tools, argument validation and results as serve gives, for that caller. Blocking.
HttpResponse serve_local(const std::string &body, Devices &devices, const Caller &caller);

// The management routes' data (GetMCPConfigRsp).
std::string config_json(const Config &config, const input::control::ModeStatus &status);

// --- The management routes (administrators; blocking: a switch waits for the operations running) ---

// What enabling MCP does to the other AI clients (the agent's leases and chats, the HID state) and
// who hears of the new mode. Each returns "" or its error.
struct Hooks {
	std::function<std::string()> preempt_agent;
	std::function<std::string()> release_hid;
	std::function<void(const input::control::ModeStatus &)> on_control_change;
};
Hooks &hooks();

// GET /api/mcp/config, POST /api/mcp/config, POST /api/mcp/key/regenerate, POST /api/mcp/host-control.
void get_config(http::Request &request, http::Response &response);
void set_config(http::Request &request, http::Response &response);
void regenerate_key(http::Request &request, http::Response &response);
void set_host_control_route(http::Request &request, http::Response &response);
void set_plain_http_route(http::Request &request, http::Response &response);

// The routes of router/mcp.go.
void add_routes(http::Router &router);

} // namespace nkos::ai::mcp
