#pragma once

// What the agent's files share: the error answers (agent.cpp), the model settings, the agent's configuration and
// the chats (agent_store.cpp).

#include "ai/agent.hpp"
#include "input/control.hpp"
#include "ai/json.hpp"
#include "ai/tools.hpp"
#include "common/time.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nkos::ai::agent {

// --- Errors ---

inline constexpr const char *code_lock_held = "AI_LOCK_HELD";
inline constexpr const char *code_screenshot_failed = "SCREENSHOT_FAILED";
inline constexpr const char *code_screenshot_no_signal = "SCREENSHOT_NO_SIGNAL";
inline constexpr const char *code_invalid_action = "INVALID_ACTION";
inline constexpr const char *code_hid_write_failed = "HID_WRITE_FAILED";
inline constexpr const char *code_invalid_request = "INVALID_REQUEST";
inline constexpr const char *code_runtime_unavailable = "RUNTIME_UNAVAILABLE";
inline constexpr const char *code_session_id_missing = "SESSION_ID_MISSING";
inline constexpr const char *code_session_id_invalid = "SESSION_ID_INVALID";
inline constexpr const char *code_session_not_found = "SESSION_NOT_FOUND";
inline constexpr const char *code_mode_conflict = "AI_MODE_CONFLICT";
inline constexpr const char *code_control_required = "CONTROL_REQUIRED";
inline constexpr const char *code_owned_by_mcp = "CONTROL_OWNED_BY_MCP";
inline constexpr const char *code_transitioning = "CONTROL_TRANSITIONING";

struct Error {
	int status = 200;
	std::string code, message, session_id;
	std::optional<int> index;
};
inline Error make_error(const std::string &code, const std::string &message) { return Error{200, code, message, {}, {}}; }

// {"code":0,"data":...,"msg":"success"} and {"code":"<CODE>","message":...} (data: JSON, "" for none).
void write_success(http::Response &res, const std::string &data_json);
void write_error(http::Response &res, const Error &e, const std::string &data_json = {});

// --- Model settings (/etc/nkos/zeroclaw.json, 0600) ---

struct Settings {
	std::string model;     // provider/model, as the web page names it
	std::string api_base;  // empty: the provider's own
	std::string api_key;
};
// The stored settings; error set when the file exists but cannot be read.
Settings load_settings(std::string &error);
std::string save_settings(const Settings &s);
// Providers that run without a key (local servers).
bool keyless_provider(const std::string &provider);
// What the agent's configuration needs of the settings: ZeroClaw's provider family, the model, its URI. error when
// the model is not provider/model.
struct Provider {
	std::string family, model, uri;
};
std::optional<Provider> provider_of(const Settings &s, std::string &error);
// Whether the settings let the agent run.
bool model_configured(const Settings &s);
// Scheme, host and port of an http(s) URL, lower case, the port filled in; empty for anything else.
std::string url_origin(const std::string &raw);

// --- The agent's files of a chat ---

// A chat id: letters, digits and '-', 8 to 64 characters (the web page's UUIDs).
bool valid_chat_id(const std::string &id);
std::string chat_dir(const std::string &id);
// Writes the chat directory's config.toml (no secrets but the loopback token) and the agent's instructions; the
// environment of the process (the key) comes back in env. "" or the error.
std::string prepare_agent(const std::string &chat_id, const Settings &s, std::vector<std::string> &env);
// Once a chat's agent is gone: removes its config.toml (it holds the loopback token) and the pictures it kept,
// or the whole directory of a deleted chat.
void unprepare_agent(const std::string &chat_id);

// --- Chats (chat.json in the chat directory) ---

