#include "system/computer_log.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/fs.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"
#include "network/util.hpp"
#include "system/computer_log_core.hpp"
#include "system/computer_log_saved.hpp"
#include "system/journal.hpp"
#include "usb/agent.hpp"
#include "usb/composition.hpp"
#include "video/screen_watch.hpp"

#include <glaze/glaze.hpp>

#include <arpa/inet.h>
#include <array>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <linux/sock_diag.h>
#include <memory>
#include <mutex>
#include <net/if.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace nkos::system::computer_log {

namespace {

constexpr const char *settings_file = "/etc/nkos/computer-log.json";
constexpr const char *store_dir = "/run/nanokvm/computer-log";
// Where the agent goes on in the computer's log. Lost with the records, when the NanoKVM restarts.
constexpr const char *cursor_file = "/run/nanokvm/computer-log/cursor";

std::int64_t now_ms()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// --- receiving ------------------------------------------------------------------------------------------------

struct Counts {
	std::uint64_t received = 0;  // kept
	std::uint64_t unimportant = 0, refused = 0;
	std::string refusedFrom;     // the last address that is not in the list
	std::int64_t lastAt = 0;     // ms, of the last kept one
};

struct Receiver {
	int fd = -1, wake = -1;
	std::atomic<bool> stop = false;
	std::thread thread;

