#include "system/logs.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"
#include "system/log_archive.hpp"
#include "system/log_sanitize.hpp"
#include "system/log_store.hpp"

#include <glaze/glaze.hpp>

#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <deque>
#include <fcntl.h>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace nkos::system::logs {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr const char *archive_dir = "/var/log/nanokvm-boots";
constexpr const char *settings_file = "/etc/nkos/logs.json";
constexpr const char *run_dir = "/run/nanokvm";
constexpr const char *store_dir = "/run/nanokvm/logs";
constexpr const char *state_file = "/run/nanokvm/logs/state.json";
constexpr auto period = std::chrono::minutes(1);
constexpr auto read_window = 5s;
constexpr std::size_t reads_per_window = 6;

std::int64_t now_ms()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

std::optional<std::string> read_small(const char *path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file) return std::nullopt;
	return std::string(std::istreambuf_iterator<char>(file), {});
}

// --- the logs in RAM ------------------------------------------------------------------------------------------

// The memory for logs is 2 MiB in all: 1728 KiB here, 256 KiB of syslogd's files (nanokvm-alpine-setup) and the
// kernel's ring of 64 KiB (CONFIG_LOG_BUF_SHIFT).
struct Log {
	const char *source;
	std::size_t limit;
	// Saved this early, whatever the settings say: a quarter of the limit may go with the next line, and what is copied
	// in one go (syslogd's files, the ring) comes on top.
	std::size_t early;
	Store *store;  // never deleted: the thread that reads stderr writes until the process ends
};
std::array<Log, 3> all_logs{{{"system", 768 * 1024, 320 * 1024, nullptr},
                             {"kernel", 192 * 1024, 80 * 1024, nullptr},
                             {"application", 768 * 1024, 480 * 1024, nullptr}}};
Log &system_log = all_logs[0], &kernel_log = all_logs[1], &application_log = all_logs[2];

// How far a log is saved. On tmpfs, for the next start of the server in this boot.
struct Progress {
	std::uint64_t saved = 0;
	bool pem = false;  // within a PEM block
};
struct State {
	FileCursor syslog;
	std::uint64_t kernel = 0;
	std::map<std::string, Progress> progress;
	// How far the logs are copied to the memory card with this sequence number.
	std::uint64_t card = 0;
	std::map<std::string, Progress> card_progress;
};

struct Saving {
	bool enabled = false;
	std::string by = "minutes";  // or "size"
	int minutes = 15;
	int kib = 512;
};

bool valid(const Saving &s)
{
	return (s.by == "minutes" || s.by == "size") && s.minutes >= 1 && s.minutes <= 60 &&
	       (s.kib == 256 || s.kib == 512 || s.kib == 1024);
}

// Copying and saving, one at a time.
struct Keeper {
	std::mutex mutex;
	State state;
	KernelLog kernel;
	Saving saving;
	std::unique_ptr<Archive> archive;
	std::string boot;
	bool failed = false;
	Clock::time_point last_save = Clock::now();
};
Keeper keeper;

// For the server's own lines, which come from any thread: a save is due when they reach this position.
std::atomic<std::uint64_t> application_due{UINT64_MAX};
std::atomic<bool> started{false};

void save_if_due();

void write_application(std::string_view text)
{
	Store *store = application_log.store;
	if (!store) return;
	store->append(text);
	if (!started.load(std::memory_order_relaxed)) return;
	auto due = application_due.load(std::memory_order_relaxed);
	if (due != UINT64_MAX && store->end() >= due && application_due.compare_exchange_strong(due, UINT64_MAX))
		loop::blocking(save_if_due);
}

// --- native stderr --------------------------------------------------------------------------------------------

std::atomic<int> original_stderr{-1};

std::string stamp()
{
	timespec ts{};
	clock_gettime(CLOCK_REALTIME, &ts);
	tm t{};
	localtime_r(&ts.tv_sec, &t);
	char buf[32];
	std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &t);
	return std::format("{}.{:03}", buf, ts.tv_nsec / 1000000);
}

