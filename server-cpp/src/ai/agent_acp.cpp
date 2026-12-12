// The agent of one chat: `zeroclaw acp` on standard input and output, the Agent Client Protocol (JSON-RPC, one
// message a line). The process starts at the chat's first prompt (initialize, then session/load of the chat's
// earlier ZeroClaw session, else session/new) and stops when the chat closes or no prompt came for idle_exit.
//
// The web page's messages: message.send {content, max_runtime_ms, max_steps} (a prompt; prompts queue while one
// runs; a run longer than max_runtime_ms, at most 30 minutes, is cancelled) and message.cancel. A cancelled run that
// has not ended cancel_grace later stops its process.
// The relay's messages to it: typing.start and typing.stop around each prompt (the run), message.create
// {content} for each piece of the agent's text (a piece ends where the agent calls a tool), tool.call {name,
// input} for each tool call, error {code, message}. Screenshots reach the page from the MCP handler (agent.cpp).
// The agent's permission requests are refused: its only tools are the NanoKVM's MCP tools, approved in its
// configuration. A tool the administrator set to ask first (ai/tools.hpp) is the server's to ask about: tool.confirm
// {id, name, input, timeout_ms} to the page, tool.answer {id, decision: once | chat | deny} back, and tool.confirmed
// {id, decision} when the question is settled (also by the run's end or by confirm_wait).
//
// Each prompt is a run with a number of its own. A tool call is admitted only for the run that was open when its
// request arrived (run_ticket, admit_tool): it takes a step of the run's step limit and holds the agent until it
// returns. Ending a run (its reply, a cancel, a limit, a stopped process) closes it to tool calls, cancels the
// operations its calls registered and waits for those calls to return; the keys and buttons are released only if a
// call of the run sent input. A call that has not returned keeps the next prompt waiting. An agent is finished
// when its process has exited, no tool call is left and its files are cleaned; a new chat connection waits for
// every earlier agent to be finished and registers its own in the same step (open_agent), and new model settings
// retire every agent that is not finished (restart_agents). A closed chat gives up the input (input_free) once its
// run's calls are over and its keys are released: the session lock goes to the next chat only then. Each step that writes to the process gives up after write_timeout, and a write that
// failed retires the process: the stream may end mid-message.

#include "ai/agent_internal.hpp"

#include "ai/files.hpp"
#include "common/log.hpp"
#include "common/process.hpp"

#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <csignal>
#include <deque>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <openssl/rand.h>
#include <optional>
#include <poll.h>
#include <set>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace nkos::ai::agent {

using json::Value;

namespace {

constexpr auto idle_exit = std::chrono::minutes(10);
constexpr auto start_timeout = std::chrono::seconds(60);
constexpr auto kill_after = std::chrono::seconds(3);
constexpr auto write_timeout = std::chrono::seconds(5);
constexpr auto cancel_grace = std::chrono::seconds(30);
constexpr auto tools_drain = std::chrono::seconds(5);
constexpr auto finish_wait = std::chrono::seconds(10);
constexpr auto confirm_wait = std::chrono::seconds(120);
constexpr std::size_t max_line = 16u << 20;
constexpr std::size_t max_queued_prompts = 8;
constexpr long long max_runtime_ms = 30 * 60 * 1000;

struct Prompt {
	std::string text;
	std::chrono::milliseconds limit;
	int max_steps = 0;  // 0: ZeroClaw's own limit (max_tool_iterations)
};

std::string uuid()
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

long long now_ms() { return std::chrono::duration_cast<std::chrono::milliseconds>(WallClock::now().time_since_epoch()).count(); }

std::string text_of(const Value *v) { return v && v->is_string() ? v->str : std::string(); }

struct Reply {
	bool done = false, failed = false;
	Value result;
	int code = 0;
	std::string message;
};

struct State {
	std::string chat;
	std::function<void(const std::string &)> emit;
	std::function<void(bool released)> input_free;  // called once, when the closed chat gives up the input

	std::mutex mu;
	std::condition_variable cv;
	bool closed = false;    // the chat closed: the worker tears down
	bool finished = false;  // process exited, input released and files cleaned
	std::deque<Prompt> prompts;
	bool cancel = false;  // the page cancelled the running prompt
	// The worker has taken a prompt and has not reported it over (typing.stop) yet.
	bool running = false;

	// The running prompt: its number while it takes tool calls (0: none does), the calls that have not returned
	// (of this run or an earlier one) and how many of them send input, the operations they registered, its steps
	// and step limit, why it is being stopped ("" while it runs).
	std::uint64_t open_run = 0;
	int inflight = 0, input_calls = 0;
	std::vector<std::weak_ptr<input::control::Cancel>> run_ops;
	// The tools that ask first: the confirmations the page has not answered yet (by their id), and the tools the
	// user allowed for the rest of this connection of the chat.
	struct Confirm {
		bool answered = false;
		std::string decision;  // once, chat or deny
	};
	std::map<std::string, Confirm> confirms;
	std::set<std::string> approved;

	// The agent's hold of the input: the devices a call wrote to that are not released yet (bits 1 << HidDevice);
	// the release is being written (the mutex is not held meanwhile). The input is the chat's to give up only
	// when neither is set and no input call is in flight. release_unconfirmed: a release whose result was not
	// "written" since the chat opened.
	unsigned input_used = 0;
	bool releasing = false, release_unconfirmed = false;
	int steps = 0, max_steps = 0;
	std::string stop_reason;