	~Receiver()
	{
		if (thread.joinable()) {
			stop = true;
			std::uint64_t one = 1;
			if (::write(wake, &one, sizeof one) < 0) {}
			thread.join();
		}
		if (fd >= 0) ::close(fd);
		if (wake >= 0) ::close(wake);
	}
};

// One change of the settings at a time; it may wait for the thread and for the USB network's setup.
std::mutex change;
std::unique_ptr<Receiver> receiver;  // under change

std::mutex mutex;  // what the thread and the requests share
Settings settings;
Counts counts;
std::string trouble;      // why nothing is received although it is on
bool listening = false;
logs::Store *store = nullptr;  // never deleted once made

// The agent's side.
struct Agent {
	std::string cursor, state;
	std::int64_t sent = 0;     // ms, when the last batch came over the USB network
	Clock::time_point next{};  // none sooner over that way
} agent_side;
std::mutex taking;  // one batch at a time: what it adds and its cursor go together

// --- crashes --------------------------------------------------------------------------------------------------

std::mutex crashing;
Crashes crashes;
const Files files("/var/lib/nanokvm/computer-logs");
std::mutex saving;             // one file at a time
std::string save_error;        // under mutex
// Counts how often saving was switched off: what was to be saved before that is not. Changes under mutex.
std::atomic<unsigned> period = 0;
struct {
	std::string id;
	unsigned period = 0;
	std::uint64_t end = 0;     // of the log that the file has
} last_saved;                  // under saving
struct {
	std::string id;
	unsigned period = 0;
} to_save;                     // under crashing: the crash that is saved or about to be

// The log of a crash soon after it, and what the computer wrote of it itself once that has come too.
constexpr std::chrono::seconds save_delay{5}, more_delay{120};

void later(std::chrono::milliseconds delay, std::function<void()> work)
{
	loop::post([delay, work = std::move(work)]() mutable {
		loop::after(delay, [work = std::move(work)]() mutable { loop::blocking(std::move(work)); });
	});
}

// asked: the period at the sign of the crash.
void save(const std::string &id, unsigned asked)
{
	std::string error;
	{
		std::lock_guard one(saving);
		// One file for each crash, also when saving was switched off and on again after it.
		if (last_saved.id == id) return;
		std::uint64_t from = 0;
		const std::string lines = store->read(from);
		// After the reading: then nothing that came after the switch is in it.
		if (asked != period) return;
		error = files.save(id, lines);
		if (error.empty()) last_saved = {id, asked, from + lines.size()};
	}
	if (!error.empty()) log::error("the computer's log of the crash {} is not saved: {}", id, error);
	std::lock_guard lock(mutex);
	save_error = error;
}

// Adds what has come since to the file of the crash, unless that has been deleted meanwhile.
void save_more(const std::string &id)
{
	{
		std::lock_guard lock(crashing);
		crashes.done(id);
	}
	std::string error;
	{
		std::lock_guard one(saving);
		if (last_saved.id != id || !files.read(id)) return;
		const std::string lines = store->read(last_saved.end);
		if (last_saved.period != period) return;
		error = files.add(id, lines);
	}
	if (error.empty()) return;
	if (!error.empty()) log::error("the computer's log of the crash {} is not saved: {}", id, error);
	std::lock_guard lock(mutex);
	save_error = error;
}

// A sign of a crash; the caller holds neither lock. first: of its crash.
Crashes::Sign note_crash(std::string_view kind, bool restarted)
{
	bool saves;
	unsigned asked;
	{
		std::lock_guard lock(mutex);
		if (!store || settings.mode == "off") return {};
		saves = settings.save;
		asked = period;
	}
	Crashes::Sign sign;
	{
		std::lock_guard lock(crashing);
		sign = crashes.sign(kind, restarted, now_ms(), Clock::now());
		// Once; a later sign of it counts when saving was off at the earlier one.
		saves = saves && (to_save.id != sign.id || to_save.period != asked);
		if (saves) to_save = {sign.id, asked};
	}
	if (saves) later(save_delay, [id = sign.id, asked] { save(id, asked); });
	// The computer runs again already.
	if (sign.first && restarted) later(more_delay, [id = sign.id] { save_more(id); });
	return sign;
}

// What the computer itself tells of a crash goes to the event log, unless it is known.
void tell_crash(std::string_view kind, bool restarted)
{
	const auto sign = note_crash(kind, restarted);
	if (!sign.first) return;
	journal::Entry entry;
	entry.kind = "power";
	entry.severity = kind == "panic" ? "critical" : "warning";
	entry.message = kind == "panic" ? "computer.panic" : "computer.restart";
	entry.vars = {{"crash", sign.id}};
	// Without the text, which stays in the computer's log: events are kept on the card.
	journal::add(std::move(entry));
}

struct Stream {
	Fragments fragments;
	Limiter limiter;
	// How many the kernel has dropped since the port was opened, as it had no room for them, and how many of those
	// the log does not tell yet.
	std::uint32_t lost = 0, untold = 0;
	std::vector<char> buffer = std::vector<char>(64 * 1024);
};

// Takes what has arrived, a few hundred at most, and appends it in one write.
void receive(int fd, Stream &stream)
{
	Settings now;
	{
		std::lock_guard lock(mutex);
		now = settings;
	}
	const unsigned usb = ::if_nametoindex("usb0");
	std::string lines;
	Counts seen;
	std::string_view crash;  // the kind
	auto keep = [&](const std::string &from, const std::string &message) {
		auto record = parse(message);
		if (!record) return;
		if (record->level > now.level) {
			seen.unimportant++;
			return;
		}
		record->from = from;
		record->received = seen.lastAt = now_ms();
		seen.received++;
		lines += to_line(*record);
		bool restarted;
		if (crash.empty()) crash = crash_sign(*record, restarted);
	};
	auto note = [&](const std::string &from, std::uint32_t skipped) {
		Record record;
		record.received = now_ms();
		record.from = from;
		record.skipped = skipped;
		lines += to_line(record);
	};
	const auto at = Clock::now();
	bool ours = false;
	auto &[fragments, limiter, lost, untold, buffer] = stream;
	for (int i = 0; i < 256; i++) {
		sockaddr_in6 peer{};
		alignas(cmsghdr) std::array<char, CMSG_SPACE(sizeof(in6_pktinfo))> control;
		iovec data{buffer.data(), buffer.size()};
		msghdr message{};
		message.msg_name = &peer;
		message.msg_namelen = sizeof peer;
		message.msg_iov = &data;
		message.msg_iovlen = 1;
		message.msg_control = control.data();
		message.msg_controllen = control.size();
		ssize_t n = ::recvmsg(fd, &message, MSG_DONTWAIT);
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) break;
		unsigned interface = 0;
		for (auto *c = CMSG_FIRSTHDR(&message); c; c = CMSG_NXTHDR(&message, c)) {
			if (c->cmsg_level == IPPROTO_IPV6 && c->cmsg_type == IPV6_PKTINFO)
				interface = reinterpret_cast<const in6_pktinfo *>(CMSG_DATA(c))->ipi6_ifindex;
		}
		network::Addr address;
		address.kind = 6;
		std::copy_n(peer.sin6_addr.s6_addr, address.b.size(), address.b.begin());
		const std::string from = address.unmap().str();
		if (!allowed(now, from, usb != 0 && interface == usb)) {
			seen.refused++;
			seen.refusedFrom = from;
			continue;
		}
		ours = true;
		std::uint32_t skipped = 0;
		if (!limiter.pass(from, at, skipped)) continue;
		if (skipped) note(from, skipped);
		for (const auto &whole : fragments.add(from, {buffer.data(), static_cast<std::size_t>(n)}, at)) keep(from, whole);
	}
	for (const auto &[from, whole] : fragments.expired(at)) keep(from, whole);
	for (const auto &[from, skipped] : limiter.dropped(at)) note(from, skipped);
	// What did not fit the socket, asked here and not taken from the next message: after a crash none comes. The kernel
	// does not say whose they were, and a flood of strangers alone is not worth a line.
	std::array<std::uint32_t, SK_MEMINFO_VARS> memory{};
	socklen_t size = sizeof memory;
	if (::getsockopt(fd, SOL_SOCKET, SO_MEMINFO, memory.data(), &size) == 0 && size > SK_MEMINFO_DROPS * sizeof memory[0])
		untold += memory[SK_MEMINFO_DROPS] - std::exchange(lost, memory[SK_MEMINFO_DROPS]);
	if (untold && ours) note("", std::exchange(untold, 0));
	if (!lines.empty()) store->append(lines);
	if (!crash.empty()) tell_crash(crash, false);
	std::lock_guard lock(mutex);
	counts.received += seen.received;
	counts.unimportant += seen.unimportant;
	counts.refused += seen.refused;
	if (seen.refused) counts.refusedFrom = seen.refusedFrom;
	if (seen.lastAt) counts.lastAt = seen.lastAt;
}

