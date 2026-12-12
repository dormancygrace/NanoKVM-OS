// The lifecycle of a chat's agent (ai/agent_acp.cpp, with ai/agent_store.cpp) against a stand-in for `zeroclaw acp`
// (agent_peer.py): which tool calls a run admits, what ending a run or closing a chat waits for, when the input is
// released and given up, and that a new agent registers only when the earlier one is finished. These are the
// ownership rules the review of the agent kept returning to; each case is one of them.
//
// The platform is this file: the input release is counted, not written. The cases run one after another (one
// agent at a time is the rule under test) and take about 40 s, most of it the waits the rules prescribe. Not here:
// a peer that ignores session/cancel, which takes the 30 s grace.
#include "ai/agent_internal.hpp"
#include "check.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <semaphore>
#include <sys/resource.h>
#include <thread>
#include <unistd.h>

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

namespace {
long long ms_now() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }
std::atomic<int> releases{0};
std::atomic<bool> hold_release{false};
std::binary_semaphore release_entered{0}, resume_release{0};
std::atomic<unsigned> release_devices{0};
std::atomic<bool> release_fails{false};
std::atomic<long long> release_done_at{0};
} // namespace

namespace nkos::ai::agent {
Platform &platform()
{
	static Platform p;
	return p;
}
bool internal_token(std::string &token, std::string &) { return token = "test-token", true; }
std::string release_agent_input(unsigned devices)
{
	if (!devices) return {};
	if (hold_release.exchange(false)) {
		release_entered.release();
		resume_release.acquire();
	}
	releases++;
	release_devices = devices;
	release_done_at = ms_now();
	return release_fails ? "the release of the keyboard was not written" : "";
}
} // namespace nkos::ai::agent

using namespace nkos::ai::agent;
using nkos::ai::HidDevice;
using Cancel = nkos::input::control::Cancel;

namespace {

std::string peer;  // FIXTURES/zeroclaw

void mode(const char *m) { std::ofstream(peer + ".mode") << m; }

// The page's side of a chat: what the agent sent, and the handoff of the input.
struct Chat {
	std::string id;
	std::shared_ptr<Link> link;
	std::mutex mu;
	std::vector<std::string> got;  // message types; an error with its message
	std::vector<std::pair<std::string, std::string>> confirms;  // the questions: id and tool
	int stops = 0;
	std::atomic<int> freed{0};
	std::atomic<bool> freed_ok{true};
	std::atomic<long long> freed_at{0};