void read_native(int fd)
{
	constexpr std::size_t line_bytes = 4096, lines_per_second = 20;
	std::string line;
	bool cut = false;
	Clock::time_point window{};
	std::size_t written = 0, dropped = 0;
	auto emit = [&](std::string text) {
		auto t = Clock::now();
		if (t - window >= 1s) {
			if (dropped) write_application(std::format("[{}] [native] {} more lines dropped\n", stamp(), dropped));
			window = t;
			written = dropped = 0;
		}
		if (written >= lines_per_second) {
			dropped++;
			return;
		}
		written++;
		write_application(std::format("[{}] [native] {}\n", stamp(), text));
	};
	char buf[4096];
	for (;;) {
		ssize_t n = ::read(fd, buf, sizeof buf);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		for (ssize_t i = 0; i < n; i++) {
			if (buf[i] == '\n') {
				while (!line.empty() && line.back() == '\r') line.pop_back();
				if (cut) line += " [cut]";
				emit(std::move(line));
				line.clear();
				cut = false;
			} else if (line.size() < line_bytes) {
				line += buf[i];
			} else {
				cut = true;
			}
		}
	}
	if (!line.empty()) emit(cut ? line + " [cut]" : line);
	::close(fd);
	restore_native_stderr();
}

// --- copying and saving ---------------------------------------------------------------------------------------

std::string syslog_dir()
{
	// /var/log: an image whose syslog has a configuration of its own.
	struct stat st{};
	return ::stat("/run/log/messages", &st) == 0 ? "/run/log" : "/var/log";
}

void keep_state()
{
	std::string json;
	(void)glz::write_json(keeper.state, json);
	(void)config::atomic_write(state_file, json, 0600);
}

// Copies what syslogd and the kernel have since. False when the source cannot be read. The caller holds keeper.mutex.
bool copy_log(const Log &log)
{
	auto &state = keeper.state;
	auto before = log.store->end();
	bool ok = true;
	if (&log == &system_log) ok = copy_syslog(syslog_dir(), state.syslog, *log.store);
	else if (&log == &kernel_log) ok = keeper.kernel.copy(state.kernel, *log.store);
	if (&log != &application_log && log.store->end() != before) keep_state();
	return ok;
}

std::uint64_t unsaved(const Log &log)
{
	auto saved = keeper.state.progress[log.source].saved, end = log.store->end();
	return end > saved ? end - saved : 0;
}

std::int64_t boot_started_ms()
{
	double up = 0;
	if (FILE *f = std::fopen("/proc/uptime", "r")) {
		if (std::fscanf(f, "%lf", &up) != 1) up = 0;
		std::fclose(f);
	}
	return now_ms() - static_cast<std::int64_t>(up * 1000);
}

bool save_log(const Log &log, Archive &archive, Progress &progress)
{
	bool first = progress.saved == 0 || !archive.has(log.source);
	if (first) progress = {};
	// An earlier release saved this boot too when the server was updated without a reboot. Its lines stay.
	auto old = first ? archive.read("current", log.source) : std::nullopt;
	bool anew = first && !old;
	std::uint64_t from = progress.saved;
	std::string text = log.store->read(from);
	text.resize(text.rfind('\n') + 1);  // npos + 1 is 0
	if (text.empty()) return true;
	std::string lines;
	if (from > progress.saved && !first) {
		lines = "[nanokvm] lines are missing here: they were dropped before a save\n";
		progress.pem = false;
	}
	bool pem = progress.pem;
	auto clean = sanitize_batch(text, pem);
	if (!clean.content.empty()) lines += clean.content + "\n";
	if (old) lines = std::string(lines_after(old->content, lines));
	if (!archive.write(log.source, lines, anew)) return false;
	progress = {from + text.size(), pem};
	return true;
}