void serve(Receiver &r)
{
	Stream stream;
	while (!r.stop) {
		pollfd fds[2] = {{r.fd, POLLIN, 0}, {r.wake, POLLIN, 0}};
		// What waits for more, or for a sender to be quiet, is looked at every second.
		int n = ::poll(fds, 2, stream.fragments.waiting() || stream.limiter.waiting() ? 1000 : -1);
		if (r.stop) return;
		if (n < 0 && errno != EINTR) {
			std::string reason = network::errno_text(errno);
			log::error("the computer's log is no longer received: {}", reason);
			std::lock_guard lock(mutex);
			listening = false;
			trouble = reason;
			return;
		}
		if (n >= 0) receive(r.fd, stream);
	}
}

// A socket for both families on the port; "" or the reason.
std::string open_port(Receiver &r, int port)
{
	r.fd = ::socket(AF_INET6, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	r.wake = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
	if (r.fd < 0 || r.wake < 0) return network::errno_text(errno);
	int zero = 0, one = 1, size = 1024 * 1024;
	::setsockopt(r.fd, IPPROTO_IPV6, IPV6_V6ONLY, &zero, sizeof zero);
	::setsockopt(r.fd, IPPROTO_IPV6, IPV6_RECVPKTINFO, &one, sizeof one);
	// A crash arrives at once.
	::setsockopt(r.fd, SOL_SOCKET, SO_RCVBUFFORCE, &size, sizeof size);
	sockaddr_in6 a{};
	a.sin6_family = AF_INET6;
	a.sin6_port = htons(static_cast<std::uint16_t>(port));
	a.sin6_addr = in6addr_any;
	if (::bind(r.fd, reinterpret_cast<sockaddr *>(&a), sizeof a) != 0) return network::errno_text(errno);
	return {};
}

// Makes the receiver follow the settings; the caller holds change. "" or why the port cannot be opened: then
// everything stays as it was.
std::string apply(const Settings &wanted)
{
	const bool on = listens(wanted);
	bool heard, reopen;
	{
		std::lock_guard lock(mutex);
		heard = listening;
		reopen = on && (!listening || wanted.port != settings.port);
	}
	// One that has failed still holds its port.
	if (!heard) receiver.reset();
	std::unique_ptr<Receiver> next;
	if (reopen) {
		next = std::make_unique<Receiver>();
		if (auto reason = open_port(*next, wanted.port); !reason.empty())
			return std::format("UDP port {} cannot be used: {}", wanted.port, reason);
	}
	// The one before ends first: both append to the log and count.
	if (reopen || !on) receiver.reset();
	{
		std::lock_guard lock(mutex);
		if (settings.save && settings.mode != "off" && (!wanted.save || wanted.mode == "off")) period++;
		settings = wanted;
		listening = on;
		trouble.clear();
	}
	if (next) {
		receiver = std::move(next);
		receiver->thread = std::thread([r = receiver.get()] { serve(*r); });
		log::info("the computer's log is received on UDP port {}", wanted.port);
	}
	return {};
}

// --- the agent ------------------------------------------------------------------------------------------------

// What the agent is asked next; none while its log is not wanted. The caller holds mutex.
std::optional<std::string> question()
{
	if (!asks_agent(settings)) return std::nullopt;
	return std::format(R"({{"level":{},"after":"{}"}})", settings.level, agent_side.cursor);
}

void ask()
{
	std::optional<std::string> request;
	{
		std::lock_guard lock(mutex);
		request = question();
	}
	usb::agent::read_logs(std::move(request));
}

// Keeps what the batch has. False when it is no batch.
bool take(std::string_view body, bool journal, std::size_t &count)
{
	auto batch = journal ? parse_journal(body) : parse_batch(body);
	if (!batch) return false;
	std::lock_guard one(taking);
	{
		std::lock_guard lock(crashing);
		if (crashes.heard(Clock::now())) later(more_delay, [id = crashes.id()] { save_more(id); });
	}
	int level;
	{
		std::lock_guard lock(mutex);
		// The answer to an earlier question, such as one that came again: its entries are in the log.
		if (!asks_agent(settings) || batch->after != agent_side.cursor) return true;
		agent_side.state = batch->state;
		level = settings.level;
	}
	std::string lines;
	Counts seen;
	std::string_view crash;  // the kind
	const auto now = now_ms();
	if (batch->skipped) {
		Record record;
		record.received = now, record.via = "agent", record.skipped = batch->skipped;
		lines += to_line(record);
	}
	for (auto &record : batch->entries) {
		if (record.level > level) {
			seen.unimportant++;
			continue;
		}
		record.received = seen.lastAt = now;
		seen.received++;
		lines += to_line(record);
		// What was there at the first question may be old.
		bool restarted;
		if (crash.empty() && record.is_new) crash = crash_sign(record, restarted);
	}
	if (!lines.empty()) store->append(lines);
	if (!crash.empty()) tell_crash(crash, true);
	if (batch->cursor != batch->after && !config::atomic_write(cursor_file, batch->cursor, 0600))
		log::warn("the computer's log: cannot write {}", cursor_file);
	count = batch->entries.size();
	std::lock_guard lock(mutex);
	agent_side.cursor = batch->cursor;
	counts.received += seen.received;
	counts.unimportant += seen.unimportant;
	if (seen.lastAt) counts.lastAt = seen.lastAt;
	return true;
}

// The agent's answer, on the loop thread. The next question waits as long as 200 entries a second take, and a second when
// there was nothing, so that no agent keeps the NanoKVM busy.
void answered(std::string_view json)
{
	loop::blocking([body = std::string(json)] {
		std::size_t count = 0;
		if (!take(body, false, count)) log::debug("the computer's log: the agent sent no batch");
		auto pause = std::chrono::milliseconds(count ? count * 5 : 1000);
		loop::post([pause] { loop::after(pause, ask); });
	});
}

// --- requests -------------------------------------------------------------------------------------------------

struct Address {
	std::string interface, address, mac;
};

struct Status {
	std::string mode;
	int level = 0, port = 0;
	std::vector<std::string> senders;
	bool usb = false, listening = false;
	std::string error;
	Counts counts;
	// The agent: "waiting" (none is connected), "old" (it cannot read the log), "ok", "limited", "unavailable".
	std::string agent;
	std::vector<Address> addresses;  // the NanoKVM's, for the commands on the computer
	bool save = false, canDetect = false;  // canDetect: a crash on the screen is recognized
	std::string saveError;
	std::vector<Saved> saved;
};

std::vector<Address> own_addresses()
{
	std::vector<Address> out;
	for (const auto &i : network::interfaces()) {
		if ((i.flags & IFF_LOOPBACK) || !(i.flags & IFF_UP)) continue;
		std::string mac;
		if (i.hwaddr.size() == 6)
			for (unsigned char c : i.hwaddr) mac += std::format("{}{:02x}", mac.empty() ? "" : ":", c);
		for (const auto &a : i.addrs) {
			auto text = network::ip_string(a.ip);
			auto address = network::parse_addr(text);
			if (address && !address->link_local_unicast()) out.push_back({i.name, text, mac});
		}
	}
	return out;
}

Status status()
{
	auto addresses = own_addresses();
	auto saved = files.list();
	const bool detects = video::screen_watch::available();
	std::lock_guard lock(mutex);
	const auto able = usb::agent::logs_state();
	const bool there = able == usb::agent::Logs::able || (agent_side.sent && now_ms() - agent_side.sent < 150'000);
	std::string agent = !there ? able == usb::agent::Logs::old ? "old" : "waiting" : agent_side.state.empty() ? "ok" : agent_side.state;
	return {settings.mode, settings.level, settings.port, settings.senders, settings.usb, listening, trouble, counts, std::move(agent),
	        std::move(addresses), settings.save, detects, save_error, std::move(saved)};
}

struct Shown {
	std::uint64_t position = 0;
	std::int64_t received = 0;
	int level = -1;
	std::string via, from, time, host, source, code, text;
	bool cut = false;
	std::uint32_t skipped = 0;
};
struct Answer {
	// Another one: positions begin again, as the NanoKVM has started anew, or the log of the crash has been saved.
	std::string log;
	std::uint64_t begin = 0, end = 0;
	bool more = false;
	std::vector<Shown> entries;
	// Of a crash: when it was, and whether these are from its file.
	std::int64_t crashedAt = 0;
	bool saved = false;
};

const std::string &boot()
{
	static const std::string id = [] {
		std::string text;
		std::ifstream("/proc/sys/kernel/random/boot_id") >> text;
		return text.substr(0, 8);
	}();
	return id;
}

bool number(const std::string &text, std::uint64_t &out)
{
	auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
	return error == std::errc{} && end == text.data() + text.size();
}

// Of a crash that has no file, the log shows so much after it.
constexpr std::int64_t after_crash_ms = 15 * 60 * 1000;

// The log of a crash, and the position of its first line: of the file, or what is still in memory.
std::string crash_lines(const std::string &id, std::uint64_t &from, bool &saved)
{
	from = 0;
	auto file = files.read(id);
	saved = file.has_value();
	if (file) return std::move(*file);
	std::string lines = store->read(from);
	lines.resize(static_cast<std::size_t>(position_after(lines, from, crash_time(id).value_or(0) + after_crash_ms) - from));
	return lines;
}

Page select_crash(const std::string &id, const Query &query, bool &saved)
{
	std::uint64_t from;
	const std::string lines = crash_lines(id, from, saved);
	return select(lines, from, query);
}

std::string as_text(std::string_view lines)
{
	std::string text;
	text.reserve(lines.size());
	while (!lines.empty()) {
		auto line = lines.substr(0, lines.find('\n'));
		lines.remove_prefix(std::min(lines.size(), line.size() + 1));
		if (auto record = from_line(line)) text += to_text(*record);
	}
	return text;
}

bool read_query(const http::Request &req, Query &query)
{
	auto take = [&](const char *name, std::uint64_t highest, auto &to) {
		auto text = req.query_value(name);
		std::uint64_t value = 0;
		if (text.empty()) return true;
		if (!number(text, value) || value > highest) return false;
		to = static_cast<std::remove_reference_t<decltype(to)>>(value);
		return true;
	};
	query.source = req.query_value("source");
	query.text = req.query_value("text");
	return req.query.size() <= 2048 && take("before", UINT64_MAX, query.before) && take("after", UINT64_MAX, query.after) &&
	       take("limit", 1000, query.limit) && take("level", 7, query.level);
}

} // namespace

Access access()
{
	std::lock_guard lock(mutex);
	if (!listening) return {};
	return {settings.port, settings.senders, settings.usb};
}

std::string wanted()
{
	// The agent of the user's session does it where there is one.
	if (usb::agent::logs_state() == usb::agent::Logs::able) return {};
	std::lock_guard lock(mutex);
	return asks_agent(settings) ? std::format("logs {} {}\n", settings.level, agent_side.cursor) : std::string();
}

bool accept(std::string_view body, bool journal)
{
	{
		std::lock_guard lock(mutex);
		if (Clock::now() < agent_side.next) return false;
		agent_side.next = Clock::now() + std::chrono::milliseconds(300);
		agent_side.sent = now_ms();
	}
	std::size_t count = 0;
	return take(body, journal, count);
}

std::string crashed(std::string_view kind) { return note_crash(kind, false).id; }

bool saves_crashes()
{
	std::lock_guard lock(mutex);
	return settings.mode != "off" && settings.save;
}

Reply for_assistant(const Question &question)
{
	{
		std::lock_guard lock(mutex);
		if (!store || settings.mode == "off") return {.error = "the computer's log is off (Settings > Computer > Computer log)"};
	}
	if (!question.crash.empty() && !crash_time(question.crash)) return {.error = "no such crash"};
	Query query;
	query.level = question.level, query.limit = question.limit, query.before = question.before;
	query.source = question.source, query.text = question.text, query.masked = true;
	Page page;
	if (question.crash.empty()) {
		page = select(*store, query);
	} else {
		// The tool lists saved copies. Its page positions belong to that file even if it has since gone.
		auto file = files.read(question.crash);
		if (!file) return {.error = "the saved computer log is no longer available"};
		page = select(*file, 0, query);
	}
	Reply reply;
	reply.text = masked_text(page, 48 * 1024);
	reply.begin = page.begin, reply.more = page.more;
	for (auto &file : files.list()) reply.crashes.push_back(std::move(file.id));
	return reply;
}

void start()
{
	std::lock_guard changing(change);
	::mkdir("/run/nanokvm", 0755);
	::mkdir(store_dir, 0700);
	store = new logs::Store(store_dir, "records", log_bytes);
	if (auto cursor = fs::read_file(cursor_file); cursor && valid_cursor(*cursor)) agent_side.cursor = *cursor;
	usb::agent::on_logs(answered);
	std::ifstream file(settings_file, std::ios::binary);
	if (!file) return;
	std::string text{std::istreambuf_iterator<char>(file), {}};
	Settings saved;
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(saved, text) || !check(saved).empty()) {
		log::warn("{} is not valid: the computer's log is off", settings_file);
		return;
	}
	if (auto error = apply(saved); !error.empty()) {
		log::error("the computer's log: {}", error);
		std::lock_guard lock(mutex);
		settings = saved;
		trouble = error;
	}
	ask();
}

