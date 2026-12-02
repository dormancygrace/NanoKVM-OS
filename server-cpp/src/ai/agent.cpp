// The agent service: the runtime's status, installation and model settings, the session lock, control
// operations, screenshots and HID actions for the agent's MCP tools, the chats and the relay's bookkeeping.

#include "ai/agent_internal.hpp"

#include "ai/files.hpp"
#include "api/request.hpp"
#include "common/base64.hpp"
#include "common/log.hpp"
#include "osupdate/apkpkg.hpp"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cerrno>
#include <cmath>
#include <map>
#include <mutex>
#include <openssl/rand.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace nkos::ai::agent {

using json::Value;
namespace control = input::control;
using Steady = std::chrono::steady_clock;

Platform &platform()
{
	static Platform p;
	return p;
}

void write_success(http::Response &res, const std::string &data_json)
{
	res.json(200, "{\"code\":0,\"data\":" + (data_json.empty() ? std::string("null") : data_json) + ",\"msg\":\"success\"}");
}

void write_error(http::Response &res, const Error &e, const std::string &data_json)
{
	// gin.H: keys in order.
	std::string out = "{\"code\":" + json::quote(e.code);
	if (!data_json.empty()) out += ",\"data\":" + data_json;
	if (e.index) out += ",\"index\":" + std::to_string(*e.index);
	out += ",\"message\":" + json::quote(e.message);
	if (!e.session_id.empty()) out += ",\"session_id\":" + json::quote(e.session_id);
	res.json(e.status ? e.status : 200, out + "}");
}

bool internal_token(std::string &token, std::string &error)
{
	static std::mutex mu;
	static std::string cached;
	std::lock_guard lock(mu);
	if (!cached.empty()) {
		token = cached;
		return true;
	}
	std::string data;
	int e = read_file(internal_token_file, data);
	if (e == 0) {
		std::string t = json::trim_space(data);
		if (!t.empty()) {
			cached = token = t;
			return true;
		}
	} else if (e != ENOENT) {
		error = "open " + internal_token_file + ": " + errno_text(e);
		return false;
	}
	unsigned char raw[32];
	RAND_bytes(raw, sizeof raw);
	static const char hex[] = "0123456789abcdef";
	std::string t;
	for (unsigned char c : raw) {
		t += hex[c >> 4];
		t += hex[c & 15];
	}
	auto slash = internal_token_file.rfind('/');
	std::string dir = internal_token_file.substr(0, slash);
	::mkdir(dir.c_str(), 0755);
	if (auto err = write_file(internal_token_file, t + "\n", 0600); !err.empty()) {
		error = err;
		return false;
	}
	cached = token = t;
	return true;
}