	// The process (generation counts the processes; a reader of an older one changes nothing).
	unsigned generation = 0;
	pid_t pid = -1;
	bool alive = false;
	int in = -1;  // its standard input
	std::string stderr_tail;
	std::string session;  // ZeroClaw's session id
	long next_id = 1;
	std::map<long, Reply> replies;
	bool loading = false;  // session/load replays the history as updates: not for the page

	// The running prompt's text: the piece since the last tool call and all of it.
	std::string piece, all;

	std::mutex write_mu;
};

// The agents that are not finished.
std::mutex agents_mu;
std::condition_variable agents_cv;
std::set<std::shared_ptr<State>> agents;
bool sealed = false;  // the server stops: no agent registers any more
// Run numbers: one sequence for every agent, so a number never names a run of another agent of the chat.
std::atomic<std::uint64_t> run_counter{0};

void send(State &s, const std::string &type, Value payload, const std::string &id = {})
{
	std::string out = "{\"type\":" + json::quote(type);
	out += ",\"id\":" + json::quote(id.empty() ? uuid() : id);
	out += ",\"session_id\":" + json::quote(s.chat) + ",\"timestamp\":" + std::to_string(now_ms());
	if (payload.is_object() && !payload.obj.empty()) out += ",\"payload\":" + json::marshal(payload);
	if (s.emit) s.emit(out + "}");
}

void send_error(State &s, const std::string &code, const std::string &message)
{
	Value p = Value::object();
	p.set("code", Value::string(code));
	p.set("message", Value::string(message));
	std::string out = "{\"type\":\"error\",\"session_id\":" + json::quote(s.chat) + ",\"code\":" + json::quote(code) +
	                  ",\"message\":" + json::quote(message) + ",\"payload\":" + json::marshal(p) + "}";
	if (s.emit) s.emit(out);
}

// Sends the piece of text gathered since the last tool call (s.mu held).
void flush_piece(State &s)
{
	std::string text = json::trim_space(s.piece);
	s.piece.clear();
	if (text.empty()) return;
	if (!s.all.empty()) s.all += "\n\n";
	s.all += text;
	Value p = Value::object();
	p.set("content", Value::string(text));
	send(s, "message.create", p);
}

// Writes a line to the process of generation (write_mu, then mu: the descriptor is the one of that process). The
// pipe is non-blocking: a process that stops reading holds write_mu for write_timeout at most. false: not written,
// or only in part.
bool write_line(State &s, unsigned generation, const std::string &line)
{
	std::lock_guard wlock(s.write_mu);
	int fd;
	{
		std::lock_guard lock(s.mu);
		if (generation != s.generation || s.in < 0) return false;
		fd = s.in;
	}
	std::string data = line + "\n";
	std::size_t off = 0;
	auto deadline = std::chrono::steady_clock::now() + write_timeout;
	while (off < data.size()) {
		ssize_t n = ::write(fd, data.data() + off, data.size() - off);
		if (n < 0 && errno == EINTR) continue;
		if (n < 0 && errno == EAGAIN) {
			auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
			if (left <= 0) {
				log::warn("agent chat {}: the agent does not read its input", s.chat);
				return false;
			}
			pollfd p{fd, POLLOUT, 0};
			::poll(&p, 1, static_cast<int>(left));
			continue;
		}
		if (n <= 0) return false;
		off += static_cast<std::size_t>(n);
	}
	return true;
}

// Closes the process's standard input (write_mu, then mu; neither held by the caller).
void close_input(State &s, unsigned generation)
{
	std::lock_guard wlock(s.write_mu);
	std::lock_guard lock(s.mu);
	if (generation != s.generation || s.in < 0) return;
	::close(s.in);
	s.in = -1;
}

// Stops the process of generation: its standard input closes (ZeroClaw then exits), SIGKILL after kill_after. The
// kill deadline runs on its own, whatever closing the input waits for. Neither lock held by the caller.
void stop_process(const std::shared_ptr<State> &s, unsigned generation)
{
	{
		std::lock_guard lock(s->mu);
		if (!s->alive || s->generation != generation) return;
	}
	std::thread([s, generation] {
		std::unique_lock lock(s->mu);
		if (s->cv.wait_for(lock, kill_after, [&] { return !s->alive || s->generation != generation; })) return;
		::kill(s->pid, SIGKILL);
	}).detach();
	close_input(*s, generation);
}

// One update of the running prompt (s.mu held).
void on_update(State &s, const Value &update)
{
	if (s.loading) return;
	std::string kind = text_of(update.get("sessionUpdate"));
	if (kind == "agent_message_chunk") {
		if (const Value *c = update.get("content"); c && c->is_object()) s.piece += text_of(c->get("text"));
	} else if (kind == "tool_call" && text_of(update.get("kind")) != "think") {
		// ("think": ZeroClaw's own marks, such as turn-cancelled, not tools; the steps are taken at admit_tool)
		flush_piece(s);
		Value p = Value::object();
		std::string name = text_of(update.get("name"));
		if (name.empty()) name = text_of(update.get("title"));
		p.set("name", Value::string(name));
		if (const Value *input = update.get("rawInput")) {
			Value shown = *input;
			// What is typed into the host's console is not for the chat's status line or the overlay on the
			// remote screen: the console may be at a password prompt.
			// The page is told only whether the call types at all (text, or a bare Enter) or just reads.
			if (name.ends_with("serial_console") && shown.is_object()) {
				const Value *text = shown.get("text"), *enter = shown.get("enter");
				bool typed = text && text->is_string() && !text->str.empty();
				shown.set("sends", Value::boolean(typed || (enter && enter->is_bool() && enter->b)));
				shown.erase("text");
			}
			p.set("input", shown);
		}
		send(s, "tool.call", p, text_of(update.get("toolCallId")));
	}
}

// A message of the agent.
void on_line(const std::shared_ptr<State> &s, unsigned generation, const std::string &line)
{
	Value msg;
	if (json::parse(line, msg) || !msg.is_object()) return;
	std::string method = text_of(msg.get("method"));
	const Value *id = msg.get("id");
	if (!method.empty() && id && !id->is_null()) {
		// A request of the agent: permission requests are refused, anything else is not offered.
		std::string id_raw = json::marshal(*id);
		std::string answer = method == "session/request_permission"
		                         ? "{\"jsonrpc\":\"2.0\",\"id\":" + id_raw + ",\"result\":{\"outcome\":{\"outcome\":\"selected\",\"optionId\":\"reject-once\"}}}"
		                         : "{\"jsonrpc\":\"2.0\",\"id\":" + id_raw + ",\"error\":{\"code\":-32601,\"message\":\"method not found\"}}";
		if (method == "session/request_permission") log::warn("agent chat {}: refused a permission request", s->chat);
		if (!write_line(*s, generation, answer)) stop_process(s, generation);
		return;
	}
	std::lock_guard lock(s->mu);
	if (generation != s->generation) return;
	if (method == "session/update") {
		if (const Value *params = msg.get("params"); params && params->is_object())
			if (const Value *update = params->get("update"); update && update->is_object()) on_update(*s, *update);
		return;
	}
	if (!method.empty() || !id || !id->is_number()) return;
	auto it = s->replies.find(static_cast<long>(id->num));
	if (it == s->replies.end()) return;
	Reply &r = it->second;
	r.done = true;
	if (const Value *e = msg.get("error"); e && e->is_object()) {
		r.failed = true;
		if (const Value *c = e->get("code"); c && c->is_number()) r.code = static_cast<int>(c->num);
		r.message = text_of(e->get("message"));
	} else if (const Value *result = msg.get("result")) {
		r.result = *result;
	}
	s->cv.notify_all();
}

void reader(std::shared_ptr<State> s, unsigned generation, int out, pid_t pid)
{
	std::string buf;
	char chunk[65536];
	bool overflow = false;
	for (;;) {
		ssize_t n = ::read(out, chunk, sizeof chunk);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		buf.append(chunk, static_cast<std::size_t>(n));
		std::size_t start = 0;
		for (auto nl = buf.find('\n'); nl != std::string::npos; nl = buf.find('\n', start)) {
			on_line(s, generation, buf.substr(start, nl - start));
			start = nl + 1;
		}
		buf.erase(0, start);
		if (buf.size() > max_line) {
			overflow = true;
			break;
		}
	}
	::close(out);
	if (overflow) {
		log::warn("agent chat {}: a message of the agent exceeds {} bytes", s->chat, max_line);
		::kill(pid, SIGKILL);
	}
	// Waited for without reaping: the process id stays the agent's until alive is false (kill checks it).
	siginfo_t info{};
	while (::waitid(P_PID, static_cast<id_t>(pid), &info, WEXITED | WNOWAIT) < 0 && errno == EINTR) {
	}
	close_input(*s, generation);
	{
		std::lock_guard lock(s->mu);
		if (generation == s->generation) {
			s->alive = false;
			s->cv.notify_all();
		}
	}
	::waitpid(pid, nullptr, 0);
}

void drain_stderr(std::shared_ptr<State> s, unsigned generation, int err)
{
	char chunk[4096];
	for (;;) {
		ssize_t n = ::read(err, chunk, sizeof chunk);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		std::lock_guard lock(s->mu);
		if (generation != s->generation) continue;
		s->stderr_tail.append(chunk, static_cast<std::size_t>(n));
		if (s->stderr_tail.size() > 4096) s->stderr_tail.erase(0, s->stderr_tail.size() - 4096);
	}
	::close(err);
}

// Closes the running prompt to tool calls and cancels the operations its calls registered (s.mu held).
void close_run(State &s, const char *cause)
{
	s.open_run = 0;
	for (auto &w : s.run_ops)
		if (auto op = w.lock()) op->cancel(cause);
	s.run_ops.clear();
}

// Releases the devices the run's calls wrote to since the last release, and waits for the result (s.mu held
// through lock; not held during the release, which releasing covers). Not while a call that sends input is still
// in flight: its own cleanup comes first, and the release is then due (input_used stays). A release that is not
// confirmed is told to the page and remembered for the handoff; the HID writer owes it from then on.
void release_input(const std::shared_ptr<State> &s, std::unique_lock<std::mutex> &lock)
{
	if (!s->input_used || s->input_calls > 0 || s->releasing) return;
	unsigned devices = s->input_used;
	s->input_used = 0;
	s->releasing = true;
	lock.unlock();
	std::string error = release_agent_input(devices);
	lock.lock();
	s->releasing = false;
	if (!error.empty()) {
		s->release_unconfirmed = true;
		log::error("agent chat {}: {}", s->chat, error);
		send_error(*s, "INPUT_RELEASE_UNCONFIRMED", "a key or button the agent pressed may still be held: " + error);
	}
	s->cv.notify_all();
}

// The closed chat's input is free (s.mu held through lock): told once.
void tell_input_free(const std::shared_ptr<State> &s, std::unique_lock<std::mutex> &lock)
{
	auto fn = std::move(s->input_free);
	s->input_free = nullptr;
	if (!fn) return;
	bool released = !s->release_unconfirmed;
	lock.unlock();
	fn(released);
	// What the function holds goes while the lock is free: it may be the last holder of the chat's connection
	// and, through it, of this agent, whose destructor takes the lock.
	fn = nullptr;
	lock.lock();
}

// The closed chat gives up the input (s.mu held through lock): its run is closed to tool calls, every call that
// sends input has returned (its own cleanup included; such a call ends within its 35 s limit), and the release is
// written. Until then the session lock stays with this chat. A call that only reads does not hold the input.
void give_up_input(const std::shared_ptr<State> &s, std::unique_lock<std::mutex> &lock)
{
	close_run(*s, "agent chat closed");
	if (!s->input_free) return;
	if (s->input_calls > 0) log::info("agent chat {}: the input is kept until a tool call that sends input returns", s->chat);
	// (releasing: restart_agents may be releasing from its thread)
	s->cv.wait(lock, [&] { return s->input_calls == 0 && !s->releasing; });
	release_input(s, lock);
	tell_input_free(s, lock);
}

// Ends the running prompt's tools: closes it to tool calls, cancels their operations, waits tools_drain for the
// calls to return and releases the input a call used (s.mu held through lock). false when a call has not returned:
// its operation is cancelled, so the writer drops what it still sends, and the release waits for it if it sends
// input.
bool drain_tools(const std::shared_ptr<State> &s, std::unique_lock<std::mutex> &lock)
{
	close_run(*s, "agent run ended");
	if (s->closed) give_up_input(s, lock);
	bool drained = s->cv.wait_for(lock, tools_drain, [&] { return s->inflight == 0; });
	if (!drained) log::warn("agent chat {}: a tool call of the ended run has not returned", s->chat);
	release_input(s, lock);
	return drained;
}


// Waits until the process of generation is gone, at most kill_after and a second (s.mu held through lock); false
// when it is still there.
bool wait_exit(const std::shared_ptr<State> &s, std::unique_lock<std::mutex> &lock, unsigned generation)
{
	return s->cv.wait_for(lock, kill_after + std::chrono::seconds(1), [&] { return !s->alive || s->generation != generation; });
}

// Ends the running prompt's tools and stops the process, and waits for both (s.mu held through lock); false when
// a tool call or the process is still there.
bool retire(const std::shared_ptr<State> &s, std::unique_lock<std::mutex> &lock)
{
	bool drained = drain_tools(s, lock);
	if (!s->alive) return drained;
	unsigned generation = s->generation;
	lock.unlock();
	stop_process(s, generation);
	lock.lock();
	return wait_exit(s, lock, generation) && drained;
}

// Sends a request and waits for its reply (s.mu held through lock). false when the process is gone, closed or the
// timeout passed (r.message says which); a failed write retires the process. run: a prompt's run, cancelled
// (session/cancel) when the page cancels it, when it exceeds run_limit or its step limit; if its reply has not come
// cancel_grace later, the run's tools are drained and the process is stopped and waited for.
bool request(const std::shared_ptr<State> &s, std::unique_lock<std::mutex> &lock, const std::string &method, Value params, Reply &r,
             std::chrono::milliseconds timeout = std::chrono::milliseconds::zero(), bool run = false,
             std::chrono::milliseconds run_limit = std::chrono::milliseconds::zero())
{
	if (!s->alive) {
		r.message = "the agent is not running";
		return false;
	}
	long id = s->next_id++;
	s->replies[id] = {};
	unsigned generation = s->generation;
	std::string line = "{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(id) + ",\"method\":" + json::quote(method) + ",\"params\":" + json::marshal(params) + "}";
	lock.unlock();
	bool written = write_line(*s, generation, line);
	if (!written) stop_process(s, generation);
	lock.lock();
	auto done = [&] { return s->replies[id].done || s->generation != generation || !s->alive || s->closed; };
	bool in_time = true, retired = false;
	if (written && run) {
		auto start = std::chrono::steady_clock::now();
		std::optional<std::chrono::steady_clock::time_point> kill_at;
		for (;;) {
			auto now = std::chrono::steady_clock::now();
			if (!kill_at && run_limit.count() > 0 && now >= start + run_limit && s->stop_reason.empty())
				s->stop_reason = "the run exceeded its time limit of " + std::to_string(run_limit.count() / 1000) + " s";
			if (!kill_at && (s->cancel || !s->stop_reason.empty())) {
				if (!s->stop_reason.empty()) log::warn("agent chat {}: {}, it is cancelled", s->chat, s->stop_reason);
				// No new tool call of this run; the ones running are cancelled.
				close_run(*s, "agent run cancelled");
				std::string note = "{\"jsonrpc\":\"2.0\",\"method\":\"session/cancel\",\"params\":{\"sessionId\":" + json::quote(s->session) + "}}";
				kill_at = now + cancel_grace;
				lock.unlock();
				if (!write_line(*s, generation, note)) stop_process(s, generation);
				lock.lock();
				continue;
			}
			if (done()) break;
			if (kill_at && now >= *kill_at) {
				// The run did not end: its tools and process go; the chat waits for both.
				log::warn("agent chat {}: the cancelled run did not end, its agent is stopped", s->chat);
				retire(s, lock);
				retired = true;
				break;
			}
			s->cv.wait_for(lock, std::chrono::seconds(1),
			               [&] { return done() || (!kill_at && (s->cancel || !s->stop_reason.empty())); });
		}
	} else if (written) {
		if (timeout.count() > 0) in_time = s->cv.wait_for(lock, timeout, done);
		else s->cv.wait(lock, done);
	}
	r = s->replies[id];
	s->replies.erase(id);
	if (r.done) return true;
	if (retired) {
		r.message = "the cancelled run did not end; its agent was stopped";
	} else if (!written) {
		r.message = "the agent does not read its input; it was stopped";
	} else if (!s->alive || s->generation != generation) {
		std::string tail = json::trim_space(s->stderr_tail);
		if (auto nl = tail.rfind('\n'); nl != std::string::npos) tail = tail.substr(nl + 1);
		r.message = "the agent stopped" + (tail.empty() ? std::string() : ": " + tail);
	} else if (s->closed) {
		r.message = "the chat closed";
	} else if (!in_time) {
		r.message = method + " timed out";
	}
	return false;
}

// Starts the process and opens the chat's session (s.mu held through lock). "" or the error.
std::string start_process(const std::shared_ptr<State> &s, std::unique_lock<std::mutex> &lock)
{
	std::string error;
	Settings settings = load_settings(error);
	if (!error.empty()) return error;
	if (!model_configured(settings)) return "the AI model is not configured";
	if (::access(binary_path.c_str(), X_OK) != 0) return "ZeroClaw is not installed";
	std::vector<std::string> env;
	if (auto e = prepare_agent(s->chat, settings, env); !e.empty()) return e;
	env.push_back("PATH=/usr/sbin:/usr/bin:/sbin:/bin");
	env.push_back("LANG=C.UTF-8");
	int in[2], out[2], err[2];
	if (::pipe2(in, O_CLOEXEC) != 0) return "pipe: " + errno_text(errno);
	::fcntl(in[1], F_SETFL, ::fcntl(in[1], F_GETFL) | O_NONBLOCK);
	if (::pipe2(out, O_CLOEXEC) != 0) {
		::close(in[0]), ::close(in[1]);
		return "pipe: " + errno_text(errno);
	}
	if (::pipe2(err, O_CLOEXEC) != 0) {
		::close(in[0]), ::close(in[1]), ::close(out[0]), ::close(out[1]);
		return "pipe: " + errno_text(errno);
	}
	std::vector<char *> envp;
	for (auto &e : env) envp.push_back(e.data());
	envp.push_back(nullptr);
	std::string path = binary_path;
	char arg0[] = "zeroclaw", arg1[] = "acp";
	char *argv[] = {arg0, arg1, nullptr};
	pid_t pid = ::fork();
	if (pid < 0) {
		for (int fd : {in[0], in[1], out[0], out[1], err[0], err[1]}) ::close(fd);
		return "fork: " + errno_text(errno);
	}
	if (pid == 0) {
		::prctl(PR_SET_PDEATHSIG, SIGKILL);
		::dup2(in[0], 0);
		::dup2(out[1], 1);
		::dup2(err[1], 2);
		process::cloexec_inherited();
		sigset_t none;
		sigemptyset(&none);
		::sigprocmask(SIG_SETMASK, &none, nullptr);
		::signal(SIGPIPE, SIG_DFL);
		::execve(path.c_str(), argv, envp.data());
		::_exit(127);
	}
	::close(in[0]);
	::close(out[1]);
	::close(err[1]);
	s->generation++;
	s->pid = pid;
	s->alive = true;
	s->in = in[1];
	s->stderr_tail.clear();
	s->replies.clear();
	std::thread(reader, s, s->generation, out[0], pid).detach();
	std::thread(drain_stderr, s, s->generation, err[0]).detach();

	Reply r;
	Value init = Value::object();
	init.set("protocolVersion", Value::number(1));
	init.set("clientCapabilities", Value::object());
	if (!request(s, lock, "initialize", init, r, start_timeout) || r.failed) return "initialize: " + r.message;
	std::string chat_error;
	auto chat = load_chat(s->chat, chat_error);
	std::string earlier = chat ? chat->acp_session : std::string();
	if (!earlier.empty()) {
		Value load = Value::object();
		load.set("sessionId", Value::string(earlier));
		load.set("agentAlias", Value::string("kvm"));
		load.set("mcpServers", Value::array());
		s->loading = true;
		bool ok = request(s, lock, "session/load", load, r, start_timeout) && !r.failed;
		s->loading = false;
		if (ok) {
			s->session = earlier;
			return {};
		}
		if (!s->alive) return "session/load: " + r.message;
		log::warn("agent chat {}: its earlier session did not load ({}), a new one starts", s->chat, r.message);
	}
	Value fresh = Value::object();
	fresh.set("agentAlias", Value::string("kvm"));
	if (!request(s, lock, "session/new", fresh, r, start_timeout) || r.failed) return "session/new: " + r.message;
	s->session = text_of(r.result.get("sessionId"));
	if (s->session.empty()) return "session/new returned no session";
	std::string id = s->session, chat_id = s->chat;
	lock.unlock();
	chat_set_acp_session(chat_id, id);
	lock.lock();
	return {};
}

// One prompt, from typing.start to typing.stop (s.mu held through lock).
void run_prompt(const std::shared_ptr<State> &s, std::unique_lock<std::mutex> &lock, const Prompt &prompt)
{
	const std::string &text = prompt.text;
	send(*s, "typing.start", Value::object());
	s->piece.clear();
	s->all.clear();
	s->cancel = false;
	s->steps = 0;
	s->max_steps = prompt.max_steps;
	s->stop_reason.clear();
	// A tool call of an earlier run that has not returned still holds the agent: this prompt waits for it (a call
	// ends by itself: an input operation within 35 s, a screen read within its own limit).
	if (s->inflight > 0) {
		log::warn("agent chat {}: the prompt waits for a tool call of the previous run", s->chat);
		s->cv.wait(lock, [&] { return s->inflight == 0 || s->closed || s->cancel; });
		release_input(s, lock);
		if (s->closed || s->cancel) {
			send(*s, "typing.stop", Value::object());
			return;
		}
	}
	std::string chat = s->chat;
	lock.unlock();
	// The chats are kept on the root file system: a new one is not started without room for it, and when it is,
	// the oldest ones beyond the limits make way.
	std::string chat_error, space_error, space_code = "STORAGE_FULL";
	if (!load_chat(chat, chat_error) && chat_error.empty()) space_error = chat_space_error();
	// Only a chat that was saved makes the older ones go: one that could not be is not there to count.
	if (space_error.empty()) {
		std::string save_error;
		auto saved = chat_append(chat, "user", text, &save_error);
		if (saved == ChatAppend::created) prune_chats();
		if (saved == ChatAppend::failed) space_code = "CHAT_NOT_SAVED", space_error = "the chat could not be saved: " + save_error;
	}
	lock.lock();
	if (!space_error.empty()) {
		log::warn("agent chat {}: {}", chat, space_error);
		send_error(*s, space_code, space_error);
		send(*s, "typing.stop", Value::object());
		return;
	}
	if (!s->alive) {
		if (auto e = start_process(s, lock); !e.empty()) {
			log::warn("agent chat {}: {}", chat, e);
			send_error(*s, code_runtime_unavailable, e);
			if (s->alive) {
				unsigned generation = s->generation;
				lock.unlock();
				stop_process(s, generation);
				lock.lock();
				wait_exit(s, lock, generation);
			}
			send(*s, "typing.stop", Value::object());
			return;
		}
	}
	if (s->cancel || s->closed) {
		send(*s, "typing.stop", Value::object());
		return;
	}
	Value block = Value::object();
	block.set("type", Value::string("text"));
	block.set("text", Value::string(text));
	Value params = Value::object();
	params.set("sessionId", Value::string(s->session));
	params.set("prompt", Value::array({block}));
	Reply r;
	s->open_run = ++run_counter;
	bool ok = request(s, lock, "session/prompt", params, r, std::chrono::milliseconds::zero(), true, prompt.limit);
	// The run is over for its tools before it is reported over.
	bool drained = drain_tools(s, lock);
	flush_piece(*s);
	std::string all = s->all;
	if (!drained) send_error(*s, "TOOL_NOT_STOPPED", "a tool call of this run has not returned yet; the next prompt waits for it");
	if (!s->stop_reason.empty()) {
		send_error(*s, "RUN_LIMIT", s->stop_reason);
	} else if (!ok || r.failed) {
		std::string message = r.message.empty() ? "the agent failed" : r.message;
		log::warn("agent chat {}: prompt failed: {}", chat, message);
		send_error(*s, ok ? "AGENT_ERROR" : code_runtime_unavailable, message);
	}
	lock.unlock();
	chat_append(chat, "assistant", all);
	lock.lock();
	send(*s, "typing.stop", Value::object());
}

void worker(std::shared_ptr<State> s)
{
	std::unique_lock lock(s->mu);
	for (;;) {
		bool woke = s->cv.wait_for(lock, idle_exit, [&] { return s->closed || !s->prompts.empty(); });
		if (s->closed) break;
		if (!woke) {
			if (!s->alive) continue;
			log::info("agent chat {}: idle, the agent stops", s->chat);
			if (retire(s, lock)) {
				lock.unlock();
				unprepare_agent(s->chat);
				lock.lock();
			}
			continue;
		}
		Prompt prompt = std::move(s->prompts.front());
		s->prompts.pop_front();
		s->running = true;
		run_prompt(s, lock, prompt);
		s->running = false;
	}
	// Teardown: the run's tools and the input first, the process, the files; then the agent is finished. The chat
	// gives up the input only when every call that sends input has returned (its own cleanup included) and the
	// release is written: until then the session lock stays with this chat. A tool call that does not return or a
	// process that does not exit even after SIGKILL keeps the agent unfinished, and new chats wait (open_agent)
	// and fail.
	give_up_input(s, lock);
	retire(s, lock);
	if (!s->cv.wait_for(lock, finish_wait, [&] { return !s->alive && s->inflight == 0; })) {
		log::warn("agent chat {}: the agent did not stop ({})", s->chat, s->alive ? "its process runs" : "a tool call has not returned");
		s->cv.wait(lock, [&] { return !s->alive && s->inflight == 0; });
	}
	lock.unlock();
	unprepare_agent(s->chat);
	lock.lock();
	s->finished = true;
	s->cv.notify_all();
	lock.unlock();
	std::lock_guard alock(agents_mu);
	agents.erase(s);
	agents_cv.notify_all();
}

class Agent : public Link {
public:
	explicit Agent(std::shared_ptr<State> s) : s_(std::move(s)) {}
	~Agent() override { close(1000, "chat closed"); }