struct ChatMessage {
	std::string role;  // user or assistant
	std::string content;
};
struct Chat {
	std::string id, title, acp_session;
	WallClock::time_point created{}, updated{};
	std::vector<ChatMessage> messages;
};
// The chat; nullopt when it has none yet (error set when it cannot be read).
std::optional<Chat> load_chat(const std::string &id, std::string &error);
std::string save_chat(const Chat &c);
// Appends a message (a new chat gets its title from the first user message) and saves.
// What became of the message: nothing to save or a chat that cannot be read (skipped), saved to a chat that was
// there (appended), saved as the first message of a new chat (created), or a new chat that could not be saved
// (failed; error says why, and nothing of the chat is left). A chat that was there and could not be saved stays
// as it was: appended, with a warning in the log.
enum class ChatAppend { skipped, appended, created, failed };
ChatAppend chat_append(const std::string &id, const std::string &role, const std::string &content, std::string *error = nullptr);
// The agent's session id of the chat (ZeroClaw's, for session/load).
void chat_set_acp_session(const std::string &id, const std::string &acp_session);
// What the chat list shows of a chat (its messages are not kept).
struct ChatSummary {
	std::string id, title, preview;
	std::size_t message_count = 0;
	WallClock::time_point created{}, updated{};
};
// Every chat with messages, the newest first.
std::vector<ChatSummary> list_chats(std::string &error);
// Deletes the chat: its id cannot be opened again (until the server restarts, when its directory is gone), its
// directory goes now and again once its agent has exited (unprepare_agent). "" or the error.
std::string remove_chat(const std::string &id);
bool chat_deleted(const std::string &id);
void mark_chat_deleted(const std::string &id);
// What the chats may take of the root file system, where they are kept: the newest count of them, none unused for
// longer than age, and bytes for their directories together (the chat and what ZeroClaw keeps beside it).
struct ChatLimits {
	std::size_t count = 50;
	std::chrono::hours age{30 * 24};
	std::uint64_t bytes = 50ull << 20;
	// Free space of the file system below which no new chat is started.
	std::uint64_t reserve = 16ull << 20;
};
inline ChatLimits chat_limits;
// The chats to remove for the rest to be within the limits, the oldest last used first: what is stored is added
// up, then the chats go from the oldest until the limits hold. The newest chat always stays, and so does one that
// in_use names (a chat with a connection); what they take counts. A directory without a chat (one whose first
// save failed, or the agent's files alone) is no chat of the count.
std::vector<std::string> chats_over_limits(const std::function<bool(const std::string &)> &in_use);
// "" when the file system of the chats has room for another one, or why not.
std::string chat_space_error();
// Removes the chats beyond the limits, never one that has an agent (agent_acp.cpp).
void prune_chats();

// --- Runs (agent_acp.cpp) and their input (agent.cpp) ---

// A tool call admitted for a run (a prompt being answered): it holds the chat's agent until destroyed. What it
// registers is cancelled when its run ends; false when the run has already ended (op is cancelled at once).
struct ToolRun {
	virtual ~ToolRun() = default;
	// An operation that may send keyboard or mouse input: the chat keeps the input until this call has returned.
	virtual bool add_operation(const std::shared_ptr<input::control::Cancel> &op) = 0;
	// The call wrote (or tried to write) a report to the device: the run's end releases that device, and only
	// the devices so named.
	virtual void wrote(HidDevice device) = 0;
	// A tool that asks first: the page shows the call (tool.confirm) and the user answers once, for the rest of
	// this chat's connection, or no. Waits for that answer, the run's end or confirm_wait; false with what the
	// tool then answers the agent. true at once when the user already said yes for this chat.
	virtual bool confirm(const std::string &tool, const json::Value &arguments, std::string &refusal) = 0;
	// An operation that only reads (a screenshot).
	virtual bool add_read(const std::shared_ptr<input::control::Cancel> &op) = 0;
};
// The number of the chat's run that takes tool calls now; 0 when none does. Taken when a tool request arrives
// (cheap, on the loop thread), so that a request that waited in a queue is not given to a later prompt.
std::uint64_t run_ticket(const std::string &chat_id);
// Admits a tool call for the run of that ticket: only while that run still takes calls, taking a step of its step
// limit (past the limit the run is cancelled). nullptr with error otherwise.
std::unique_ptr<ToolRun> admit_tool(const std::string &chat_id, std::uint64_t ticket, std::string &error);
// New model settings: every agent that is not finished stops (its run's tools drained, its process exited) or, if
// it is tearing down, finishes. false when one did not in time.
bool restart_agents();
// Waits until every agent is finished (process exited, no tool call left, files cleaned); false on timeout.
bool wait_agents(std::chrono::milliseconds timeout);
// Releases the keys and buttons of the devices (bits 1 << HidDevice) and waits for the result (agent.cpp): "" when
// the release is written or not needed, else what could not be confirmed.
std::string release_agent_input(unsigned devices);

} // namespace nkos::ai::agent