// Writes what is new to the card; nothing new writes nothing. The caller holds keeper.mutex.
void save()
{
	auto at = Clock::now();
	std::uint64_t bytes = 0;
	for (const auto &log : all_logs) bytes += unsaved(log);
	bool ok = keeper.archive != nullptr;
	if (ok && bytes > 0) {
		bool created = false;
		ok = keeper.archive->prepare(boot_started_ms(), created);
		for (const auto &log : all_logs) ok = ok && save_log(log, *keeper.archive, keeper.state.progress[log.source]);
		keep_state();
	}
	if (ok) keeper.last_save = at;
	bool was = keeper.failed;
	keeper.failed = !ok;
	if (!ok && !was) log::warn("cannot save the logs to {}", archive_dir);
	if (ok && was) log::info("the logs are saved to {} again", archive_dir);
}

bool save_due()
{
	if (!keeper.saving.enabled) return false;
	std::uint64_t bytes = 0;
	for (const auto &log : all_logs) {
		if (unsaved(log) >= log.early) return true;
		bytes += unsaved(log);
	}
	if (keeper.saving.by == "size") return bytes >= static_cast<std::uint64_t>(keeper.saving.kib) * 1024;
	// The timer that calls this is not exact.
	return Clock::now() - keeper.last_save >= std::chrono::minutes(keeper.saving.minutes) - 5s;
}

// After a failure only the timer tries again.
void set_application_due()
{
	bool waits = keeper.saving.enabled && !keeper.failed;
	application_due = waits ? keeper.state.progress[application_log.source].saved + application_log.early : UINT64_MAX;
}

void save_if_due()
{
	std::lock_guard lock(keeper.mutex);
	for (const auto &log : all_logs) (void)copy_log(log);
	if (save_due()) save();
	set_application_due();
}

void schedule()
{
	loop::after(period, [] {
		loop::blocking(save_if_due);
		schedule();
	});
}

// --- the log viewer --------------------------------------------------------------------------------------------

struct Snapshot {
	bool archiveAvailable = false;
	std::string boot, source, state = "unavailable";
	std::string content;
	int lines = 0;
	bool truncated = false;
	std::int64_t collectedAt = 0;
};

struct BootInfo {
	std::string id;
	std::int64_t startedAt = 0, savedAt = 0;
};

// Six reads in five seconds, of all clients together.
bool may_read()
{
	static std::mutex mutex;
	static std::deque<Clock::time_point> reads;
	std::lock_guard lock(mutex);
	auto now = Clock::now();
	while (!reads.empty() && now - reads.front() >= read_window) reads.pop_front();
	if (reads.size() >= reads_per_window) return false;
	reads.push_back(now);
	return true;
}

Snapshot read_log(const std::string &source, const std::string &boot)
{
	Snapshot s;
	s.boot = boot;
	s.source = source;
	s.collectedAt = now_ms();
	std::string text;
	{
		std::lock_guard lock(keeper.mutex);
		s.archiveAvailable = !(keeper.saving.enabled && keeper.failed);
		if (boot == "current") {
			for (const auto &log : all_logs) {
				if (log.source != source || !log.store || !copy_log(log)) continue;
				std::uint64_t from = 0;
				text = log.store->read(from);
				s.truncated = from > 0;
				s.state = "ready";
			}
		} else if (auto saved = keeper.archive ? keeper.archive->read(boot, source) : std::nullopt) {
			text = std::move(saved->content);
			s.truncated = saved->truncated;
			s.collectedAt = saved->saved_at;
			s.state = "ready";
		}
	}
	if (s.state != "ready") return s;
	auto clean = sanitize_tail(text, false);
	s.content = std::move(clean.content);
	s.lines = clean.lines;
	s.truncated = s.truncated || clean.truncated;
	if (s.content.empty()) s.state = "empty";
	return s;
}

struct SavingStatus {
	bool enabled = false;
	std::string by;
	int minutes = 0, kib = 0;
	bool failed = false;
};

SavingStatus saving_status()
{
	const auto &s = keeper.saving;
	return {s.enabled, s.by, s.minutes, s.kib, s.enabled && keeper.failed};
}