	bool send_text(const std::string &data) override
	{
		Value msg;
		if (json::parse(data, msg) || !msg.is_object()) return true;
		std::string type = text_of(msg.get("type"));
		std::unique_lock lock(s_->mu);
		if (s_->closed) return false;
		if (type == "message.send") {
			const Value *payload = msg.get("payload");
			std::string text = payload && payload->is_object() ? json::trim_space(text_of(payload->get("content"))) : std::string();
			if (text.empty()) return true;
			if (s_->prompts.size() >= max_queued_prompts) {
				send_error(*s_, "AGENT_BUSY", "too many prompts are waiting");
				return true;
			}
			long long limit = max_runtime_ms;
			if (const Value *l = payload->get("max_runtime_ms"); l && l->is_number() && l->num >= 1000)
				limit = std::min(max_runtime_ms, static_cast<long long>(l->num));
			int steps = 0;
			if (const Value *m = payload->get("max_steps"); m && m->is_number() && m->num >= 1)
				steps = static_cast<int>(std::min(m->num, 50.0));
			s_->prompts.push_back({text, std::chrono::milliseconds(limit), steps});
			s_->cv.notify_all();
		} else if (type == "tool.answer") {
			// The user's answer to a tool.confirm: allowed once, for this chat, or refused.
			const Value *payload = msg.get("payload");
			std::string id = payload && payload->is_object() ? text_of(payload->get("id")) : std::string();
			std::string decision = payload && payload->is_object() ? text_of(payload->get("decision")) : std::string();
			auto it = s_->confirms.find(id);
			// The first answer to a question is its answer: a second one (another tab, a double click) that
			// comes before the waiting call has taken the first does not replace it.
			if (it != s_->confirms.end() && !it->second.answered && (decision == "once" || decision == "chat" || decision == "deny")) {
				it->second.answered = true;
				it->second.decision = decision;
				s_->cv.notify_all();
			}
		} else if (type == "message.cancel") {
			// The running prompt's request sends session/cancel and bounds it; that prompt is reported over when
			// its run has ended, tools and input included.
			bool waiting = !s_->prompts.empty();
			s_->prompts.clear();
			s_->cancel = true;
			// A prompt that only waited (the worker had not taken it yet) ends here, and nothing else would say
			// so: the page has shown it as running since it sent it.
			if (waiting && !s_->running) send(*s_, "typing.stop", Value::object());
			s_->cv.notify_all();
		}
		return true;
	}

