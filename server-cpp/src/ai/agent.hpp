#pragma once

// The AI agent: ZeroClaw (/usr/bin/zeroclaw, the optional nanokvm-zeroclaw package) and what the server does for
// it. The server owns the model settings (/etc/nkos/zeroclaw.json: provider/model, API base, key), keeps the chats
// (one directory each under chats_dir: the agent's own data and the server's chat.json), installs and removes the
// package, and runs the agent: one `zeroclaw acp` per open chat, started at the chat's first prompt with a
// config.toml it writes and the key in its environment, spoken to over standard input and output (the Agent Client
// Protocol), stopped when the chat closes or idles. The web page chats through a WebSocket (/api/agent/ws) whose
// messages keep the shape of the earlier gateway relay; the agent calls back over loopback with the internal token
// (X-NanoKVM-Internal-Token) to the server's MCP tools (kvm_screenshot, kvm_actions, kvm_screen_text). Driving the
// computer needs the AI control mode agent.

#include "ai/hid_sink.hpp"
#include "ai/mcp.hpp"
#include "http/router.hpp"
#include "input/control.hpp"

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nkos::ai::agent {

inline std::string binary_path = "/usr/bin/zeroclaw";
inline std::string settings_file = "/etc/nkos/zeroclaw.json";
inline std::string chats_dir = "/var/lib/zeroclaw/chats";
inline std::string internal_token_file = "/etc/nkos/.agent_internal_token";
inline constexpr const char *package_name = "nanokvm-zeroclaw";
inline constexpr const char *internal_token_header = "X-NanoKVM-Internal-Token";
inline constexpr const char *session_header = "X-NanoKVM-Agent-Session";

// Read or created (64 hex characters) at the first use.
bool internal_token(std::string &token, std::string &error);

// One side of a chat: the web page's socket (downstream) or the agent (upstream).
struct Link {
	virtual ~Link() = default;
	// Sends a text message; false when the connection is gone.
	virtual bool send_text(const std::string &data) = 0;
	// The other end asked for pictures as bytes (a page from before that form did not, and reads none).
	virtual bool takes_bytes() const { return false; }
	// Sends a text message and, right after it, the bytes it announces as a binary message. The two are queued as
	// one: no other message of this link comes between them, whichever threads send meanwhile. false when the
	// connection is gone or cannot carry bytes.
	virtual bool send_with_bytes(const std::string & /*text*/, std::string_view /*bytes*/) { return false; }
	// Sends a close frame with code and reason and drops the connection.
	virtual void close(int code, const std::string &reason) = 0;
};

// The platform: devices as the service uses them (the server's in routes.cpp).
struct Platform {
	HidSink *hid = nullptr;
	// One full JPEG of the current screen, even when the stream skips unchanged frames.
	std::function<int(std::uint16_t width, std::uint16_t height, std::uint16_t quality, std::string &jpeg)> read_screenshot;
	// The stream settings: width, height and quality.
	std::function<void(std::uint16_t &width, std::uint16_t &height, std::uint16_t &quality)> screen;
	// A capture lease for a read; claim_fresh says whether the next picture must be dropped. Getting it can take
	// time (the capture warming up, another read holding the one read slot): with `until`, no longer than that.
	// nullptr when cancelled, or when it was not to be had by `until`.
	struct ReadLease {
		virtual ~ReadLease() = default;
		virtual bool claim_fresh() = 0;
	};
	std::function<std::unique_ptr<ReadLease>(const input::control::Cancel &cancel, std::optional<std::chrono::steady_clock::time_point> until)> read_lease;
	// A capture lease for a running task: released by the returned function.
	std::function<std::function<void()>()> task_lease;
	// A timer: fn runs after delay unless the returned cancel was called.
	std::function<std::function<void()>(std::chrono::milliseconds delay, std::function<void()> fn)> after;
	// Releases the keys and buttons of the named devices and waits for the result: "" when written, else what is
	// not confirmed (the writer then still owes the release and sends it before the device's next report).
	std::function<std::string(bool keyboard, bool relative, bool absolute)> release_hid;
	// One turn of the stopped loop's posted functions and timers (stop() waits on the loop thread for work that
	// needs them).
	std::function<void()> serve_loop;
	// The tools' devices (the MCP server's): the agent's tools are those tools.
	mcp::Devices *tools = nullptr;
	// Whether the HDMI capture is on (unset: yes). Off: a screenshot has nothing to read.
	std::function<bool()> capture_enabled;
	// The server's HTTP port, for the MCP URL given to the agent.
	int http_port = 80;
};
Platform &platform();

// --- Routes (http glue in routes.cpp; each runs on the blocking pool) ---

// Loopback, internal token. mcp_run_ticket on the loop thread when the request arrives; its result goes to
// mcp_handler, which may run later: a tool call belongs to the prompt that was running when it arrived.
std::uint64_t mcp_run_ticket(const http::Request &request);
void mcp_handler(http::Request &request, http::Response &response, std::uint64_t ticket);
// Administrators.
void get_model_config(http::Request &request, http::Response &response);
void update_model_config(http::Request &request, http::Response &response);
void list_sessions(http::Request &request, http::Response &response);
void get_session(http::Request &request, http::Response &response);
void delete_session(http::Request &request, http::Response &response);
void get_runtime_status(http::Request &request, http::Response &response);
void release_runtime_session(http::Request &request, http::Response &response);
void install_runtime(http::Request &request, http::Response &response);
// The tools and who may use them (ai/tools.hpp): GET and PUT /api/ai/tools.
void get_tools(http::Request &request, http::Response &response);
void set_tools(http::Request &request, http::Response &response);
void uninstall_runtime(http::Request &request, http::Response &response);

// One connection of the web page to a chat (opaque): every later step names it, so that a connection that is going
// away never acts on the one that replaced it.
struct ChatConn;

// GET /api/agent/ws: whether the chat may open (nullopt), or the refusal (status and JSON body).
struct Refusal {
	int status = 200;
	std::string body;
};
// Checks the mode and the session lock and registers the chat's connection (fast, on the loop thread): nullopt with
// the connection, or the refusal.
std::optional<Refusal> admit_chat(const std::string &requested, std::shared_ptr<ChatConn> &conn);
// Sets up the agent's side of an admitted connection once every earlier agent has finished (the agent itself
// starts at the first prompt). 0, or the close code for the page: code_chat_deleted when the chat was deleted
// meanwhile, 4002 when the agent cannot be set up.
int connect_agent(const std::shared_ptr<ChatConn> &conn);
// The web page's socket of an admitted connection, before connect_agent.
void set_downstream(const std::shared_ptr<ChatConn> &conn, std::shared_ptr<Link> downstream);
// The downstream is up: messages flow both ways from now on.
void attach_downstream(const std::shared_ptr<ChatConn> &conn, std::shared_ptr<Link> downstream);
// A message from the web page.
void downstream_message(const std::shared_ptr<ChatConn> &conn, const std::string &data, bool binary);
// The web page went away (code 1000 when it closed normally).
void downstream_closed(const std::shared_ptr<ChatConn> &conn, int code, const std::string &reason);
// Largest message from the web page (bytes) and its socket's ping interval.
inline constexpr int max_message_bytes = 1 << 20;
inline constexpr int ping_interval_ms = 30000;

// --- For the control mode and MCP ---

std::string preempt_control_leases_for_mcp();
int cancel_active_control_operations();
void publish_control_mode_changed(const input::control::ModeStatus &status, const std::string &source);
// The runtime status as JSON (the control route's "runtime").
std::string runtime_status_json();
// An agent chat holds the input: manual input yields.
bool blocks_manual_input();
// The server stops: no chat is admitted, open chats close, and their agents' cleanup is waited for (bounded).
// On the loop thread, before the loop ends.
void stop();
// Close code of a deleted chat's socket (the page starts a new chat, it does not reconnect).
inline constexpr int code_chat_deleted = 4008;

// --- The agent process (agent_acp.cpp) ---

// The agent of one chat: messages of the web page in (message.send, message.cancel), the relay's messages out
// through on_message (from the agent's threads). The process starts at the first prompt; failures are reported
// as error messages, the chat stays open. It waits up to timeout for every earlier agent to be finished and
// registers this one in the same step; nullptr when one has not finished. on_input_free is called once after
// close(): the chat's calls that send input have returned and what they pressed is released (released) or the
// release could not be confirmed (false: the HID writer still owes it).
std::shared_ptr<Link> open_agent(const std::string &chat_id, std::function<void(const std::string &)> on_message,
                                 std::function<void(bool released)> on_input_free, std::chrono::milliseconds timeout);
// The server stops: no agent registers from now on (open_agent gives nullptr). After it, the agents wait_agents
// sees are all there will be.
void seal_agents();

} // namespace nkos::ai::agent