// Go's url.ParseQuery: & separated, no ';', valid escapes.
bool parse_query(const std::string &raw, std::multimap<std::string, std::string> &out)
{
	auto unescape = [](std::string_view s, std::string &v) {
		for (std::size_t i = 0; i < s.size(); i++) {
			if (s[i] == '%') {
				if (i + 2 >= s.size() || !std::isxdigit(static_cast<unsigned char>(s[i + 1])) ||
				    !std::isxdigit(static_cast<unsigned char>(s[i + 2])))
					return false;
				v += static_cast<char>(std::stoi(std::string(s.substr(i + 1, 2)), nullptr, 16));
				i += 2;
			} else {
				v += s[i] == '+' ? ' ' : s[i];
			}
		}
		return true;
	};
	for (std::size_t start = 0; start <= raw.size();) {
		auto end = raw.find('&', start);
		if (end == std::string::npos) end = raw.size();
		std::string_view part(raw.data() + start, end - start);
		start = end + 1;
		if (part.empty()) {
			if (end == raw.size()) break;
			continue;
		}
		if (part.find(';') != std::string_view::npos) return false;
		auto eq = part.find('=');
		std::string key, value;
		if (!unescape(part.substr(0, eq), key)) return false;
		if (eq != std::string_view::npos && !unescape(part.substr(eq + 1), value)) return false;
		out.emplace(key, value);
		if (end == raw.size()) break;
	}
	return true;
}

} // namespace

void restore_native_stderr()
{
	int fd = original_stderr.load();
	if (fd >= 0) ::dup3(fd, 2, 0);
}

void capture_native_stderr()
{
	int p[2];
	if (::pipe2(p, O_CLOEXEC) != 0) return;
	int original = ::fcntl(2, F_DUPFD_CLOEXEC, 3);
	if (original < 0 || ::dup3(p[1], 2, 0) < 0) {
		::close(p[0]);
		::close(p[1]);
		if (original >= 0) ::close(original);
		return;
	}
	// A full pipe drops writes instead of blocking a native thread.
	::fcntl(2, F_SETFL, ::fcntl(2, F_GETFL) | O_NONBLOCK);
	::close(p[1]);
	original_stderr = original;
	std::thread(read_native, p[0]).detach();
}

void init()
{
	std::string boot = read_small("/proc/sys/kernel/random/boot_id").value_or("");
	while (!boot.empty() && (boot.back() == '\n' || boot.back() == ' ')) boot.pop_back();
	::mkdir(run_dir, 0755);
	::mkdir(store_dir, 0700);
	std::lock_guard lock(keeper.mutex);
	if (auto text = read_small(state_file); text && glz::read<glz::opts{.error_on_unknown_keys = false}>(keeper.state, *text))
		keeper.state = {};
	bool rotated = true;
	if (!boot.empty()) {
		keeper.boot = boot;
		keeper.archive = std::make_unique<Archive>(archive_dir, boot);
		rotated = keeper.archive->rotate();
	}
	for (auto &log : all_logs) {
		auto *store = new Store(store_dir, log.source, log.limit);
		// The first start after an update from a release that kept this log only on the card.
		if (&log == &application_log && store->end() == 0 && keeper.archive && rotated)
			if (auto old = keeper.archive->read("current", log.source)) {
				store->append(old->content);
				keeper.state.progress[log.source] = {store->end(), false};
				keep_state();
			}
		log.store = store;
	}
	log::set_sink(write_application);
	if (!rotated) log::warn("cannot move the saved logs in {}", archive_dir);
	if (auto text = read_small(settings_file)) {
		Saving saving;
		if (glz::read<glz::opts{.error_on_unknown_keys = false}>(saving, *text) || !valid(saving))
			log::warn("{} is not valid: the logs are not saved", settings_file);
		else keeper.saving = saving;
	}
}

void start()
{
	started = true;
	loop::blocking(save_if_due);
	schedule();
}