	// Does not wait: the worker ends the run's tools, releases the input and tells input_free. With no call in
	// flight and no input to release the chat gives up the input here, so the next chat need not wait for a thread.
	void close(int, const std::string &) override
	{
		std::unique_lock lock(s_->mu);
		if (s_->closed) return;
		s_->closed = true;
		s_->emit = nullptr;
		close_run(*s_, "agent chat closed");
		s_->cv.notify_all();
		if (s_->inflight == 0 && !s_->input_used && !s_->releasing) tell_input_free(s_, lock);
	}

private:
	std::shared_ptr<State> s_;
};

// A tool call of a run: it holds the agent until it returns; what it registers is cancelled with its run.
class RunGuard : public ToolRun {
public:
	RunGuard(std::shared_ptr<State> s, std::uint64_t run) : s_(std::move(s)), run_(run) {}
	~RunGuard() override
	{
		std::lock_guard lock(s_->mu);
		s_->inflight--;
		if (input_) s_->input_calls--;
		s_->cv.notify_all();
	}
	bool add_operation(const std::shared_ptr<input::control::Cancel> &op) override { return add(op, true); }
	bool add_read(const std::shared_ptr<input::control::Cancel> &op) override { return add(op, false); }
	void wrote(HidDevice device) override
	{
		std::lock_guard lock(s_->mu);
		s_->input_used |= 1u << static_cast<int>(device);
	}
	bool confirm(const std::string &tool, const Value &arguments, std::string &refusal) override
	{
		const char *ended = "the prompt this call belongs to has ended";
		std::unique_lock lock(s_->mu);
		// Over: the run is closed, or it is on its way there (the page cancelled it, or it reached a limit): the
		// worker closes it a moment later, and until then nothing more of it is allowed, asked or not.
		auto over = [&] { return s_->open_run != run_ || s_->closed || s_->cancel || !s_->stop_reason.empty(); };
		if (over()) {
			refusal = ended;
			return false;
		}
		if (s_->approved.count(tool)) return true;
		std::string id = uuid();
		s_->confirms[id] = {};
		Value ask = Value::object();
		ask.set("id", Value::string(id));
		ask.set("name", Value::string(tool));
		ask.set("input", arguments);
		ask.set("timeout_ms", Value::number(static_cast<double>(std::chrono::duration_cast<std::chrono::milliseconds>(confirm_wait).count())));
		send(*s_, "tool.confirm", ask, id);
		// The run's end (a cancel, a limit, the chat closing) ends the wait: the call is then refused.
		// So does "for this chat" given to another question about the same tool.
		s_->cv.wait_for(lock, confirm_wait, [&] { return s_->confirms[id].answered || over() || s_->approved.count(tool); });
		State::Confirm answer = s_->confirms[id];
		s_->confirms.erase(id);
		// A run that is over wins over an answer that came with its end: a cancelled run does nothing more, and
		// its answer allows nothing for the rest of the chat either.
		std::string decision = over() ? "ended" : answer.answered ? answer.decision : s_->approved.count(tool) ? "chat" : "timeout";
		if (decision == "chat" && s_->approved.insert(tool).second) s_->cv.notify_all();
		// The page takes the question away, whoever settled it.
		Value settled = Value::object();
		settled.set("id", Value::string(id));
		settled.set("decision", Value::string(decision));
		send(*s_, "tool.confirmed", settled, id);
		if (decision == "once" || decision == "chat") return true;
		refusal = decision == "deny"      ? "the user refused this action. Do not try it again or another way round: ask the user what to do instead"
		          : decision == "timeout" ? "the user did not answer the confirmation in time: tell them, and do not repeat the call until they ask"
		                                  : ended;
		return false;
	}

private:
	bool add(const std::shared_ptr<input::control::Cancel> &op, bool input)
	{
		std::lock_guard lock(s_->mu);
		if (s_->open_run != run_) {
			op->cancel("agent run ended");
			return false;
		}
		s_->run_ops.push_back(op);
		// (what it writes is told by wrote(): an operation that sends nothing leaves nothing to release)
		if (input && !input_) {
			s_->input_calls++;
			input_ = true;
		}
		return true;
	}
	std::shared_ptr<State> s_;
	std::uint64_t run_;
	bool input_ = false;  // counted in input_calls
};

std::vector<std::shared_ptr<State>> agents_of(const std::string &chat_id)
{
	std::vector<std::shared_ptr<State>> list;
	std::lock_guard lock(agents_mu);
	for (const auto &s : agents)
		if (s->chat == chat_id) list.push_back(s);
	return list;
}

} // namespace