	// How many messages of that kind came.
	int count(const std::string &part)
	{
		std::lock_guard l(mu);
		int n = 0;
		for (auto &m : got) n += m.find(part) != std::string::npos;
		return n;
	}
	// The id of the open question about the tool (waits for it).
	std::string confirm_id(const std::string &tool)
	{
		for (auto end = Clock::now() + 5s; Clock::now() < end; std::this_thread::sleep_for(20ms)) {
			std::lock_guard l(mu);
			for (auto it = confirms.rbegin(); it != confirms.rend(); ++it)
				if (it->second == tool && !it->first.empty()) {
					std::string id = it->first;
					it->first.clear();
					return id;
				}
		}
		return {};
	}
	bool told(const std::string &part)
	{
		std::lock_guard l(mu);
		for (auto &m : got)
			if (m.find(part) != std::string::npos) return true;
		return false;
	}
	// Waits for the n-th typing.stop.
	bool stopped(int n, std::chrono::seconds wait)
	{
		for (auto end = Clock::now() + wait; Clock::now() < end; std::this_thread::sleep_for(20ms)) {
			std::lock_guard l(mu);
			if (stops >= n) return true;
		}
		return false;
	}
	void prompt(const std::string &text, int max_steps = 0)
	{
		std::string extra = max_steps ? ",\"max_steps\":" + std::to_string(max_steps) : "";
		link->send_text("{\"type\":\"message.send\",\"payload\":{\"content\":\"" + text + "\"" + extra + "}}");
	}
	void cancel() { link->send_text("{\"type\":\"message.cancel\",\"payload\":{}}"); }
	void close() { link->close(1000, "closed"); }
};

std::shared_ptr<Chat> open(const std::string &id, std::chrono::seconds wait = 12s)
{
	auto c = std::make_shared<Chat>();
	c->id = id;
	c->link = open_agent(
	    id,
	    [raw = c.get()](const std::string &m) {
		    std::lock_guard l(raw->mu);
		    auto p = m.find("\"type\":\"");
		    std::string type = m.substr(p + 8, m.find('"', p + 8) - p - 8);
		    if (type == "error") {
			    auto q = m.find("\"message\":\"");
			    type += ": " + m.substr(q + 11, m.find('"', q + 11) - q - 11);
		    }
		    if (type == "tool.confirm") {
			    // {"type":"tool.confirm","id":"<id>",...,"payload":{"id":...,"name":"<tool>",...}}
			    auto i = m.find("\"id\":\""), n = m.find("\"name\":\"");
			    std::string id = m.substr(i + 6, m.find('"', i + 6) - i - 6), tool = m.substr(n + 8, m.find('"', n + 8) - n - 8);
			    raw->confirms.emplace_back(id, tool);
			    type += " " + tool;
		    }
		    raw->got.push_back(type);
		    if (type == "typing.stop") raw->stops++;
	    },
	    [raw = c.get()](bool released) {
		    raw->freed_ok = released;
		    raw->freed_at = ms_now();
		    raw->freed++;
	    },
	    wait);
	return c;
}

// The number of the chat's run once it takes tool calls (0: none within 5 s); not the run `not_this`.
std::uint64_t ticket(const std::string &chat, std::uint64_t not_this = 0)
{
	for (auto end = Clock::now() + 5s; Clock::now() < end; std::this_thread::sleep_for(20ms))
		if (auto t = run_ticket(chat); t && t != not_this) return t;
	return 0;
}

std::unique_ptr<ToolRun> require_tool(const std::string &chat, std::uint64_t run, std::string &why)
{
	auto call = admit_tool(chat, run, why);
	if (!call) {
		std::fprintf(stderr, "agent_lifecycle: could not admit a tool for %s: %s\n", chat.c_str(), why.c_str());
		::_exit(1);
	}
	return call;
}

bool finished(std::chrono::seconds wait = 10s) { return wait_agents(wait); }

std::shared_ptr<Cancel> operation() { return std::make_shared<Cancel>(); }

// Peers that still run (not zombies).
int live_peers()
{
	int n = 0, pid;
	std::string m, stat;
	for (std::ifstream f(peer + ".pids"); f >> pid >> m;) {
		std::ifstream s("/proc/" + std::to_string(pid) + "/stat");
		if (s && std::getline(s, stat) && stat.find(") Z ") == std::string::npos) n++;
	}
	return n;
}

} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) return 2;
	// A rule that is broken may leave a wait without an end: the test then fails instead of hanging.
	std::signal(SIGALRM, [](int) {
		const char msg[] = "agent_lifecycle: timed out (a wait did not end)\n";
		(void)!::write(2, msg, sizeof msg - 1);
		_exit(1);
	});
	::alarm(240);
	std::string base = std::string(argv[1]) + "/agent";
	std::filesystem::create_directories(base);
	peer = std::string(argv[1]) + "/zeroclaw";
	std::filesystem::remove(peer + ".pids");
	binary_path = peer;
	chats_dir = base + "/chats";
	settings_file = base + "/zeroclaw.json";
	std::ofstream(settings_file) << R"({"model":"anthropic/test","api_base":"","api_key":"not-a-key"})";
	std::string why;

	{
		// The stored chats stay within their limits: the newest count of them, none unused for longer than age,
		// no more than bytes together. The newest chat and a chat in use stay.
		std::filesystem::remove_all(chats_dir);
		auto stored = [](const std::string &id, std::chrono::hours ago, std::size_t size = 5) {
			nkos::ai::agent::Chat c;
			c.id = id;
			c.created = c.updated = nkos::WallClock::now() - ago;
			c.messages.push_back({"user", std::string(size, 'a')});
			CHECK(save_chat(c).empty());
		};
		stored("chat-limit-0001", 1h), stored("chat-limit-0002", 2h), stored("chat-limit-0003", 3h), stored("chat-limit-0004", 100h);
		using Ids = std::vector<std::string>;
		auto none = [](const std::string &) { return false; };
		chat_limits = {.count = 2, .age = 1000h, .bytes = 1 << 20, .reserve = 0};
		CHECK(chats_over_limits(none) == (Ids{"chat-limit-0004", "chat-limit-0003"}));
		// A chat in use stays and counts: the next oldest goes in its place.
		CHECK(chats_over_limits([](const std::string &id) { return id == "chat-limit-0003"; }) == (Ids{"chat-limit-0004", "chat-limit-0002"}));
		chat_limits = {.count = 50, .age = 48h, .bytes = 1 << 20, .reserve = 0};
		CHECK(chats_over_limits(none) == Ids{"chat-limit-0004"});
		chat_limits = {.count = 50, .age = 1000h, .bytes = 1, .reserve = 0};
		CHECK(chats_over_limits(none) == (Ids{"chat-limit-0004", "chat-limit-0003", "chat-limit-0002"}));
		// What is stored is added up first: a large chat that goes does not let older, smaller ones stay.
		std::filesystem::remove_all(chats_dir);
		stored("chat-limit-0001", 1h, 30 << 10), stored("chat-limit-0002", 2h, 25 << 10), stored("chat-limit-0003", 3h, 1 << 10);
		chat_limits = {.count = 50, .age = 1000h, .bytes = 50 << 10, .reserve = 0};
		CHECK(chats_over_limits(none) == (Ids{"chat-limit-0003", "chat-limit-0002"}));
		// A new chat whose first save fails is no chat: nothing of it stays, and no older chat goes for it.
		chat_limits = {.count = 3, .age = 1000h, .bytes = 1 << 20, .reserve = 0};
		struct rlimit all{}, no_file{};
		::signal(SIGXFSZ, SIG_IGN);
		CHECK(::getrlimit(RLIMIT_FSIZE, &all) == 0);
		no_file = {0, all.rlim_max};
		CHECK(::setrlimit(RLIMIT_FSIZE, &no_file) == 0);
		std::string failure;
		CHECK(chat_append("chat-limit-0004", "user", "hello", &failure) == ChatAppend::failed && !failure.empty());
		CHECK(::setrlimit(RLIMIT_FSIZE, &all) == 0);
		CHECK(!std::filesystem::exists(chats_dir + "/chat-limit-0004") && chats_over_limits(none).empty());
		CHECK(chat_append("chat-limit-0004", "user", "hello") == ChatAppend::created);
		CHECK(chats_over_limits(none) == Ids{"chat-limit-0003"});
		chat_limits = {};
		std::filesystem::remove_all(chats_dir);
	}
	{
		// A tool call is admitted only for the running prompt; a cancel ends the run only after the call
		// returned; the device the call wrote to is released once; the run's number admits nothing afterwards.
		mode("cancel");
		auto c = open("chat-tools-0001");
		CHECK(!admit_tool(c->id, run_ticket(c->id), why), "admitted before a prompt");
		c->prompt("work");
		auto t = ticket(c->id);
		auto call = require_tool(c->id, t, why);
		CHECK(t, why);
		auto op = operation();
		CHECK(call->add_operation(op));
		call->wrote(HidDevice::keyboard);
		int before = releases;
		c->cancel();
		CHECK(!c->stopped(1, 1s), "the run was reported over while its call was in flight");
		CHECK(op->cancelled());
		call.reset();
		CHECK(c->stopped(1, 5s));
		CHECK(releases - before == 1 && release_devices == 1u << static_cast<int>(HidDevice::keyboard));
		CHECK(!admit_tool(c->id, t, why) && why == "the prompt this call belongs to has ended", why);
		c->close();
		CHECK(finished() && c->freed == 1 && c->freed_ok);
	}
	{
		// A run whose calls only read, or whose input operation wrote nothing (a wait), releases nothing; what a
		// call registered is cancelled at the run's end.
		mode("cancel");
		auto c = open("chat-readonly-01");
		c->prompt("look");
		auto call = require_tool(c->id, ticket(c->id), why);
		auto read = operation(), wait = operation();
		CHECK(call->add_read(read) && call->add_operation(wait), why);
		int before = releases;
		call.reset();
		c->cancel();
		CHECK(c->stopped(1, 5s) && read->cancelled() && wait->cancelled());
		c->close();
		CHECK(finished() && releases == before && c->freed == 1);
	}
	{
		// Only the devices written to are released.
		mode("cancel");
		auto c = open("chat-mask-000001");
		c->prompt("click");
		auto call = require_tool(c->id, ticket(c->id), why);
		CHECK(call->add_operation(operation()), why);
		call->wrote(HidDevice::absolute);
		int before = releases;
		call.reset();
		c->cancel();
		CHECK(c->stopped(1, 5s) && releases - before == 1 && release_devices == 1u << static_cast<int>(HidDevice::absolute));
		c->close();
		CHECK(finished());
	}
	{
		// A call that arrived during one prompt is not given to the next; the step limit refuses the call past it
		// and ends the run.
		mode("cancel");
		auto c = open("chat-ticket-0001");
		c->prompt("one");
		auto first = ticket(c->id);
		c->cancel();
		CHECK(c->stopped(1, 5s));
		c->prompt("two", 2);
		auto second = ticket(c->id, first);
		CHECK(first && second && second != first);
		CHECK(!admit_tool(c->id, first, why), "a call of the first prompt was admitted during the second");
		CHECK(admit_tool(c->id, second, why) && admit_tool(c->id, second, why), why);
		CHECK(!admit_tool(c->id, second, why) && why.find("step limit") != std::string::npos, why);
		CHECK(c->stopped(2, 5s) && c->told("the run reached its limit of 2 tool calls"));
		c->close();
		CHECK(finished());
	}
	{
		// A call that does not return within the 5 s drain: the run says so, the next prompt waits for the call,
		// and what the old call registers later is refused and cancelled.
		mode("cancel");
		auto c = open("chat-stale-00001");
		c->prompt("one");
		auto first = ticket(c->id);
		auto call = require_tool(c->id, first, why);
		auto start = Clock::now();
		c->cancel();
		CHECK(c->stopped(1, 8s) && Clock::now() - start >= 4900ms && c->told("has not returned yet"));
		c->prompt("two");
		std::this_thread::sleep_for(500ms);
		CHECK(run_ticket(c->id) == 0, "the next prompt opened while the old call was in flight");
		auto late = operation();
		CHECK(!call->add_operation(late) && late->cancelled());
		call.reset();
		CHECK(ticket(c->id, first) != 0, "the next prompt did not open after the call returned");
		c->cancel();
		CHECK(c->stopped(2, 5s));
		c->close();
		CHECK(finished());
	}
	{
		// The chat closes while a call sends input: the input is not given up, the agent is not finished and no
		// other agent registers until the call has returned, also past the 5 s drain; then one release, one handoff.
		mode("cancel");
		auto c = open("chat-closeheld-1");
		c->prompt("work");
		auto call = require_tool(c->id, ticket(c->id), why);
		auto op = operation();
		CHECK(call->add_operation(op), why);
		call->wrote(HidDevice::keyboard);
		int before = releases;
		c->close();
		CHECK(op->cancelled() && c->freed == 0);
		std::atomic<bool> second_registered{false};
		std::thread second([&] {
			auto other = open("chat-closeheld-2", 20s);
			second_registered = other->link != nullptr;
			if (other->link) other->close();
		});
		std::this_thread::sleep_for(6s);
		CHECK(c->freed == 0 && !second_registered && !finished(0s), "handed off or registered while the input call was in flight");
		long long returned = ms_now();
		call.reset();
		second.join();
		CHECK(finished() && second_registered && c->freed == 1 && c->freed_ok && releases - before == 1);
		CHECK(c->freed_at >= returned && release_done_at <= c->freed_at);
	}
	{
		// The chat closes while the run's release is being written: no handoff before it is done.
		mode("cancel");
		auto c = open("chat-releasing-1");
		c->prompt("work");
		auto call = require_tool(c->id, ticket(c->id), why);
		CHECK(call->add_operation(operation()), why);
		call->wrote(HidDevice::keyboard);
		call.reset();
		hold_release = true;
		int before = releases;
		c->cancel();
		CHECK(release_entered.try_acquire_for(5s), "the release did not start");
		c->close();
		CHECK(c->freed == 0 && releases == before, "handed off before the release was written");
		resume_release.release();
		CHECK(finished() && c->freed == 1 && releases - before == 1 && release_done_at <= c->freed_at);
	}
	{
		// A call that only reads does not hold the input (the handoff does not wait for it), but the agent is
		// finished only when it has returned.
		mode("cancel");
		auto c = open("chat-readheld-01");
		c->prompt("look");
		auto call = require_tool(c->id, ticket(c->id), why);
		CHECK(call->add_read(operation()), why);
		c->close();
		std::this_thread::sleep_for(1s);
		CHECK(c->freed == 1 && !finished(0s));
		call.reset();
		CHECK(finished());
	}
	{
		// An idle chat gives up the input inside close(), with nothing to release.
		mode("ok");
		auto c = open("chat-idleclose-1");
		c->prompt("hello");
		CHECK(c->stopped(1, 10s) && c->told("message.create"));
		int before = releases;
		c->close();
		CHECK(c->freed == 1 && c->freed_ok && releases == before);
		CHECK(finished());
	}
	{
		// A release that is not written: the page is told and the handoff says so.
		mode("cancel");
		auto c = open("chat-unconfirm-1");
		c->prompt("type");
		auto call = require_tool(c->id, ticket(c->id), why);
		CHECK(call->add_operation(operation()), why);
		call->wrote(HidDevice::keyboard);
		call.reset();
		release_fails = true;
		c->cancel();
		CHECK(c->stopped(1, 5s) && c->told("may still be held"));
		c->close();
		CHECK(finished() && c->freed == 1 && !c->freed_ok);
		release_fails = false;
	}
	{
		// A tool that asks first: the page gets the question, and the call goes on with the user's yes, is
		// refused with their no, needs no second question after "for this chat", and is refused when the run
		// ends while the question is open.
		mode("cancel");
		auto c = open("chat-confirm-0001");
		c->prompt("work");
		auto t = ticket(c->id);
		auto ask = [&](const std::string &tool, const std::string &decision, std::string &refusal) {
			auto call = admit_tool(c->id, t, why);
			if (!call) return false;
			bool ok = false;
			std::thread asking([&] { ok = call->confirm(tool, nkos::ai::json::Value::object(), refusal); });
			std::string id = c->confirm_id(tool);
			if (!decision.empty()) c->link->send_text("{\"type\":\"tool.answer\",\"payload\":{\"id\":\"" + id + "\",\"decision\":\"" + decision + "\"}}");
			else c->cancel();
			asking.join();
			return ok;
		};
		std::string refusal;
		CHECK(ask("power", "once", refusal) && c->count("tool.confirm ") == 1 && c->count("tool.confirmed") == 1, refusal);
		CHECK(!ask("power", "deny", refusal) && refusal.find("refused") != std::string::npos && c->count("tool.confirm ") == 2, refusal);
		CHECK(ask("power", "chat", refusal) && c->count("tool.confirm ") == 3);
		// Allowed for this chat: no question; another tool still asks.
		{
			auto call = admit_tool(c->id, t, why);
			CHECK(call && call->confirm("power", nkos::ai::json::Value::object(), refusal) && c->count("tool.confirm ") == 3);
		}
		// Two questions about one tool at once: "for this chat" given to one settles the other too.
		{
			auto first = admit_tool(c->id, t, why), second = admit_tool(c->id, t, why);
			bool ok_first = false, ok_second = false;
			std::string no_first, no_second;
			std::thread asks_first([&] { ok_first = first && first->confirm("wake_on_lan", nkos::ai::json::Value::object(), no_first); });
			std::string id = c->confirm_id("wake_on_lan");
			std::thread asks_second([&] { ok_second = second && second->confirm("wake_on_lan", nkos::ai::json::Value::object(), no_second); });
			CHECK(!c->confirm_id("wake_on_lan").empty());
			auto answered = ms_now();
			c->link->send_text("{\"type\":\"tool.answer\",\"payload\":{\"id\":\"" + id + "\",\"decision\":\"chat\"}}");
			asks_first.join();
			asks_second.join();
			CHECK(ok_first && ok_second && c->count("tool.confirm ") == 5 && c->count("tool.confirmed") == 5, no_first + no_second);
			// (at once, not when the second question's own time runs out)
			CHECK(ms_now() - answered < 5000);
		}
		// The first answer is the answer: a refusal is not turned into a yes by a second message.
		{
			auto call = admit_tool(c->id, t, why);
			bool ok = true;
			std::thread asking([&] { ok = call && call->confirm("virtual_media", nkos::ai::json::Value::object(), refusal); });
			std::string id = c->confirm_id("virtual_media");
			for (const char *decision : {"deny", "once"})
				c->link->send_text("{\"type\":\"tool.answer\",\"payload\":{\"id\":\"" + id + "\",\"decision\":\"" + decision + "\"}}");
			asking.join();
			CHECK(!ok && refusal.find("refused") != std::string::npos, refusal);
		}
		// A cancel is final: a yes that arrives after it, before the run has been closed, allows nothing, now or
		// for the rest of the chat, and the cancelled run takes no further call.
		{
			auto call = admit_tool(c->id, t, why);
			bool ok = true;
			std::thread asking([&] { ok = call && call->confirm("capture", nkos::ai::json::Value::object(), refusal); });
			std::string id = c->confirm_id("capture");
			c->cancel();
			c->link->send_text("{\"type\":\"tool.answer\",\"payload\":{\"id\":\"" + id + "\",\"decision\":\"chat\"}}");
			asking.join();
			CHECK(!ok && refusal.find("has ended") != std::string::npos, refusal);
			auto late = admit_tool(c->id, t, why);
			CHECK(!late, why);
		}
		CHECK(c->stopped(1, 5s));
		c->prompt("again");
		t = ticket(c->id, t);
		{
			// (the "chat" given after the cancel was not kept: the tool asks again in the next run)
			auto call = admit_tool(c->id, t, why);
			bool ok = false;
			std::thread asking([&] { ok = call && call->confirm("capture", nkos::ai::json::Value::object(), refusal); });
			std::string id = c->confirm_id("capture");
			CHECK(!id.empty());
			c->link->send_text("{\"type\":\"tool.answer\",\"payload\":{\"id\":\"" + id + "\",\"decision\":\"deny\"}}");
			asking.join();
			CHECK(!ok);
		}
		CHECK(!ask("serial_console", "", refusal) && refusal.find("has ended") != std::string::npos && c->count("tool.confirm ") == 9, refusal);
		CHECK(c->stopped(2, 5s));
		c->close();
		CHECK(finished());
	}
	{
		// The handoff may be the last holder of the agent (the chat's connection is, in the server). A chat that
		// closes with a tool call in flight is handed off from the agent's own thread: the agent goes there too.
		mode("cancel");
		auto holder = std::make_shared<std::shared_ptr<Link>>();
		auto link = open_agent("chat-lastref-001", [](const std::string &) {}, [holder](bool) {}, 12s);
		*holder = link;
		link->send_text(R"({"type":"message.send","payload":{"content":"work"}})");
		auto call = require_tool("chat-lastref-001", ticket("chat-lastref-001"), why);
		link->close(1000, "closed");
		link.reset();
		holder.reset();
		call.reset();
		CHECK(finished());
	}
	{
		// Stop pressed right after a prompt was sent: whether the worker had taken the prompt or it was still
		// waiting, the page is told once that it is over. (A prompt that only waited used to end without a word,
		// and the page stayed busy.)
		mode("cancel");
		auto c = open("chat-stop-early01");
		for (int i = 1; i <= 20; i++) {
			c->prompt("work");
			c->cancel();
			CHECK(c->stopped(i, 5s), std::to_string(i));
		}
		std::this_thread::sleep_for(300ms);
		{
			std::lock_guard l(c->mu);
			CHECK(c->stops == 20, std::to_string(c->stops));
		}
		c->close();
		CHECK(finished());
	}
	{
		// Eight connections at once: an agent registers only when no other is unfinished.
		mode("ok");
		std::atomic<int> opened{0}, overlaps{0}, live{0};
		std::vector<std::thread> threads;
		for (int i = 0; i < 8; i++)
			threads.emplace_back([&, i] {
				auto c = open("chat-race-000" + std::to_string(i), 30s);
				if (!c->link) return;
				opened++;
				if (++live > 1) overlaps++;
				std::this_thread::sleep_for(100ms);
				--live;
				c->close();
			});
		for (auto &t : threads) t.join();
		CHECK(opened == 8 && overlaps == 0 && finished());
	}
	{
		// A process that stops reading its input is stopped after the 5 s write timeout and the run ends.
		mode("noread");
		auto c = open("chat-noread-0001");
		c->prompt(std::string(256 * 1024, 'x'));
		CHECK(c->stopped(1, 15s) && c->told("does not read its input"));
		c->close();
		CHECK(finished());
	}
	{
		// A process that ignores EOF and SIGTERM: new settings stop it (SIGKILL after 3 s) and its run ends; a
		// chat that closes during a run is finished only when its process is gone and its files are cleaned.
		mode("noexit");
		auto c = open("chat-noexit-0001");
		c->prompt("work");
		CHECK(ticket(c->id) != 0);
		CHECK(restart_agents() && live_peers() == 0 && c->stopped(1, 5s) && c->told("the agent stopped"));
		c->prompt("again");
		CHECK(ticket(c->id) != 0);
		c->close();
		CHECK(restart_agents(), "new settings did not wait for the closing chat");
		CHECK(finished() && live_peers() == 0 && !std::filesystem::exists(chats_dir + "/" + c->id + "/config.toml"));
	}
	{
		// The server stops: an agent registered before the seal is still waited for, none registers after it.
		mode("ok");
		auto before = open("chat-sealed-0001");
		seal_agents();
		auto start = Clock::now();
		auto after = open("chat-sealed-0002", 5s);
		CHECK(!after->link && Clock::now() - start < 1s && !finished(0s));
		before->close();
		CHECK(finished());
	}
	CHECK(live_peers() == 0);
	return finish("agent_lifecycle");
}