void stop()
{
	std::lock_guard changing(change);
	receiver.reset();
	std::lock_guard lock(mutex);
	listening = false;
}

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	router.add("GET", "/api/computer-log", auth::guarded([](http::Request &req, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		Query query;
		const std::string crash = req.query_value("crash");
		const auto crashed_at = crash_time(crash);
		if (!read_query(req, query) || (!crash.empty() && !crashed_at)) return res.json(400, R"({"code":-1,"msg":"invalid log query"})");
		http::defer(req, res, [query, crash, crashed_at](http::Response &out) {
			bool saved = false;
			auto page = crash.empty() ? select(*store, query) : select_crash(crash, query, saved);
			Answer answer{boot() + (saved ? "-" + crash : ""), page.begin, page.end, page.more, {}, crashed_at.value_or(0), saved};
			for (auto &[position, r] : page.entries)
				answer.entries.push_back({position, r.received, r.level, std::move(r.via), std::move(r.from), std::move(r.time),
				                          std::move(r.host), std::move(r.source), std::move(r.code), std::move(r.text), r.cut, r.skipped});
			api::ok(out, answer);
		});
	}, admin));
	router.add("GET", "/api/computer-log/file", auth::guarded([](http::Request &req, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		res.set_header("Content-Disposition", "attachment; filename=\"computer-log.txt\"");
		const std::string crash = req.query_value("crash");
		if (!crash.empty() && !crash_time(crash)) return res.json(400, R"({"code":-1,"msg":"no such crash"})");
		http::defer(req, res, [crash](http::Response &out) {
			std::uint64_t from = 0;
			bool saved = false;
			out.text(200, as_text(crash.empty() ? store->read(from) : crash_lines(crash, from, saved)));
		});
	}, admin));
	router.add("POST", "/api/computer-log/saved/delete", auth::guarded([](http::Request &req, http::Response &res) {
		Saved which;
		if (glz::read<glz::opts{.error_on_unknown_keys = false}>(which, req.body) || !crash_time(which.id))
			return api::err(res, -1, "no such crash");
		http::defer(req, res, [id = which.id](http::Response &out) {
			std::lock_guard one(saving);
			if (!files.remove(id)) return api::err(out, -2, "the saved log cannot be deleted");
			api::ok(out, status());
		});
	}, admin));
	router.add("GET", "/api/computer-log/settings", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) { api::ok(out, status()); });
	}, admin));
	router.add("POST", "/api/computer-log/settings", auth::guarded([](http::Request &req, http::Response &res) {
		Settings wanted;
		if (glz::read<glz::opts{.error_on_unknown_keys = false}>(wanted, req.body)) return api::err(res, -1, "invalid settings");
		if (auto error = check(wanted); !error.empty()) return api::err(res, -1, error);
		http::defer(req, res, [wanted](http::Response &out) {
			std::lock_guard changing(change);
			Settings before;
			{
				std::lock_guard lock(mutex);
				before = settings;
			}
			if (auto error = apply(wanted); !error.empty()) return api::err(out, -2, error);
			std::string json;
			(void)glz::write_json(wanted, json);
			if (!config::atomic_write(settings_file, json + "\n", 0600)) {
				(void)apply(before);
				return api::err(out, -2, "cannot write the settings");
			}
			ask();
			// The filter of the USB network reads the port from the file.
			auto usb_port = [](const Settings &s) { return listens(s) && s.usb ? s.port : 0; };
			// After a failed refresh the setting is already saved. Retry even on an identical request.
			static bool retry_usb = false;  // protected by change
			if (retry_usb || usb_port(wanted) != usb_port(before)) {
				if (auto error = usb::refresh_network(); !error.empty()) {
					retry_usb = true;
					log::error("the computer's log over USB: {}", error);
					return api::err(out, -3, "the USB network could not be set up for it");
				}
				retry_usb = false;
			}
			api::ok(out, status());
		});
	}, admin));
}

} // namespace nkos::system::computer_log