std::string copy_to_card(const std::string &dir, std::uint64_t card, std::uint64_t reserve, bool &made)
{
	std::lock_guard lock(keeper.mutex);
	if (keeper.boot.empty()) return "io";
	for (const auto &log : all_logs) (void)copy_log(log);
	if (keeper.state.card != card) {
		keeper.state.card = card;
		keeper.state.card_progress.clear();
	}
	Archive archive(dir, keeper.boot, reserve);
	bool created = false, ok = archive.prepare(boot_started_ms(), created);
	for (const auto &log : all_logs) {
		auto &progress = keeper.state.card_progress[log.source];
		const auto before = progress.saved;
		ok = ok && save_log(log, archive, progress);
		made = made || (ok && progress.saved != before);
	}
	keep_state();
	if (ok) return "";
	return archive.trouble() == Archive::Trouble::space ? "space" : archive.trouble() == Archive::Trouble::foreign ? "logFolder" : "io";
}

void flush()
{
	started = false;
	std::lock_guard lock(keeper.mutex);
	for (const auto &log : all_logs) (void)copy_log(log);
	if (keeper.saving.enabled) save();
}

void add_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/vm/logs", auth::guarded([](http::Request &req, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		res.set_header("X-Content-Type-Options", "nosniff");
		std::multimap<std::string, std::string> query;
		bool ok = req.query.size() <= 128 && parse_query(req.query, query);
		for (const auto &[key, value] : query)
			if ((key != "source" && key != "boot") || query.count(key) != 1) ok = false;
		if (!ok) return res.json(400, R"({"code":-1,"msg":"invalid log query"})");
		std::string source = query.count("source") ? query.find("source")->second : "";
		std::string boot = query.count("boot") ? query.find("boot")->second : "";
		if (source.empty()) source = "system";
		if (boot.empty()) boot = "current";
		bool valid_source = source == "system" || source == "kernel" || source == "application";
		bool valid_boot = boot == "current" || boot == "previous" || boot == "older";
		if (!valid_source || !valid_boot) return res.json(400, R"({"code":-1,"msg":"unsupported log source"})");
		if (!may_read()) {
			res.set_header("Retry-After", "5");
			return res.json(429, R"({"code":-1,"msg":"log read rate exceeded"})");
		}
		http::defer(req, res, [source, boot](http::Response &out) {
			std::string json;
			(void)glz::write_json(read_log(source, boot), json);
			out.json(200, R"({"code":0,"data":)" + json + R"(,"msg":"success"})");
		});
	}, admin));
	router.add("GET", "/api/vm/logs/boots", auth::guarded([](http::Request &req, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		http::defer(req, res, [](http::Response &out) {
			std::vector<BootInfo> boots{{"current", boot_started_ms(), 0}};
			std::lock_guard lock(keeper.mutex);
			if (keeper.archive)
				for (const auto &saved : keeper.archive->boots()) {
					if (saved.slot == "current") boots[0].savedAt = saved.saved_at;
					else boots.push_back({saved.slot, saved.started_at, saved.saved_at});
				}
			std::string list;
			(void)glz::write_json(boots, list);
			bool available = !(keeper.saving.enabled && keeper.failed);
			out.json(200, std::format(R"({{"code":0,"data":{{"archiveAvailable":{},"boots":{}}},"msg":"success"}})", available, list));
		});
	}, admin));
	// Whether, and when, the logs are saved to the card.
	router.add("GET", "/api/vm/logs/saving", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			std::lock_guard lock(keeper.mutex);
			api::ok(out, saving_status());
		});
	}, admin));
	router.add("POST", "/api/vm/logs/saving", auth::guarded([](http::Request &req, http::Response &res) {
		Saving saving;
		if (glz::read<glz::opts{.error_on_unknown_keys = false}>(saving, req.body) || !valid(saving))
			return api::err(res, -1, "invalid settings");
		http::defer(req, res, [saving](http::Response &out) {
			std::string json;
			(void)glz::write_json(saving, json);
			std::lock_guard lock(keeper.mutex);
			if (!config::atomic_write(settings_file, json + "\n", 0644)) return api::err(out, -2, "cannot write the settings");
			bool was = keeper.saving.enabled;
			keeper.saving = saving;
			if (!saving.enabled) keeper.failed = false;
			if (saving.enabled && !was) {
				for (const auto &log : all_logs) (void)copy_log(log);
				save();
			}
			set_application_due();
			api::ok(out, saving_status());
		});
	}, admin));
}

} // namespace nkos::system::logs