namespace {

constexpr auto lock_duration = std::chrono::minutes(30);
constexpr auto max_control_operation = std::chrono::seconds(35);
constexpr const char *cause_mode_switch = "agent control operation canceled by control mode switch";
constexpr const char *cause_timeout = "agent control operation timed out";

std::string session_header_value(const http::Request &req) { return req.header(session_header); }

// --- Installation state ---

std::mutex install_mu;
bool installing = false;
std::string install_error;

bool installed()
{
	struct stat st{};
	return ::stat(binary_path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

// SessionLock.
std::mutex lock_mu;
std::string lock_owner;
Steady::time_point lock_acquired{}, lock_expires{};

void lock_clear_expired(Steady::time_point now)
{
	if (lock_owner.empty()) return;
	if (lock_expires == Steady::time_point{} || now < lock_expires) return;
	lock_owner.clear();
	lock_acquired = lock_expires = {};
}
std::optional<Error> lock_acquire(const std::string &id, bool &acquired)
{
	acquired = false;
	if (id.empty()) return make_error(code_session_id_invalid, "invalid agent session");
	std::lock_guard lock(lock_mu);
	auto now = Steady::now();
	lock_clear_expired(now);
	if (lock_owner.empty() || lock_owner == id) {
		acquired = lock_owner.empty();
		lock_owner = id;
		if (lock_acquired == Steady::time_point{}) lock_acquired = now;
		lock_expires = now + lock_duration;
		return std::nullopt;
	}
	auto e = make_error(code_lock_held, "another agent session is running");
	e.session_id = lock_owner;
	return e;
}
bool lock_renew(const std::string &id)
{
	if (id.empty()) return false;
	std::lock_guard lock(lock_mu);
	if (lock_owner != id) return false;
	lock_expires = Steady::now() + lock_duration;
	return true;
}
// A chat connection's hold of the lock: a token that a later holder (also a reconnect of the same chat) replaces,
// so that a connection going away releases only its own hold.
std::uint64_t lock_token = 0, lock_counter = 0;
// The connection takes the lock (a new token).
std::optional<Error> lock_claim(const std::string &id, std::uint64_t &token)
{
	std::lock_guard lock(lock_mu);
	auto now = Steady::now();
	lock_clear_expired(now);
	if (!lock_owner.empty() && lock_owner != id) {
		auto e = make_error(code_lock_held, "another agent session is running");
		e.session_id = lock_owner;
		return e;
	}
	lock_owner = id;
	token = lock_token = ++lock_counter;
	lock_acquired = now;
	lock_expires = now + lock_duration;
	return std::nullopt;
}
// The connection keeps its hold: renewed, or taken again when it lapsed while the chat sat idle and nobody else
// took it; false when another connection holds it.
bool lock_keep(const std::string &id, std::uint64_t &token)
{
	std::lock_guard lock(lock_mu);
	auto now = Steady::now();
	lock_clear_expired(now);
	if (lock_owner == id && lock_token == token) {
		lock_expires = now + lock_duration;
		return true;
	}
	if (!lock_owner.empty()) return false;
	lock_owner = id;
	token = lock_token = ++lock_counter;
	lock_acquired = now;
	lock_expires = now + lock_duration;
	return true;
}
bool lock_release(const std::string &id)
{
	std::lock_guard lock(lock_mu);
	if (lock_owner.empty()) return true;
	if (!id.empty() && lock_owner != id) return false;
	lock_owner.clear();
	lock_acquired = lock_expires = {};
	return true;
}
// Releases the lock if this hold is still the current one.
bool lock_release_token(std::uint64_t token)
{
	std::lock_guard lock(lock_mu);
	lock_clear_expired(Steady::now());
	if (lock_owner.empty() || lock_token != token) return false;
	lock_owner.clear();
	lock_acquired = lock_expires = {};
	return true;
}
std::string lock_get_owner()
{
	std::lock_guard lock(lock_mu);
	lock_clear_expired(Steady::now());
	return lock_owner;
}

} // namespace

// A connection of the page to a chat (the relay's session). sessions holds the current one of each chat.
struct ChatConn {
	std::string id;
	std::uint64_t number = 0;     // for its leases' keys
	std::uint64_t lock_token = 0;  // its hold of the session lock (lock_mu)
	std::string state = "created";
	std::shared_ptr<Link> downstream, upstream;
	// How it closed (sessions_mu): for a page socket that attaches after the close.
	int close_code = 0;
	std::string close_reason;
	bool leases_closed = false;  // no capture lease is taken for it any more (lease_mu)
	std::once_flag closed;
};

namespace {

using GatewaySession = ChatConn;
std::mutex sessions_mu;
std::map<std::string, std::shared_ptr<ChatConn>> sessions;
std::uint64_t conn_counter = 0;

std::shared_ptr<ChatConn> session_get(const std::string &id)
{
	std::lock_guard lock(sessions_mu);
	auto it = sessions.find(id);
	return it == sessions.end() ? nullptr : it->second;
}
std::vector<std::shared_ptr<ChatConn>> session_snapshot()
{
	std::lock_guard lock(sessions_mu);
	std::vector<std::shared_ptr<ChatConn>> out;
	for (auto &[k, v] : sessions) out.push_back(v);
	return out;
}
void session_set_state(const std::shared_ptr<ChatConn> &c, const std::string &state)
{
	std::lock_guard lock(sessions_mu);
	c->state = state;
}
// Removes the connection from sessions if it is still the chat's current one.
void session_remove(const std::shared_ptr<ChatConn> &c)
{
	std::lock_guard lock(sessions_mu);
	if (auto it = sessions.find(c->id); it != sessions.end() && it->second == c) sessions.erase(it);
}
// Renews the connection's hold of the lock, only while it is the chat's registered connection and not closing: a
// message that was queued before a close must not take the lock again for a connection whose close has already
// given it up. One step with close_session's change of the state (sessions_mu), so a close that follows releases
// the token this leaves.
bool lock_keep_conn(const std::shared_ptr<ChatConn> &c)
{
	std::lock_guard lock(sessions_mu);
	auto it = sessions.find(c->id);
	if (it == sessions.end() || it->second != c || c->state == "closing" || c->state == "closed") return false;
	return lock_keep(c->id, c->lock_token);
}

// Control operations in flight (keyboard and mouse input).
std::mutex ops_mu;
std::uint64_t next_op = 0;
std::map<std::uint64_t, std::shared_ptr<control::Cancel>> ops;

struct Operation {
	std::shared_ptr<control::Cancel> cancel;
	std::uint64_t id = 0;
	~Operation()
	{
		if (!cancel) return;
		cancel->cancel("context canceled");
		std::lock_guard lock(ops_mu);
		ops.erase(id);
	}
};
std::unique_ptr<Operation> begin_operation(bool timed)
{
	auto op = std::make_unique<Operation>();
	op->cancel = timed ? std::make_shared<control::Cancel>(Steady::now() + max_control_operation, cause_timeout) : std::make_shared<control::Cancel>();
	std::lock_guard lock(ops_mu);
	op->id = ++next_op;
	ops[op->id] = op->cancel;
	return op;
}

// Serializes a chat's admission with its deletion; set when the service stops.
std::mutex admit_mu;
bool stopping = false;

std::optional<Error> control_operation_error(const control::Cancel &c)
{
	std::string cause = c.cause();
	if (cause.empty()) return std::nullopt;
	if (cause == cause_mode_switch) return make_error(code_mode_conflict, "agent control operation canceled because the control mode is switching");
	if (cause == cause_timeout) return make_error(code_invalid_action, "agent control operation exceeded the 35 second limit");
	return make_error(code_invalid_action, "agent control operation was canceled");
}
std::optional<Error> wait_operation(const control::Cancel &c, std::chrono::milliseconds delay)
{
	if (auto e = control_operation_error(c)) return e;
	if (delay.count() <= 0) return std::nullopt;
	if (!c.sleep(delay)) return control_operation_error(c);
	return std::nullopt;
}

// Capture leases of running tasks.
std::mutex lease_mu;
std::map<std::string, std::function<void()>> leases;
std::map<std::string, std::function<void()>> lease_timers;


Error control_write_error(control::Mode expected)
{
	std::string error;
	auto status = control::mode_status(&error);
	if (!error.empty()) return make_error(code_runtime_unavailable, error);
	std::string message = "the agent does not own device control", code = code_control_required;
	if (status.transitioning) {
		code = code_transitioning;
		message = "device control is switching";
	} else if (expected == control::Mode::agent) {
		if (status.mode == control::Mode::mcp) {
			code = code_owned_by_mcp;
			message = "external MCP owns device control";
		} else if (status.mode == control::Mode::off) {
			code = code_control_required;
			message = "agent device control is not enabled";
		} else {
			code = code_mode_conflict;
		}
	}
	return make_error(code, message);
}

std::unique_ptr<control::Hold> acquire_control(Error &err)
{
	std::string error;
	auto hold = control::acquire_write(control::Mode::agent, error);
	if (!hold) err = control_write_error(control::Mode::agent);
	return hold;
}

void release_capture_lease(const std::string &key)
{
	std::function<void()> release, timer;
	{
		std::lock_guard lock(lease_mu);
		if (auto it = leases.find(key); it != leases.end()) {
			release = it->second;
			leases.erase(it);
		}
		if (auto it = lease_timers.find(key); it != lease_timers.end()) {
			timer = it->second;
			lease_timers.erase(it);
		}
	}
	if (timer) timer();
	if (release) release();
}

std::string lease_prefix(const ChatConn &c) { return "task:" + std::to_string(c.number) + ":"; }

void release_session_leases(const ChatConn &c);
// The connection closes: a lease being taken for it now is given back when it arrives (update_task_lease).
void close_session_leases(ChatConn &c)
{
	{
		std::lock_guard lock(lease_mu);
		c.leases_closed = true;
	}
	release_session_leases(c);
}

void release_session_leases(const ChatConn &c)
{
	std::string prefix = lease_prefix(c);
	std::vector<std::string> keys;
	{
		std::lock_guard lock(lease_mu);
		for (const auto &[k, v] : leases)
			if (k.rfind(prefix, 0) == 0) keys.push_back(k);
	}
	for (const auto &k : keys) release_capture_lease(k);
}

// The connection gives up the session lock, if its hold is still the current one. The agent has released the
// keys and buttons its run pressed before this is called (open_agent's on_input_free), so nothing is reset here:
// from now on the input may be another chat's or the manual operator's.
void release_gateway_session(const std::shared_ptr<ChatConn> &c)
{
	std::uint64_t token;
	{
		std::lock_guard lock(sessions_mu);
		token = c->lock_token;
	}
	lock_release_token(token);
}

void close_session(const std::shared_ptr<GatewaySession> &session, int code, const std::string &reason)
{
	if (!session) return;
	std::call_once(session->closed, [&] {
		std::shared_ptr<Link> up, down;
		{
			// One step against set_downstream, attach_downstream and connect_agent: what they add after it is
			// closed by them.
			std::lock_guard lock(sessions_mu);
			session->state = "closing";
			session->close_code = code;
			session->close_reason = reason;
			up = session->upstream;
			down = session->downstream;
		}
		close_session_leases(*session);
		// With an agent, the lock is given up when the agent has ended its run's tool calls and released its
		// input (at once when it has neither).
		if (up) up->close(1000, "relay closing");
		else release_gateway_session(session);
		if (down) down->close(code, reason);
		session_set_state(session, "closed");
		session_remove(session);
	});
}


// --- Screenshots and actions ---

void fit_within(std::uint16_t sw, std::uint16_t sh, std::uint16_t mw, std::uint16_t mh, std::uint16_t &w, std::uint16_t &h)
{
	w = sw;
	h = sh;
	if (sw == 0 || sh == 0 || (mw == 0 && mh == 0)) return;
	int width = sw, height = sh, lw = width, lh = height;
	if (mw > 0 && lw > mw) {
		lw = mw;
		lh = height * lw / width;
	}
	if (mh > 0 && lh > mh) {
		lh = mh;
		lw = width * lh / height;
	}
	if (lw <= 0) lw = 1;
	if (lh <= 0) lh = 1;
	w = static_cast<std::uint16_t>(lw);
	h = static_cast<std::uint16_t>(lh);
}

// How long a screenshot reads for a picture when the call does not say (timeoutMs), and the longest it may ask for.
// The MCP server's screenshot has the same two numbers (ai/capture.cpp).
constexpr auto capture_wait = std::chrono::milliseconds(3000);
constexpr auto capture_wait_max = std::chrono::milliseconds(30000);

struct ScreenshotQuery {
	std::string format;
	std::uint16_t width = 0, height = 0, quality = 0;
};

struct Meta {
	std::uint16_t source_width = 0, source_height = 0, capture_width = 0, capture_height = 0;
};

std::optional<Error> capture_screenshot(const control::Cancel &cancel, const ScreenshotQuery &q, std::chrono::milliseconds wait, std::string &data,
                                        Meta &meta)
{
	std::uint16_t sw = 0, sh = 0, quality = 0;
	if (platform().screen) platform().screen(sw, sh, quality);
	std::uint16_t width = sw, height = sh;
	if (q.format == "base64") {
		fit_within(sw, sh, 960, 540, width, height);
		if (quality == 0 || quality > 60) quality = 60;
	}
	if (q.width > 0 && q.height > 0) {
		width = q.width;
		height = q.height;
	} else if (q.width > 0) {
		fit_within(width, height, q.width, 0, width, height);
	} else if (q.height > 0) {
		fit_within(width, height, 0, q.height, width, height);
	}
	if (q.quality > 0) quality = q.quality;
	// The call's time starts here, before the lease: getting it can take a second (the capture warming up) or
	// as long as another read holds the read slot. The reads are bounded by time, not by their number: a read
	// waits for the device thread and for the frame, and the one read slot is held meanwhile. No read starts after
	// the deadline, the first included; one in flight ends normally. A wait of zero is one read, however long the
	// lease takes.
	auto deadline = Steady::now() + wait;
	auto canceled = [] { return make_error(code_screenshot_failed, "screenshot capture canceled"); };
	auto late = [&] {
		log::warn("agent screenshot: the capture was not ready in {} ms", wait.count());
		return make_error(code_screenshot_no_signal, "the capture was not ready in time: no picture");
	};
	std::unique_ptr<Platform::ReadLease> lease;
	if (platform().read_lease) {
		lease = platform().read_lease(cancel, wait.count() > 0 ? std::optional(deadline) : std::nullopt);
		if (!lease) return cancel.cancelled() ? canceled() : late();
		if (wait.count() > 0 && Steady::now() >= deadline) return late();
	}
	bool claim = lease != nullptr;
	int result = 0;
	for (int attempt = 1;; attempt++) {
		if (cancel.cancelled()) return canceled();
		// The clock is read right before each further read: a pause may end late.
		if (attempt > 1 && Steady::now() >= deadline) {
			log::warn("agent screenshot: no picture in {} ms (the capture gave {} at read {})", wait.count(), result, attempt - 1);
			return make_error(code_screenshot_no_signal, "no HDMI signal or frame unavailable");
		}
		std::string jpeg;
		result = platform().read_mjpeg ? platform().read_mjpeg(width, height, quality, jpeg) : -1;
		// Cancelled while the read waited (the prompt was stopped): its picture is not used.
		if (cancel.cancelled()) return canceled();
		if (result == -8) return make_error(code_screenshot_failed, "MJPEG is unavailable while the HDMI input is 3840x2160: use H.264 or H.265");
		// No picture yet: unchanged (5), the sink or the capture busy (-3, -4, -5), or none acquired (-1). The last
		// is what the first read gets after the capture was parked for want of viewers (after a server start, or
		// some time after the last viewer or read): the capture comes back with this read and has a frame within
		// a few hundred milliseconds. Tried again until the deadline, as the MCP server's screenshot does.
		bool again = result == 5 || result == -1 || result == -3 || result == -4 || result == -5;
		if (!again && (result < 0 || jpeg.empty())) {
			log::warn("agent screenshot: the capture failed with {} ({} bytes) at read {}", result, jpeg.size(), attempt);
			return make_error(code_screenshot_failed, "failed to capture screenshot");
		}
		if (!again && claim && lease->claim_fresh()) {
			// The picture from before the capture came on: the next one is taken.
			claim = false;
			again = true;
			result = 0;
		}
		if (!again) {
			data = std::move(jpeg);
			meta.source_width = sw;
			meta.source_height = sh;
			meta.capture_width = width;
			meta.capture_height = height;
			return std::nullopt;
		}
		// The pause before the next read, cut to what is left; the top of the loop decides whether one starts.
		auto left = deadline - Steady::now();
		auto pause = result == 0 ? Steady::duration::zero() : Steady::duration(std::chrono::milliseconds(100));
		if (pause > left) pause = left;
		if (pause.count() > 0 && !cancel.sleep(pause)) return canceled();
	}
}

// A gateway message (picoGatewayMessage): payload members sorted.
std::string gateway_message(const std::string &type, const std::string &id, const std::string &session_id, long long timestamp, Value payload)
{
	std::string out = "{\"type\":" + json::quote(type);
	if (!id.empty()) out += ",\"id\":" + json::quote(id);
	if (!session_id.empty()) out += ",\"session_id\":" + json::quote(session_id);
	if (timestamp) out += ",\"timestamp\":" + std::to_string(timestamp);
	if (payload.is_object() && !payload.obj.empty()) {
		json::sort_keys(payload);
		out += ",\"payload\":" + json::marshal(payload);
	}
	return out + "}";
}

long long now_ms()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(WallClock::now().time_since_epoch()).count();
}

std::string new_uuid()
{
	unsigned char b[16];
	RAND_bytes(b, sizeof b);
	b[6] = (b[6] & 0x0f) | 0x40;
	b[8] = (b[8] & 0x3f) | 0x80;
	char out[37];
	std::snprintf(out, sizeof out, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", b[0], b[1], b[2], b[3], b[4],
	              b[5], b[6], b[7], b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
	return out;
}

// requireActiveGatewaySession.
std::shared_ptr<GatewaySession> active_session(const http::Request &req, std::string &session_id, std::optional<Error> &err)
{
	session_id = json::trim_space(session_header_value(req));
	if (session_id.empty()) session_id = json::trim_space(lock_get_owner());
	if (session_id.empty()) {
		err = make_error(code_session_id_missing, std::string("missing ") + session_header);
		return nullptr;
	}
	auto session = session_get(session_id);
	if (!session) {
		err = make_error(code_runtime_unavailable, "agent session is not connected");
		err->session_id = session_id;
		return nullptr;
	}
	std::string state;
	std::shared_ptr<Link> up;
	{
		std::lock_guard lock(sessions_mu);
		state = session->state;
		up = session->upstream;
	}
	if (state != "active" || !up) {
		err = make_error(code_runtime_unavailable, "agent session is not active");
		err->session_id = session_id;
		return nullptr;
	}
	return session;
}

} // namespace

namespace {

// The runtime status the web page shows.
std::string status_json()
{
	auto b = [](bool v) { return v ? "true" : "false"; };
	std::string error;
	Settings settings = load_settings(error);
	bool is_installed = installed(), configured = error.empty() && model_configured(settings);
	bool busy;
	std::string last_error;
	{
		std::lock_guard lock(install_mu);
		busy = installing;
		last_error = install_error;
	}
	if (!error.empty() && last_error.empty()) last_error = error;
	std::string status = busy ? "installing" : !is_installed ? "not_installed" : !configured ? "model_not_configured" : "ready";
	bool ready = status == "ready";
	std::string merr;
	auto mode = control::mode_status(&merr);
	bool usable = ready && merr.empty() && mode.mode != control::Mode::mcp && !mode.transitioning;
	bool can = merr.empty() && mode.mode == control::Mode::agent && !mode.transitioning;
	std::string out = std::string("{\"ready\":") + b(ready) + ",\"installed\":" + b(is_installed) + ",\"installing\":" + b(busy);
	out += std::string(",\"model_configured\":") + b(configured);
	if (configured) out += ",\"model_name\":" + json::quote(json::trim_space(settings.model));
	out += ",\"status\":" + json::quote(status);
	if (!last_error.empty()) out += ",\"last_error\":" + json::quote(last_error);
	out += ",\"checked_at\":\"" + rfc3339nano(WallClock::now()) + "\"";
	if (auto owner = lock_get_owner(); !owner.empty()) out += ",\"current_session\":" + json::quote(owner);
	out += ",\"control_mode\":" + json::quote(merr.empty() ? control::mode_name(mode.mode) : "off");
	if (mode.transitioning) out += ",\"transitioning\":true";
	out += ",\"control\":{\"mode\":" + json::quote(control::mode_name(mode.mode)) + ",\"transitioning\":" + b(mode.transitioning) +
	       ",\"can_control\":" + b(can);
	if (!mode.last_error.empty()) out += ",\"last_error\":" + json::quote(mode.last_error);
	out += ",\"changed_at\":\"" + rfc3339nano(mode.changed_at) + "\"}";
	out += std::string(",\"capabilities\":{\"chat\":") + b(usable) + ",\"read_only_tools\":" + b(usable) + ",\"device_write\":" + b(can) + "}}";
	return out;
}

void close_all_sessions(int code, const std::string &reason)
{
	for (auto &s : session_snapshot()) close_session(s, code, reason);
}

} // namespace

// --- Exported service functions ---

bool blocks_manual_input() { return !lock_get_owner().empty(); }

std::string runtime_status_json() { return status_json(); }

int cancel_active_control_operations()
{
	std::vector<std::shared_ptr<control::Cancel>> list;
	{
		std::lock_guard lock(ops_mu);
		for (auto &[id, c] : ops) list.push_back(c);
	}
	for (auto &c : list) c->cancel(cause_mode_switch);
	log::info("agent control operations canceled for control mode switch: {}", list.size());
	return static_cast<int>(list.size());
}

std::string preempt_control_leases_for_mcp()
{
	cancel_active_control_operations();
	close_all_sessions(4006, "external MCP enabled");
	lock_release("");
	return {};
}

void publish_control_mode_changed(const control::ModeStatus &status, const std::string &source)
{
	Value payload = Value::object();
	payload.set("mode", Value::string(control::mode_name(status.mode)));
	payload.set("transitioning", Value::boolean(status.transitioning));
	payload.set("can_control", Value::boolean(status.mode == control::Mode::agent && !status.transitioning));
	if (!status.last_error.empty()) payload.set("last_error", Value::string(status.last_error));
	if (status.changed_at != WallClock::time_point{}) payload.set("changed_at", Value::string(rfc3339nano(status.changed_at)));
	if (!source.empty()) payload.set("source", Value::string(source));
	std::string message = gateway_message("control.mode_changed", {}, {}, now_ms(), payload);
	for (auto &s : session_snapshot()) {
		std::shared_ptr<Link> down;
		std::string state;
		{
			std::lock_guard lock(sessions_mu);
			down = s->downstream;
			state = s->state;
		}
		if (state == "active" && down) down->send_text(message);
	}
}

std::string release_agent_input(unsigned devices)
{
	// (another mode: the switch away from the agent released everything itself)
	if (!devices || control::mode_status().mode != control::Mode::agent || !platform().release_hid) return {};
	auto has = [&](HidDevice d) { return (devices & (1u << static_cast<int>(d))) != 0; };
	std::string e = platform().release_hid(has(HidDevice::keyboard), has(HidDevice::relative), has(HidDevice::absolute));
	if (!e.empty()) log::error("the agent's keys and buttons may not be released: {}", e);
	return e;
}

void stop()
{
	{
		std::lock_guard lock(admit_mu);
		stopping = true;
	}
	// Closing cancels the runs' tool calls. A call still in flight may wait for the loop (a screenshot's capture
	// lease and its picture, a screen read), and this is the loop thread after its last turn: the loop's posted
	// functions and timers are served here until every agent is finished (no call left, process gone, files
	// cleaned).
	close_all_sessions(1001, "server stopping");
	// A connection admitted before this and still setting up finds itself closed; its agent either registered
	// before the seal, and is then waited for below, or does not register at all.
	seal_agents();
	auto deadline = Steady::now() + std::chrono::seconds(12);
	while (!wait_agents(std::chrono::milliseconds(10))) {
		if (platform().serve_loop) platform().serve_loop();
		if (Steady::now() < deadline) continue;
		log::warn("agent: chats did not finish their cleanup before the server stopped");
		break;
	}
}

// --- Route handlers ---

void get_runtime_status(http::Request &, http::Response &res) { write_success(res, status_json()); }

void release_runtime_session(http::Request &req, http::Response &res)
{
	std::string id = json::trim_space(session_header_value(req));
	if (id.empty()) return write_error(res, make_error(code_session_id_missing, std::string("missing ") + session_header));
	if (auto s = session_get(id)) close_session(s, 1000, "session released");
	write_success(res, "{\"current_session\":" + json::quote(lock_get_owner()) + ",\"released\":true}");
}

void get_model_config(http::Request &, http::Response &res)
{
	std::string error;
	Settings s = load_settings(error);
	if (!error.empty()) return write_error(res, make_error(code_runtime_unavailable, error));
	write_success(res, "{\"model\":" + json::quote(s.model) + ",\"api_base\":" + json::quote(s.api_base) +
	                       ",\"key_set\":" + (json::trim_space(s.api_key).empty() ? "false" : "true") + "}");
}

void update_model_config(http::Request &req, http::Response &res)
{
	Value body;
	bool ok = !json::parse(req.body, body) && body.is_object();
	std::string model, base, key;
	if (ok)
		for (const auto &[k, x] : body.obj) {
			std::string n = json::to_lower(k);
			std::string *target = n == "model" ? &model : n == "api_base" ? &base : n == "api_key" ? &key : nullptr;
			if (!target || x.is_null()) continue;
			if (!x.is_string()) ok = false;
			else *target = json::trim_space(x.str);
		}
	if (!ok) return write_error(res, make_error(code_invalid_request, "invalid model config payload"));
	std::string error;
	Settings stored = load_settings(error);
	if (!error.empty()) return write_error(res, make_error(code_runtime_unavailable, error));
	Settings next{model, base, key};
	// An empty key keeps the stored one, but only for the server it was saved for.
	if (key.empty() && !json::trim_space(stored.api_key).empty()) {
		if (url_origin(base) == url_origin(stored.api_base) &&
		    json::to_lower(model.substr(0, model.find('/'))) == json::to_lower(stored.model.substr(0, stored.model.find('/'))))
			next.api_key = stored.api_key;
	}
	if (!provider_of(next, error)) return write_error(res, make_error(code_invalid_request, error));
	if (next.api_key.empty() && !keyless_provider(model.substr(0, model.find('/'))))
		return write_error(res, make_error(code_invalid_request, "the API key is required for this provider"));
	if (auto e = save_settings(next); !e.empty()) return write_error(res, make_error(code_runtime_unavailable, e));
	// Every agent not finished stops now with its input, also one whose chat is closing; the next prompt starts
	// them with the new settings. Success only when the old settings are no longer in use.
	if (!restart_agents())
		return write_error(res, make_error(code_runtime_unavailable, "the settings are saved, but a running agent did not stop: close its chat"));
	write_success(res, "{\"model_name\":" + json::quote(model) + ",\"key_set\":" + (json::trim_space(next.api_key).empty() ? "false" : "true") +
	                       ",\"status\":" + status_json() + "}");
}

void list_sessions(http::Request &req, http::Response &res)
{
	auto number = [&](const char *name, long fallback) {
		std::string v = req.query_value(name);
		if (v.empty()) return fallback;
		char *end = nullptr;
		long n = std::strtol(v.c_str(), &end, 10);
		return *end || n < 0 ? fallback : n;
	};
	long offset = number("offset", 0), limit = std::min(number("limit", 20), 200L);
	std::string error;
	auto chats = list_chats(error);
	if (!error.empty()) return write_error(res, make_error(code_runtime_unavailable, error));
	std::string out = "[";
	for (long i = offset; i < static_cast<long>(chats.size()) && i < offset + limit; i++) {
		const ChatSummary &c = chats[static_cast<std::size_t>(i)];
		if (out.size() > 1) out += ",";
		out += "{\"id\":" + json::quote(c.id) + ",\"title\":" + json::quote(c.title.empty() ? c.id : c.title) + ",\"preview\":" + json::quote(c.preview) +
		       ",\"message_count\":" + std::to_string(c.message_count) + ",\"created\":\"" + rfc3339nano(c.created) + "\",\"updated\":\"" +
		       rfc3339nano(c.updated) + "\"}";
	}
	write_success(res, out + "]");
}

void get_session(http::Request &req, http::Response &res)
{
	std::string id = req.param("id"), error;
	if (!valid_chat_id(id)) return write_error(res, make_error(code_session_id_invalid, "invalid session id"));
	auto c = load_chat(id, error);
	if (!error.empty()) return write_error(res, make_error(code_runtime_unavailable, error));
	if (!c || chat_deleted(id)) return write_error(res, Error{404, code_session_not_found, "session not found", {}, {}});
	std::string out = "{\"id\":" + json::quote(id) + ",\"messages\":[";
	for (std::size_t i = 0; i < c->messages.size(); i++)
		out += std::string(i ? "," : "") + "{\"role\":" + json::quote(c->messages[i].role) + ",\"content\":" + json::quote(c->messages[i].content) + "}";
	write_success(res, out + "]}");
}

void delete_session(http::Request &req, http::Response &res)
{
	std::string id = req.param("id");
	if (!valid_chat_id(id)) return write_error(res, make_error(code_session_id_invalid, "invalid session id"));
	{
		// After this no connection of the chat is admitted.
		std::lock_guard lock(admit_mu);
		mark_chat_deleted(id);
	}
	if (auto s = session_get(id)) close_session(s, code_chat_deleted, "session deleted");
	// The agent of the chat is told to stop above; its directory goes now and again when it has exited.
	if (auto e = remove_chat(id); !e.empty()) return write_error(res, make_error(code_runtime_unavailable, e));
	write_success(res, "{\"deleted\":true,\"id\":" + json::quote(id) + "}");
}

void install_runtime(http::Request &, http::Response &res)
{
	{
		std::lock_guard lock(install_mu);
		if (!installing) {
			installing = true;
			install_error.clear();
			std::thread([] {
				std::string e = apkpkg::install_only({package_name});
				if (!e.empty()) log::error("ZeroClaw installation failed: {}", e);
				std::lock_guard l(install_mu);
				installing = false;
				install_error = e.empty() ? std::string() : "ZeroClaw installation failed: " + e;
			}).detach();
		}
	}
	write_success(res, "{\"status\":" + status_json() + "}");
}

void uninstall_runtime(http::Request &, http::Response &res)
{
	{
		std::lock_guard lock(install_mu);
		if (installing) return write_error(res, make_error(code_runtime_unavailable, "ZeroClaw is being installed"));
	}
	close_all_sessions(4007, "ZeroClaw removed");
	bool removed = false;
	std::string e = apkpkg::remove_after([] { return apkpkg::Prepared{}; }, {}, {package_name}, removed);
	if (!e.empty()) return write_error(res, make_error(code_runtime_unavailable, "ZeroClaw removal failed: " + e));
	write_success(res, "{\"installed\":false,\"status\":" + status_json() + "}");
}

// --- Loopback routes ---

std::uint64_t mcp_run_ticket(const http::Request &req)
{
	std::string id = session_header_value(req);
	return run_ticket(id.empty() ? lock_get_owner() : id);
}

// The device the agent's tools write to: the server's, with the run told which devices a call wrote to (its end
// releases those) and a report that was not sent told apart from one that was.
struct AgentHid : HidSink {
	HidSink &base;
	std::unique_ptr<ToolRun> &run;
	AgentHid(HidSink &b, std::unique_ptr<ToolRun> &r) : base(b), run(r) {}
	void wrote(HidDevice device)
	{
		if (run) run->wrote(device);
	}
	bool write(HidDevice device, const std::vector<std::uint8_t> &report, const std::shared_ptr<control::Cancel> &operation,
	           std::string &error) override
	{
		return write_checked(device, report, operation, error) == HidWrite::written;
	}
	HidWrite write_checked(HidDevice device, const std::vector<std::uint8_t> &report, const std::shared_ptr<control::Cancel> &operation,
	                       std::string &error) override
	{
		HidWrite result = base.write_checked(device, report, operation, error);
		// Written, or tried: the device's state may have changed. Not sent at all (the function is off, the
		// operation was cancelled before the report's turn, the report was discarded, the computer did not take it
		// in time): nothing to release for it; earlier reports that were written stay tracked.
		if (result == HidWrite::written || result == HidWrite::failed) wrote(device);
		return result;
	}
	void post(HidDevice device, std::vector<std::uint8_t> report) override
	{
		wrote(device);
		base.post(device, std::move(report));
	}
};

// POST /api/agent/mcp: the built-in agent's MCP. The tools are the MCP server's (ai/mcp.cpp), for a caller of its
// own: the AI control mode agent instead of mcp, the administrator's choices for the agent (ai/tools.hpp), and a
// tool call that belongs to the chat's running prompt: admitted for the run that was running when its request
// arrived (ticket), taking a step of its limit, holding the agent until it returns, its operation cancelled when
// the run ends. The screenshot is the agent's own (a picture sized for a model, read until a deadline).
void mcp_handler(http::Request &req, http::Response &res, std::uint64_t ticket)
{
	auto *devices_of_server = platform().tools;
	if (!devices_of_server || !devices_of_server->hid) return res.json(503, R"({"error":"the tools are unavailable"})");
	std::string chat = session_header_value(req);
	if (chat.empty()) chat = lock_get_owner();

	std::unique_ptr<ToolRun> run;
	std::vector<std::unique_ptr<Operation>> operations;  // of this call; they end with it
	const char *run_ended = "the prompt this call belongs to has ended";

	AgentHid hid(*devices_of_server->hid, run);
	mcp::Devices devices = *devices_of_server;
	devices.hid = &hid;
	devices.capture = [&](int quality, std::optional<int> timeout, std::string &) {
		mcp::Snapshot shot;
		// Without the capture there is nothing to read, and waiting for a frame would only take the run's time.
		if (platform().capture_enabled && !platform().capture_enabled()) {
			shot.message = "the screen capture is turned off: there is no picture until the user starts the capture (Start capture on the "
			               "screen page). Tell the user; do not retry before they answer";
			return shot;
		}
		// The run's end (also the server stopping) cancels the capture's waits.
		auto cancel = std::make_shared<control::Cancel>();
		if (!run || !run->add_read(cancel)) {
			shot.message = run_ended;
			return shot;
		}
		ScreenshotQuery q;
		q.format = "base64";
		if (quality > 0) q.quality = static_cast<std::uint16_t>(std::clamp(quality, 1, 100));
		std::string data;
		Meta meta;
		// timeoutMs of the call, as the tool's schema offers it: how long the reads go on for a picture.
		auto wait = timeout ? std::clamp(std::chrono::milliseconds(*timeout), std::chrono::milliseconds(0), capture_wait_max) : capture_wait;
		if (auto e = capture_screenshot(*cancel, q, wait, data, meta)) {
			shot.message = e->message;
			return shot;
		}
		// The run ended meanwhile: its picture goes neither to the page nor to the agent.
		if (cancel->cancelled()) {
			shot.message = run_ended;
			return shot;
		}
		shot.ok = true;
		shot.width = meta.capture_width;
		shot.height = meta.capture_height;
		shot.jpeg = std::move(data);
		return shot;
	};

	mcp::Caller caller;
	caller.mode = control::Mode::agent;
	caller.disabled = "the agent does not control the computer now (the AI control mode is not Agent): tell the user";
	caller.host_switch = false;
	caller.plain_schemas = true;
	const tools::Permissions permissions = tools::current();
	caller.allowed = [&permissions](const std::string &tool) { return permissions.allows(tools::Who::agent, tool); };
	caller.admit = [&](const std::string &tool, const Value &arguments) -> std::string {
		std::string why;
		run = admit_tool(chat, ticket, why);
		if (!run) return why;
		// The chat's hold of the input is renewed with each call; another chat's hold refuses it.
		bool acquired;
		if (auto e = lock_acquire(chat, acquired)) return e->message;
		// A tool that asks first waits here for the user's answer in the chat.
		if (permissions.agent_choice(tool) == tools::Choice::ask && !run->confirm(tool, arguments, why)) return why;
		return {};
	};
	caller.begin = [&](control::OperationKind kind, std::string &error) -> std::shared_ptr<control::Cancel> {
		auto op = begin_operation(true);
		auto cancel = op->cancel;
		if (!run || !(kind == control::OperationKind::hid ? run->add_operation(cancel) : run->add_read(cancel))) {
			error = run_ended;
			return nullptr;
		}
		operations.push_back(std::move(op));
		return cancel;
	};
	caller.end = [&](const std::shared_ptr<control::Cancel> &cancel) {
		std::erase_if(operations, [&](const auto &op) { return op->cancel == cancel; });
	};
	caller.done = [&](const std::string &tool, const Value &arguments, bool ok, const std::string &jpeg) {
		std::string sid;
		std::optional<Error> serr;
		auto session = active_session(req, sid, serr);
		if (!session) return;
		std::shared_ptr<Link> down;
		{
			std::lock_guard lock(sessions_mu);
			down = session->downstream;
		}
		if (!down) return;
		if (tool == "screenshot" && ok && !jpeg.empty()) {
			// The page shows what the agent saw. The message says a picture follows; the picture is the next
			// binary message, as its bytes: only screenshots are sent as binary messages, so the page pairs them.
			// The two are queued as one: another screenshot that ends at the same moment (the handlers run on
			// several threads) cannot put its message between them.
			Value payload = Value::object();
			payload.set("content", Value::string("screenshot captured"));
			bool sent;
			if (down->takes_bytes()) {
				Value image = Value::object();
				image.set("mime_type", Value::string("image/jpeg"));
				image.set("bytes", Value::number(static_cast<double>(jpeg.size())));
				payload.set("image", image);
				sent = down->send_with_bytes(gateway_message("observation", new_uuid(), sid, now_ms(), payload), jpeg);
			} else {
				// A page that did not ask for bytes: the picture as base64 in the message, as before.
				payload.set("image_base64", Value::string(base64::encode(jpeg)));
				payload.set("mime_type", Value::string("image/jpeg"));
				sent = down->send_text(gateway_message("observation", new_uuid(), sid, now_ms(), payload));
			}
			if (!sent) log::warn("failed to deliver the agent observation message");
			return;
		}
		// The page's overlay follows the pointer: where a click or an absolute move went, where a drag ended. Not
		// for a call that failed: nothing moved.
		if (!ok) return;
		const Value *at = &arguments;
		if (tool == "drag_mouse") at = arguments.get("to");
		else if (tool != "click_mouse" && tool != "move_mouse") return;
		const Value *x = at ? at->get("x") : nullptr, *y = at ? at->get("y") : nullptr;
		if (!x || !y || !x->is_number() || !y->is_number()) return;
		Value payload = Value::object();
		payload.set("action", Value::string(tool == "click_mouse" ? "click" : tool == "drag_mouse" ? "drag" : "move"));
		payload.set("x", Value::number(x->num));
		payload.set("y", Value::number(y->num));
		down->send_text(gateway_message("tool.action", new_uuid(), sid, now_ms(), payload));
	};

	auto answer = mcp::serve_local(req.body, devices, caller);
	res.status = answer.status;
	if (!answer.content_type.empty()) res.set_header("Content-Type", answer.content_type);
	if (!answer.cache_control.empty()) res.set_header("Cache-Control", answer.cache_control);
	res.body = std::move(answer.body);
}

// --- The tools' permissions (GET and PUT /api/ai/tools, administrators) ---

void get_tools(http::Request &, http::Response &res)
{
	// A file whose choices cannot be read is shown as it acts (every tool off), so that the page can replace it.
	std::vector<std::string> available;
	if (platform().tools) available = mcp::available_tools(*platform().tools);
	write_success(res, tools::json(tools::current(), available));
}

// {"agent":{"power":"allow"},"mcp":{"type_text":"deny","screenshot":"default"}}: either section may be absent.
// {"reset":true} forgets every choice first (the page's Defaults; the only change a damaged file takes).
void set_tools(http::Request &req, http::Response &res)
{
	Value body;
	if (json::parse(req.body, body) || !body.is_object()) return write_error(res, make_error(code_invalid_request, "invalid tool permissions"));
	tools::Changes changes;
	for (const auto &[section, value] : body.obj) {
		if (section == "reset" && value.is_bool()) {
			changes.reset = value.b;
			continue;
		}
		bool agent = section == "agent";
		if ((!agent && section != "mcp") || !value.is_object()) return write_error(res, make_error(code_invalid_request, "invalid tool permissions"));
		for (const auto &[tool, choice] : value.obj) {
			if (!choice.is_string()) return write_error(res, make_error(code_invalid_request, "invalid tool permissions"));
			(agent ? changes.agent : changes.mcp)[tool] = choice.str;
		}
	}
	// Both clients' parts are checked and then written together: a request is saved whole or not at all.
	for (auto who : {tools::Who::agent, tools::Who::mcp})
		if (auto e = tools::check(who, who == tools::Who::agent ? changes.agent : changes.mcp); !e.empty())
			return write_error(res, make_error(code_invalid_request, e));
	if (auto e = tools::change(changes); !e.empty()) return write_error(res, make_error(code_runtime_unavailable, e));
	// A running agent read its tool list when it started: it starts again with the new one at its next prompt.
	if ((changes.reset || !changes.agent.empty()) && !restart_agents())
		return write_error(res, make_error(code_runtime_unavailable, "the permissions are saved, but a running agent did not stop: close its chat"));
	get_tools(req, res);
}


// --- The chat relay ---

void update_task_lease(const std::string &source, ChatConn &conn, const std::string &data)
{
	if (data.empty()) return;
	Value v;
	if (json::parse(data, v) || !v.is_object()) return;
	std::string id, type;
	long long max_runtime = 0;
	for (const auto &[k, x] : v.obj) {
		std::string n = json::to_lower(k);
		if (n == "id" && x.is_string()) id = x.str;
		else if (n == "type" && x.is_string()) type = x.str;
		else if (n == "payload" && x.is_object())
			for (const auto &[f, y] : x.obj)
				if (json::to_lower(f) == "max_runtime_ms" && y.is_number()) max_runtime = static_cast<long long>(y.num);
	}
	std::string key = lease_prefix(conn) + (id.empty() ? "default" : id);
	if (source == "downstream" && type == "message.send") {
		auto duration = std::chrono::milliseconds(120000);
		if (max_runtime > 0) duration = std::chrono::milliseconds(std::min<long long>(max_runtime, 1800000));
		// The lease is taken on the loop: never while holding lease_mu, which the loop takes to release one.
		bool have;
		{
			std::lock_guard lock(lease_mu);
			auto it = leases.find(key);
			have = it != leases.end() && it->second;
		}
		std::function<void()> fresh;
		if (!have && platform().task_lease) fresh = platform().task_lease();
		// The connection may have closed while the lease was taken: then nothing is kept for it, neither the lease
		// nor a timer (close_session_leases released what was there and nothing would release these).
		std::function<void()> old_timer;
		bool closed;
		{
			std::lock_guard lock(lease_mu);
			closed = conn.leases_closed;
			if (!closed) {
				if (fresh && !leases[key]) leases[key] = std::move(fresh);
				if (auto it = lease_timers.find(key); it != lease_timers.end()) old_timer = it->second;
			}
		}
		if (fresh) fresh();  // closed, or taken twice meanwhile: this one goes
		if (closed) return;
		if (old_timer) old_timer();
		std::function<void()> timer;
		if (platform().after) timer = platform().after(duration, [key] { release_capture_lease(key); });
		{
			std::lock_guard lock(lease_mu);
			closed = conn.leases_closed;
			if (!closed) lease_timers[key] = timer;
		}
		if (closed) {
			if (timer) timer();
			release_capture_lease(key);
		}
	} else if (source == "upstream" && type == "typing.stop") {
		// The run ended (its id is not the prompt's).
		release_session_leases(conn);
	} else if (source == "downstream" && type == "message.cancel") {
		if (id.empty()) release_session_leases(conn);
		else release_capture_lease(key);
	}
}

std::optional<Refusal> admit_chat(const std::string &requested, std::shared_ptr<ChatConn> &conn)
{
	std::string error;
	auto mode = control::mode_status(&error);
	auto refuse = [](int status, const Error &e) {
		std::string body = "{\"code\":" + json::quote(e.code) + ",\"message\":" + json::quote(e.message);
		if (!e.session_id.empty()) body += ",\"session_id\":" + json::quote(e.session_id);
		return Refusal{status, body + "}"};
	};
	if (!error.empty()) return refuse(200, make_error(code_runtime_unavailable, error));
	if (mode.transitioning || mode.mode == control::Mode::mcp) return refuse(409, control_write_error(control::Mode::agent));
	std::string id = json::trim_space(requested);
	if (id.empty()) id = new_uuid();
	if (!valid_chat_id(id)) return refuse(400, make_error(code_session_id_invalid, "invalid session id"));
	// The connections this one displaces: found in the step that claims the lock, closed right after it.
	std::vector<std::shared_ptr<ChatConn>> displaced;
	{
		// The deleted check and the registration below are one step against a deletion.
		std::lock_guard admit(admit_mu);
		if (stopping) return refuse(503, make_error(code_runtime_unavailable, "the server is stopping"));
		if (chat_deleted(id)) return refuse(410, make_error(code_session_not_found, "the chat was deleted"));
		std::lock_guard lock(sessions_mu);
		if (auto it = sessions.find(id); it != sessions.end()) {
			if (it->second->state == "closing" || it->second->state == "closed") sessions.erase(it);
			else return Refusal{409, "{\"code\":\"AI_LOCK_HELD\",\"message\":\"session is already connected\"}"};
		}
		auto c = std::make_shared<ChatConn>();
		c->id = id;
		c->number = ++conn_counter;
		c->state = "connecting";
		if (auto e = lock_claim(id, c->lock_token)) return Refusal{409, "{\"code\":\"AI_LOCK_HELD\",\"message\":" + json::quote(e->message) + "}"};
		// The lock was free for this chat, so a connection of another chat that is still open has lost it (it sat
		// idle past the lock's time). Exactly those are retired, here; a later step of this connection's setup
		// closes nobody.
		for (auto &[other_id, other] : sessions)
			if (other->state != "closing" && other->state != "closed") displaced.push_back(other);
		sessions[id] = c;
		conn = c;
	}
	// Closing retires the displaced chat's agent (it does not wait); connect_agent waits for its cleanup.
	for (auto &other : displaced) close_session(other, 4004, "session lock lost: another chat took it");
	return std::nullopt;
}

int connect_agent(const std::shared_ptr<ChatConn> &conn)
{
	// Called from the agent's threads with its state locked: a close (which stops the agent, taking that lock) goes
	// to a thread of its own.
	auto close_later = [](std::shared_ptr<ChatConn> c, int code, std::string reason) {
		std::thread([c, code, reason] { close_session(c, code, reason); }).detach();
	};
	std::weak_ptr<ChatConn> weak = conn;
	// Every earlier agent is finished first (its process gone, no tool call left, its files cleaned), and this one
	// is registered in the same step.
	auto up = open_agent(
	    conn->id,
	    [weak, close_later](const std::string &data) {
		    auto c = weak.lock();
		    if (!c) return;
		    if (!lock_keep_conn(c)) return close_later(c, 4004, "session lock lost");
		    update_task_lease("upstream", *c, data);
		    std::shared_ptr<Link> down;
		    {
			    std::lock_guard lock(sessions_mu);
			    down = c->downstream;
		    }
		    if (down && !down->send_text(data)) close_later(c, 4005, "relay closed: downstream write failed");
	    },
	    // Held by the agent until it is told: the connection may be gone from sessions by then, and its hold of the
	    // lock must still be given up. An unconfirmed release does not keep the lock: the HID writer owes it and
	    // sends it before the device's next report, whoever writes that.
	    [conn](bool released) {
		    if (!released) log::warn("agent chat {}: the session lock is given up with the release of its keys not confirmed", conn->id);
		    release_gateway_session(conn);
	    },
	    std::chrono::seconds(12));
	if (!up) {
		close_session(conn, 4002, "an earlier agent has not stopped");
		return 4002;
	}
	bool deleted;
	{
		std::lock_guard admit(admit_mu);
		deleted = chat_deleted(conn->id);
		std::lock_guard lock(sessions_mu);
		if (!deleted && conn->state != "closing" && conn->state != "closed") {
			conn->upstream = up;
			return 0;
		}
	}
	// The chat was deleted or the page went away meanwhile.
	up->close(1000, "relay closing");
	int code = deleted ? code_chat_deleted : 4002;
	close_session(conn, code, deleted ? "session deleted" : "chat closed");
	return code;
}

// The page's socket of a connection that has already closed gets the close it missed.
void set_downstream(const std::shared_ptr<ChatConn> &conn, std::shared_ptr<Link> downstream)
{
	int code;
	std::string reason;
	{
		std::lock_guard lock(sessions_mu);
		if (conn->state != "closing" && conn->state != "closed") {
			conn->downstream = std::move(downstream);
			return;
		}
		code = conn->close_code;
		reason = conn->close_reason;
	}
	downstream->close(code, reason);
}

void attach_downstream(const std::shared_ptr<ChatConn> &conn, std::shared_ptr<Link> downstream)
{
	int code;
	std::string reason;
	{
		std::lock_guard lock(sessions_mu);
		if (conn->state != "closing" && conn->state != "closed") {
			conn->downstream = std::move(downstream);
			conn->state = "active";
			return;
		}
		code = conn->close_code;
		reason = conn->close_reason;
	}
	downstream->close(code, reason);
}

void downstream_message(const std::shared_ptr<ChatConn> &conn, const std::string &data, bool binary)
{
	(void)binary;
	if (!lock_keep_conn(conn)) return close_session(conn, 4004, "session lock lost");
	update_task_lease("downstream", *conn, data);
	std::shared_ptr<Link> up;
	{
		std::lock_guard lock(sessions_mu);
		up = conn->upstream;
	}
	if (!up || !up->send_text(data)) close_session(conn, 1000, "relay closed: upstream write failed");
}

void downstream_closed(const std::shared_ptr<ChatConn> &conn, int code, const std::string &reason)
{
	int c = code == 1000 || code == 1001 || code == 1005 || code == 1006 || code == 0 ? 1000 : code;
	close_session(conn, c, reason.empty() ? "closed" : reason);
}

} // namespace nkos::ai::agent