std::shared_ptr<Link> open_agent(const std::string &chat_id, std::function<void(const std::string &)> on_message,
                                 std::function<void(bool released)> on_input_free, std::chrono::milliseconds timeout)
{
	auto s = std::make_shared<State>();
	s->chat = chat_id;
	s->emit = std::move(on_message);
	s->input_free = std::move(on_input_free);
	{
		// The wait for the earlier agents and the registration of this one are one step: two connections cannot
		// both find the set empty.
		std::unique_lock lock(agents_mu);
		if (!agents_cv.wait_for(lock, timeout, [] { return sealed || agents.empty(); }) || sealed) return nullptr;
		agents.insert(s);
	}
	std::thread(worker, s).detach();
	return std::make_shared<Agent>(s);
}

void seal_agents()
{
	{
		std::lock_guard lock(agents_mu);
		sealed = true;
	}
	agents_cv.notify_all();
}

void prune_chats()
{
	for (const auto &id : chats_over_limits([](const std::string &chat) { return !agents_of(chat).empty(); })) {
		log::info("agent chat {}: removed, beyond the limits of the stored chats", id);
		if (auto e = remove_chat(id); !e.empty()) log::warn("agent chat {}: {}", id, e);
	}
}

std::uint64_t run_ticket(const std::string &chat_id)
{
	for (const auto &s : agents_of(chat_id)) {
		std::lock_guard lock(s->mu);
		if (s->open_run) return s->open_run;
	}
	return 0;
}

