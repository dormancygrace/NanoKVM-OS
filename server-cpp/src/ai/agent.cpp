// The agent service: the runtime's status, installation and model settings, the session lock, control
// operations, screenshots and HID actions for the agent's MCP tools, the chats and the relay's bookkeeping.

#include "ai/agent_internal.hpp"

#include "ai/files.hpp"
#include "ai/keys.hpp"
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
constexpr int max_wait_ms = 30000;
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

// How long a screenshot reads for a picture.
constexpr auto capture_wait = std::chrono::seconds(3);

struct ScreenshotQuery {
	std::string format;
	std::uint16_t width = 0, height = 0, quality = 0;
};

struct Meta {
	std::string image_base64;
	std::uint16_t source_width = 0, source_height = 0, capture_width = 0, capture_height = 0;
};

std::optional<Error> capture_screenshot(const control::Cancel &cancel, const ScreenshotQuery &q, std::string &data, Meta &meta)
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
	std::unique_ptr<Platform::ReadLease> lease;
	if (platform().read_lease) {
		lease = platform().read_lease(cancel);
		if (!lease) return make_error(code_screenshot_failed, "screenshot capture canceled");
	}
	bool claim = lease != nullptr;
	// The reads are bounded by time, not by their number: a read waits for the device thread and for the frame,
	// and the one read slot is held meanwhile. No read starts after the deadline; one in flight ends normally.
	auto deadline = Steady::now() + capture_wait;
	auto canceled = [] { return make_error(code_screenshot_failed, "screenshot capture canceled"); };
	int result = 0;
	for (int attempt = 1;; attempt++) {
		if (cancel.cancelled()) return canceled();
		// The clock is read right before each further read: a pause may end late.
		if (attempt > 1 && Steady::now() >= deadline) {
			log::warn("agent screenshot: no picture in {} s (the capture gave {} at read {})", capture_wait.count(), result, attempt - 1);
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

std::string meta_json(const Meta &m)
{
	std::string out = "{";
	if (!m.image_base64.empty()) out += "\"image_base64\":" + json::quote(m.image_base64) + ",";
	return out + "\"source_width\":" + std::to_string(m.source_width) + ",\"source_height\":" + std::to_string(m.source_height) +
	       ",\"capture_width\":" + std::to_string(m.capture_width) + ",\"capture_height\":" + std::to_string(m.capture_height) +
	       ",\"format\":\"jpeg\"}";
}

struct Point {
	std::optional<double> x, y;
};
struct Action {
	std::string action, button, text, direction;
	std::optional<double> x, y;
	std::optional<Point> from, to;
	std::vector<std::string> keys;
	long long amount = 0, duration_ms = 0;
};

// json.Unmarshal into Action (case-insensitive members, the last wins); false on a type error.
bool decode_action(const Value &v, Action &a)
{
	if (!v.is_object()) return v.is_null();
	bool ok = true;
	auto num = [&](const Value &x, std::optional<double> &out) {
		if (x.is_null()) out.reset();
		else if (x.is_number()) out = x.num;
		else ok = false;
	};
	auto integer = [&](const Value &x, long long &out) {
		if (x.is_null()) return;
		if (!x.is_number() || x.str.find_first_of(".eE") != std::string::npos) ok = false;
		else out = std::strtoll(x.str.c_str(), nullptr, 10);
	};
	auto str = [&](const Value &x, std::string &out) {
		if (x.is_null()) return;
		if (!x.is_string()) ok = false;
		else out = x.str;
	};
	auto point = [&](const Value &x, std::optional<Point> &out) {
		if (x.is_null()) {
			out.reset();
			return;
		}
		if (!x.is_object()) {
			ok = false;
			return;
		}
		Point p = out ? *out : Point{};
		for (const auto &[k, y] : x.obj) {
			if (json::to_lower(k) == "x") num(y, p.x);
			else if (json::to_lower(k) == "y") num(y, p.y);
		}
		out = p;
	};
	for (const auto &[k, x] : v.obj) {
		std::string key = json::to_lower(k);
		if (key == "action") str(x, a.action);
		else if (key == "x") num(x, a.x);
		else if (key == "y") num(x, a.y);
		else if (key == "from") point(x, a.from);
		else if (key == "to") point(x, a.to);
		else if (key == "button") str(x, a.button);
		else if (key == "text") str(x, a.text);
		else if (key == "direction") str(x, a.direction);
		else if (key == "amount") integer(x, a.amount);
		else if (key == "duration_ms") integer(x, a.duration_ms);
		else if (key == "keys") {
			// HotkeyKeys: a list, or a comma-separated string.
			if (x.is_null()) a.keys.clear();
			else if (x.is_array()) {
				std::vector<std::string> keys;
				for (const auto &item : x.arr) {
					if (!item.is_string() && !item.is_null()) {
						ok = false;
						break;
					}
					std::string t = json::trim_space(item.str);
					if (!t.empty()) keys.push_back(t);
				}
				a.keys = keys;
			} else if (x.is_string()) {
				a.keys.clear();
				if (!json::trim_space(x.str).empty()) {
					std::size_t start = 0;
					while (start <= x.str.size()) {
						auto comma = x.str.find(',', start);
						std::string t = json::trim_space(x.str.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
						if (!t.empty()) a.keys.push_back(t);
						if (comma == std::string::npos) break;
						start = comma + 1;
					}
				}
			} else {
				ok = false;
			}
		}
	}
	return ok;
}

std::uint16_t hid_coord(double v)
{
	v = std::max(0.0, std::min(1.0, v));
	return static_cast<std::uint16_t>(static_cast<std::uint16_t>(std::floor(0x7fff * v)) + 1);
}

// The operation whose reports this thread writes (kvm_actions): each report goes out with its reservation and is
// waited for, so a cancelled operation's reports are dropped by the writer, and none of them is still queued once
// the operation has returned.
thread_local std::shared_ptr<control::Cancel> hid_operation;
// The tool call it belongs to, which is told the devices written to, and those devices for this call's own
// cleanup (bits 1 << HidDevice).
thread_local ToolRun *hid_run = nullptr;
thread_local unsigned hid_wrote = 0;
// Why this thread's last report was not written.
thread_local std::string hid_error;

// false when the report was not written (hid_error says why). The writer says what became of it at the write: a
// function that is off takes a report and sends nothing, which is not a written report.
bool hid_report(HidDevice device, std::vector<std::uint8_t> report)
{
	if (!hid_operation) {
		platform().hid->post(device, std::move(report));
		return true;
	}
	hid_error.clear();
	HidWrite result = platform().hid->write_checked(device, report, hid_operation, hid_error);
	// Not sent at all (the function is off, the operation was cancelled before the report's turn, or the report
	// was discarded behind a failed one): the device is as it was, and nothing of this report is to be released.
	if (result == HidWrite::off || result == HidWrite::refused || result == HidWrite::dropped) return false;
	// Written, or tried: the device's state may have changed, so the run's end releases it.
	hid_wrote |= 1u << static_cast<int>(device);
	if (hid_run) hid_run->wrote(device);
	return result == HidWrite::written;
}

bool mouse(double x, double y, std::uint8_t buttons, int wheel)
{
	auto ax = hid_coord(x), ay = hid_coord(y);
	return hid_report(HidDevice::absolute, {buttons, static_cast<std::uint8_t>(ax & 0xff), static_cast<std::uint8_t>(ax >> 8),
	                                        static_cast<std::uint8_t>(ay & 0xff), static_cast<std::uint8_t>(ay >> 8),
	                                        static_cast<std::uint8_t>(static_cast<std::int8_t>(wheel))});
}

bool keyboard(std::vector<std::uint8_t> report) { return hid_report(HidDevice::keyboard, std::move(report)); }

std::optional<Error> point_of(const std::optional<double> &x, const std::optional<double> &y, double &ox, double &oy)
{
	if (!x || !y) return make_error(code_invalid_action, "action requires x and y");
	if (*x < 0 || *x > 1 || *y < 0 || *y > 1) return make_error(code_invalid_action, "coordinates must be within [0,1]");
	ox = *x;
	oy = *y;
	return std::nullopt;
}

std::optional<Error> button_of(const std::string &b, std::uint8_t &bit)
{
	std::string n = json::to_lower(json::trim_space(b));
	if (n.empty() || n == "left") bit = 1;
	else if (n == "right") bit = 2;
	else if (n == "middle") bit = 4;
	else if (n == "back") bit = 8;
	else if (n == "forward") bit = 16;
	else return make_error(code_invalid_action, "invalid mouse button");
	return std::nullopt;
}

std::optional<Error> execute_action(const control::Cancel &c, const Action &a, int &writes)
{
	writes = 0;
	if (auto e = control_operation_error(c)) return e;
	// A report that was not written ends the action: writes counts the ones the host received.
	auto m = [&](double px, double py, std::uint8_t buttons, int wheel) {
		if (!mouse(px, py, buttons, wheel)) return false;
		writes++;
		return true;
	};
	auto k = [&](std::vector<std::uint8_t> report) {
		if (!keyboard(std::move(report))) return false;
		writes++;
		return true;
	};
	auto failed = [&]() -> Error {
		// A cancelled operation's reports are dropped by the writer: that is the cancellation, not a device error.
		if (auto e = control_operation_error(c)) return *e;
		return make_error(code_hid_write_failed, hid_error.empty() ? "the HID report was not written" : hid_error);
	};
	std::string kind = json::to_lower(json::trim_space(a.action));
	double x = 0, y = 0;
	std::uint8_t button = 0;
	if (kind == "click") {
		if (auto e = point_of(a.x, a.y, x, y)) return e;
		if (auto e = button_of(a.button, button)) return e;
		if (!m(x, y, 0, 0)) return failed();
		if (!m(x, y, button, 0)) return failed();
		if (auto e = wait_operation(c, std::chrono::milliseconds(40))) return e;
		if (!m(x, y, 0, 0)) return failed();
		return std::nullopt;
	}
	if (kind == "move") {
		if (auto e = point_of(a.x, a.y, x, y)) return e;
		if (!m(x, y, 0, 0)) return failed();
		return std::nullopt;
	}
	if (kind == "wait") {
		if (a.duration_ms < 0) return make_error(code_invalid_action, "wait duration must be >= 0");
		if (a.duration_ms > max_wait_ms) return make_error(code_invalid_action, "wait duration must be <= 30000 milliseconds");
		return wait_operation(c, std::chrono::milliseconds(a.duration_ms));
	}
	if (kind == "drag") {
		double fx, fy, tx, ty;
		if (!a.from) return make_error(code_invalid_action, "action requires point coordinates");
		if (auto e = point_of(a.from->x, a.from->y, fx, fy)) return e;
		if (!a.to) return make_error(code_invalid_action, "action requires point coordinates");
		if (auto e = point_of(a.to->x, a.to->y, tx, ty)) return e;
		if (auto e = button_of(a.button, button)) return e;
		if (!m(fx, fy, 0, 0)) return failed();
		if (!m(fx, fy, button, 0)) return failed();
		for (int step = 1; step <= 10; step++) {
			if (auto e = control_operation_error(c)) return e;
			double r = static_cast<double>(step) / 10;
			if (!m(fx + (tx - fx) * r, fy + (ty - fy) * r, button, 0)) return failed();
		}
		if (!m(tx, ty, 0, 0)) return failed();
		return std::nullopt;
	}
	if (kind == "scroll") {
		x = y = 0.5;
		if (a.x || a.y)
			if (auto e = point_of(a.x, a.y, x, y)) return e;
		long long amount = a.amount == 0 ? 1 : a.amount;
		if (amount < 0) return make_error(code_invalid_action, "scroll amount must be > 0");
		std::string dir = json::to_lower(json::trim_space(a.direction));
		int wheel;
		if (dir.empty() || dir == "up") wheel = 1;
		else if (dir == "down") wheel = -1;
		else return make_error(code_invalid_action, "invalid scroll direction");
		for (long long i = 0; i < amount; i++) {
			if (auto e = control_operation_error(c)) return e;
			if (!m(x, y, 0, wheel)) return failed();
			if (!m(x, y, 0, 0)) return failed();
			if (auto e = wait_operation(c, std::chrono::milliseconds(20))) return e;
		}
		return std::nullopt;
	}
	if (kind == "type") {
		if (a.text.empty()) return make_error(code_invalid_action, "type requires text");
		for (char32_t r : json::runes(a.text)) {
			if (auto e = control_operation_error(c)) return e;
			std::uint8_t mods, code;
			if (!us_char(r, mods, code)) {
				writes = 0;
				return make_error(code_invalid_action, "unsupported character in type action");
			}
			if (!k({mods, 0, code, 0, 0, 0, 0, 0})) return failed();
			if (!k({0, 0, 0, 0, 0, 0, 0, 0})) return failed();
			if (auto e = wait_operation(c, std::chrono::milliseconds(30))) return e;
		}
		return std::nullopt;
	}
	if (kind == "hotkey") {
		if (a.keys.empty()) return make_error(code_invalid_action, "hotkey requires at least one key");
		std::vector<std::uint8_t> report(8, 0);
		std::size_t next = 2;
		for (const auto &k : a.keys) {
			std::uint8_t code;
			bool modifier;
			std::string error;
			if (!hotkey_key(k, code, modifier, error)) return make_error(code_invalid_action, error);
			if (modifier) {
				report[0] |= code;
				continue;
			}
			if (next >= report.size()) return make_error(code_invalid_action, "hotkey supports at most 6 non-modifier keys");
			report[next++] = code;
		}
		if (!k(report)) return failed();
		if (auto e = wait_operation(c, std::chrono::milliseconds(40))) return e;
		if (!k({0, 0, 0, 0, 0, 0, 0, 0})) return failed();
		return std::nullopt;
	}
	return make_error(code_invalid_action, "unknown or invalid action");
}

std::optional<Error> execute_actions(const control::Cancel &c, const std::string &session_id, const std::vector<Action> &list,
                                     std::string &result_json)
{
	auto started = Steady::now();
	if (list.empty()) return make_error(code_invalid_action, "empty actions");
	hid_wrote = 0;
	int total = 0;
	for (std::size_t i = 0; i < list.size(); i++) {
		int writes = 0;  // of this action
		auto fail = [&](Error e) {
			e.index = static_cast<int>(i);
			if (e.code == code_hid_write_failed) {
				std::string name = "action " + std::to_string(i) + " (" + list[i].action + ")";
				e.message = (writes > 0 ? name + " reached the computer only in part, " + std::to_string(writes) + " of its reports were sent: "
				                        : name + " did not reach the computer: ") +
				            e.message + "; " + std::to_string(total) + " reports of earlier actions were sent";
			}
			// What this call pressed is released before it returns (waited for), on the devices it wrote to: a
			// call that wrote nothing releases nothing.
			release_agent_input(hid_wrote);
			return e;
		};
		if (auto e = control_operation_error(c)) return fail(*e);
		bool acquired;
		if (auto e = lock_acquire(session_id, acquired)) return fail(*e);
		if (auto e = execute_action(c, list[i], writes)) return fail(*e);
		total += writes;
	}
	auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Steady::now() - started).count();
	std::string action = list.size() > 1 ? "batch" : list[0].action;
	result_json = "{\"action\":" + json::quote(action) + ",\"duration_ms\":" + std::to_string(ms) + ",\"hid_writes\":" + std::to_string(total);
	result_json += ",\"executed_actions\":" + std::to_string(list.size()) + "}";
	return std::nullopt;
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

// --- The agent's MCP (JSON-RPC over POST) ---

const char *tool_definitions_all =
    R"json([{"description":"Capture the current HDMI frame from the downstream remote host as a base64-encoded JPEG image.","inputSchema":{"properties":{"height":{"description":"Target height in pixels (optional)","type":"integer"},"quality":{"description":"JPEG quality 1-100 (optional, default: 60)","type":"integer"},"width":{"description":"Target width in pixels (optional, default: 960)","type":"integer"}},"type":"object"},"name":"kvm_screenshot"},{"description":"Send one or more HID actions (click, type, hotkey, scroll, drag, move, wait) to the downstream remote host. Use normalized [0,1] coordinates for mouse actions.","inputSchema":{"properties":{"actions":{"description":"Array of action objects. Each requires an 'action' field (click, move, type, hotkey, scroll, drag, wait).","items":{"properties":{"action":{"type":"string"},"amount":{"type":"integer"},"button":{"type":"string"},"direction":{"type":"string"},"duration_ms":{"description":"Wait duration in milliseconds, up to 30000","maximum":30000,"minimum":0,"type":"integer"},"from":{"properties":{"x":{"type":"number"},"y":{"type":"number"}},"type":"object"},"keys":{"items":{"type":"string"},"type":"array"},"text":{"type":"string"},"to":{"properties":{"x":{"type":"number"},"y":{"type":"number"}},"type":"object"},"x":{"type":"number"},"y":{"type":"number"}},"required":["action"],"type":"object"},"type":"array"}},"required":["actions"],"type":"object"},"name":"kvm_actions"})json";
const char *tool_definition_text =
    R"json({"description":"Read the text on the downstream remote host's screen (OCR on the NanoKVM's TPU; needs text recognition models, inputs up to 1920x1080; takes 3-15 s). Returns the lines in reading order and their pieces with boxes in normalized [0,1] coordinates, as kvm_actions uses: click the middle of a box to click that text.","inputSchema":{"properties":{"area":{"description":"Read only this part of the screen (normalized): it is read at full resolution, so small text is found","properties":{"h":{"type":"number"},"w":{"type":"number"},"x":{"type":"number"},"y":{"type":"number"}},"required":["x","y","w","h"],"type":"object"},"language":{"description":"latin (English and European languages), chinese (Simplified and Traditional Chinese, Japanese, English) or cyrillic (Russian, Ukrainian and others, with English); omitted, latin","enum":["latin","chinese","cyrillic"],"type":"string"}},"type":"object"},"name":"kvm_screen_text"}])json";

std::string rpc_response(const std::string &id_raw, const std::string &result, const std::string &error = {})
{
	std::string out = "{\"jsonrpc\":\"2.0\",\"id\":" + (id_raw.empty() ? std::string("null") : id_raw);
	if (!result.empty()) out += ",\"result\":" + result;
	if (!error.empty()) out += ",\"error\":" + error;
	return out + "}";
}
std::string rpc_error(int code, const std::string &message, const std::string &data = {})
{
	std::string out = "{\"code\":" + std::to_string(code) + ",\"message\":" + json::quote(message);
	if (!data.empty()) out += ",\"data\":" + data;
	return out + "}";
}
std::string tool_error(const std::string &message)
{
	return "{\"content\":[{\"text\":" + json::quote(message) + ",\"type\":\"text\"}],\"isError\":true}";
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

void mcp_handler(http::Request &req, http::Response &res, std::uint64_t ticket)
{
	// ShouldBindJSON into jsonRPCRequest: the first JSON value of the body; jsonrpc and method strings, id and params
	// raw. A type error still leaves the id read.
	Value msg;
	auto perr = json::parse_first(req.body, msg);
	std::string id_raw;
	bool ok = !perr && (msg.is_object() || msg.is_null());
	std::string version, method;
	const Value *params = nullptr;
	if (!perr && msg.is_object())
		for (const auto &[k, x] : msg.obj) {
			std::string n = json::to_lower(k);
			if (n == "jsonrpc" || n == "method") {
				if (x.is_null()) continue;
				if (!x.is_string()) ok = false;
				else (n == "jsonrpc" ? version : method) = x.str;
			} else if (n == "params") {
				params = &x;
			} else if (n == "id") {
				id_raw = json::compact(req.body.substr(x.offset, x.end - x.offset));
			}
		}
	if (!ok) return res.json(400, rpc_response(perr ? std::string() : id_raw, {}, rpc_error(-32700, "parse error")));
	if (version != "2.0") return res.json(200, rpc_response(id_raw, {}, rpc_error(-32600, "invalid request: jsonrpc must be 2.0")));
	auto *text = platform().text;
	bool text_on = text && text->read_text && text->text_available && text->text_available();
	if (method == "initialize")
		return res.json(200, rpc_response(id_raw, R"({"capabilities":{"tools":{}},"protocolVersion":"2024-11-05","serverInfo":{"name":"nanokvm","version":"1.0.0"}})"));
	if (method == "ping") return res.json(200, rpc_response(id_raw, "{}"));
	if (method == "tools/list") {
		std::string list = tool_definitions_all;
		std::string tools = text_on ? list + "," + tool_definition_text : list + "]";
		return res.json(200, rpc_response(id_raw, "{\"tools\":" + tools + "}"));
	}
	if (method != "tools/call")
		return res.json(200, rpc_response(id_raw, {}, rpc_error(-32601, "method not found: " + method)));
	// json.Unmarshal of the params: absent fails, null leaves the name empty.
	std::string name;
	const Value *args = nullptr;
	bool params_ok = params && (params->is_object() || params->is_null());
	if (params_ok && params->is_object())
		for (const auto &[k, x] : params->obj) {
			std::string n = json::to_lower(k);
			if (n == "name") {
				if (x.is_string()) name = x.str;
				else if (!x.is_null()) params_ok = false;
			} else if (n == "arguments") {
				args = &x;
			}
		}
	if (!params_ok) return res.json(200, rpc_response(id_raw, {}, rpc_error(-32602, "invalid params")));
	auto session_id_of = [&] {
		std::string id = session_header_value(req);
		return id.empty() ? lock_get_owner() : id;
	};
	// A tool call belongs to the prompt that was running when its request arrived (ticket): admitted while that run
	// still takes calls, taking a step of its limit, and holding the agent until the call returns.
	std::unique_ptr<ToolRun> run;
	const char *run_ended = "the prompt this call belongs to has ended";
	if (name == "kvm_screenshot" || name == "kvm_screen_text" || name == "kvm_actions") {
		std::string why;
		run = admit_tool(session_id_of(), ticket, why);
		if (!run) return res.json(200, rpc_response(id_raw, tool_error(why)));
	}
	if (name == "kvm_screenshot") {
		ScreenshotQuery q;
		q.format = "base64";
		// json.Unmarshal skips a field it cannot set and sets the others.
		if (args && args->is_object())
			for (const auto &[k, x] : args->obj) {
				std::string n = json::to_lower(k);
				std::uint16_t *t = n == "width" ? &q.width : n == "height" ? &q.height : n == "quality" ? &q.quality : nullptr;
				if (!t || x.is_null()) continue;
				if (x.is_number() && x.num >= 0 && x.num <= 65535 && x.str.find_first_of(".eE") == std::string::npos)
					*t = static_cast<std::uint16_t>(x.num);
			}
		// The run's end (also the server stopping) cancels the capture's waits.
		auto cancel = std::make_shared<control::Cancel>();
		if (!run->add_read(cancel)) return res.json(200, rpc_response(id_raw, tool_error(run_ended)));
		std::string data;
		Meta meta;
		if (auto e = capture_screenshot(*cancel, q, data, meta)) return res.json(200, rpc_response(id_raw, tool_error(e->message)));
		// The run ended meanwhile: its picture goes neither to the page nor to the agent.
		if (cancel->cancelled()) return res.json(200, rpc_response(id_raw, tool_error(run_ended)));
		std::string b64 = base64::encode(data);
		std::string sid;
		std::optional<Error> serr;
		if (auto session = active_session(req, sid, serr)) {
			std::shared_ptr<Link> down;
			{
				std::lock_guard lock(sessions_mu);
				down = session->downstream;
			}
			if (down) {
				Value payload = Value::object();
				payload.set("content", Value::string("screenshot captured"));
				payload.set("image_base64", Value::string(b64));
				payload.set("mime_type", Value::string("image/jpeg"));
				if (!down->send_text(gateway_message("observation", new_uuid(), sid, now_ms(), payload)))
					log::warn("failed to deliver the agent observation message");
			}
		}
		std::string result = "{\"content\":[{\"text\":\"screenshot captured\",\"type\":\"text\"},{\"data\":" + json::quote(b64) +
		                     ",\"mimeType\":\"image/jpeg\",\"type\":\"image\"}],\"meta\":{\"capture_height\":" + std::to_string(meta.capture_height) +
		                     ",\"capture_width\":" + std::to_string(meta.capture_width) + ",\"source_height\":" + std::to_string(meta.source_height) +
		                     ",\"source_width\":" + std::to_string(meta.source_width) + "}}";
		return res.json(200, rpc_response(id_raw, result));
	}
	if (name == "kvm_screen_text") {
		if (!text || !text->read_text) return res.json(200, rpc_response(id_raw, tool_error("reading the screen text needs the models of a language (Settings > AI > Text recognition)")));
		std::string language;
		std::optional<mcp::ScreenBox> area;
		if (args && !args->is_null()) {
			bool good = args->is_object();
			if (good)
				for (const auto &[k, x] : args->obj) {
					std::string n = json::to_lower(k);
					if (n == "language") {
						if (x.is_string()) language = x.str;
						else if (!x.is_null()) good = false;
					} else if (n == "area") {
						if (x.is_null()) {
							area.reset();
							continue;
						}
						if (!x.is_object()) {
							good = false;
							continue;
						}
						mcp::ScreenBox b = area ? *area : mcp::ScreenBox{};
						for (const auto &[f, y] : x.obj) {
							std::string m = json::to_lower(f);
							double *t = m == "x" ? &b.x : m == "y" ? &b.y : m == "w" ? &b.w : m == "h" ? &b.h : nullptr;
							if (!t || y.is_null()) continue;
							if (!y.is_number()) good = false;
							else *t = y.num;
						}
						area = b;
					}
				}
			if (!good) return res.json(200, rpc_response(id_raw, tool_error("invalid screen text arguments")));
		}
		if (area && (area->x < 0 || area->y < 0 || area->w <= 0 || area->h <= 0 || area->x + area->w > 1 || area->y + area->h > 1))
			return res.json(200, rpc_response(id_raw, tool_error("area must be non-empty and lie within the screen")));
		mcp::ScreenText t;
		std::string error;
		if (!text->read_text(language, area, t, error)) return res.json(200, rpc_response(id_raw, tool_error(error)));
		Value out = Value::object();
		out.set("ok", Value::boolean(true));
		out.set("language", Value::string(t.language));
		out.set("width", Value::number(t.width));
		out.set("height", Value::number(t.height));
		out.set("text", Value::string(t.text));
		Value pieces = Value::array();
		for (const auto &p : t.pieces) {
			Value box = Value::object();
			box.set("x", Value::number(p.box.x));
			box.set("y", Value::number(p.box.y));
			box.set("w", Value::number(p.box.w));
			box.set("h", Value::number(p.box.h));
			Value piece = Value::object();
			piece.set("text", Value::string(p.text));
			piece.set("score", Value::number(p.score));
			piece.set("box", box);
			pieces.arr.push_back(piece);
		}
		out.set("pieces", t.pieces_null && t.pieces.empty() ? Value::null() : pieces);
		// ScreenTextResult in field order (embedded ScreenText after ok).
		std::string body = json::marshal(out);
		return res.json(200, rpc_response(id_raw, "{\"content\":[{\"text\":" + json::quote(body) + ",\"type\":\"text\"}]}"));
	}
	if (name == "kvm_actions") {
		Error err;
		auto hold = acquire_control(err);
		if (!hold) {
			std::string error;
			auto status = control::mode_status(&error);
			std::string mode = error.empty() ? control::mode_name(status.mode) : "";
			bool transitioning = error.empty() && status.transitioning;
			std::string data = "{\"control_mode\":" + json::quote(mode) + ",\"reason\":" + json::quote(err.code) +
			                   ",\"transitioning\":" + (transitioning ? "true" : "false") + "}";
			return res.json(200, rpc_response(id_raw, {}, rpc_error(-32003, err.message, data)));
		}
		auto op = begin_operation(true);
		if (!run->add_operation(op->cancel)) return res.json(200, rpc_response(id_raw, tool_error(run_ended)));
		std::vector<Action> list;
		bool good = args && args->is_object();
		if (good) {
			for (const auto &[k, x] : args->obj) {
				if (json::to_lower(k) != "actions") continue;
				list.clear();
				if (x.is_null()) continue;
				if (!x.is_array()) {
					good = false;
					continue;
				}
				for (const auto &item : x.arr) {
					Action a;
					if (!decode_action(item, a)) good = false;
					list.push_back(a);
				}
			}
		} else if (args && args->is_null()) {
			good = true;
		}
		if (!good) return res.json(200, rpc_response(id_raw, tool_error("invalid actions payload")));
		if (list.empty()) return res.json(200, rpc_response(id_raw, tool_error("empty actions array")));
		// The page's overlay follows the pointer actions.
		std::string sid;
		std::optional<Error> serr;
		if (auto session = active_session(req, sid, serr)) {
			std::shared_ptr<Link> down;
			{
				std::lock_guard lock(sessions_mu);
				down = session->downstream;
			}
			for (const auto &a : list) {
				std::optional<double> x = a.x, y = a.y;
				if ((!x || !y) && a.to) x = a.to->x, y = a.to->y;
				if (!down || !x || !y) continue;
				Value payload = Value::object();
				payload.set("action", Value::string(a.action));
				payload.set("x", Value::number(*x));
				payload.set("y", Value::number(*y));
				down->send_text(gateway_message("tool.action", new_uuid(), sid, now_ms(), payload));
			}
		}
		std::string result;
		hid_operation = op->cancel;
		hid_run = run.get();
		auto e = execute_actions(*op->cancel, session_id_of(), list, result);
		hid_operation = nullptr;
		hid_run = nullptr;
		if (e) return res.json(200, rpc_response(id_raw, tool_error(e->message)));
		return res.json(200, rpc_response(id_raw, "{\"content\":[{\"text\":" + json::quote(result) + ",\"type\":\"text\"}]}"));
	}
	return res.json(200, rpc_response(id_raw, {}, rpc_error(-32602, "unknown tool: " + name)));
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