std::unique_ptr<ToolRun> admit_tool(const std::string &chat_id, std::uint64_t ticket, std::string &error)
{
	for (const auto &s : agents_of(chat_id)) {
		std::lock_guard lock(s->mu);
		if (!s->open_run || s->open_run != ticket) continue;
		// (cancelled by the page: the run is still open until the worker has closed it, and takes no more calls)
		if (s->cancel) {
			error = "the prompt this call belongs to was cancelled";
			return nullptr;
		}
		if (s->max_steps > 0 && s->steps >= s->max_steps) {
			if (s->stop_reason.empty()) {
				s->stop_reason = "the run reached its limit of " + std::to_string(s->max_steps) + " tool calls";
				s->cv.notify_all();
			}
			error = "the run reached its step limit: stop and report what was done";
			return nullptr;
		}
		s->steps++;
		s->inflight++;
		return std::make_unique<RunGuard>(s, ticket);
	}
	error = ticket ? "the prompt this call belongs to has ended" : "no prompt of this chat is running";
	return nullptr;
}

bool restart_agents()
{
	std::vector<std::shared_ptr<State>> list;
	{
		std::lock_guard lock(agents_mu);
		list.assign(agents.begin(), agents.end());
	}
	bool ok = true;
	for (const auto &s : list) {
		std::unique_lock lock(s->mu);
		// What the user allowed for the chat was allowed under the old settings.
		s->approved.clear();
		if (s->closed) {
			// Tearing down: its process may still run with the old settings.
			if (!s->cv.wait_for(lock, finish_wait, [&] { return s->finished; })) ok = false;
		} else if (s->alive || s->inflight > 0) {
			if (!retire(s, lock)) ok = false;
		}
	}
	return ok;
}

bool wait_agents(std::chrono::milliseconds timeout)
{
	std::unique_lock lock(agents_mu);
	return agents_cv.wait_for(lock, timeout, [] { return agents.empty(); });
}

} // namespace nkos::ai::agent
