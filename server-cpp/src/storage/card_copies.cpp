#include "storage/card_copies.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"
#include "osupdate/osupdate.hpp"
#include "recovery/recovery.hpp"
#include "storage/card.hpp"
#include "storage/data_files.hpp"
#include "system/logs.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <filesystem>
#include <format>
#include <mutex>
#include <set>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <vector>

namespace nkos::storage::copies {

namespace fs = std::filesystem;
using files::Fd;

namespace {

constexpr const char *choice_file = "/etc/nkos/card-copies.json";
constexpr std::size_t kept_backups = 10, kept_recordings = 20, kept_crashes = 20;
constexpr std::int64_t clock_from = 1796083200;   // 1 December 2026: no copy was made before
constexpr auto logs_every = std::chrono::minutes(10), retry_every = std::chrono::minutes(10);
constexpr std::uint64_t reserve = 64ull << 20;   // left free on the card
constexpr std::string_view backup_start = "NanoKVM-settings-", backup_end = ".nkos", unfinished = ".part";

// 20261230T031209Z: the same name wherever and whenever a copy is looked for, and in the order of time.
std::string stamp(std::int64_t at)
{
	auto t = static_cast<std::time_t>(at);
	std::tm tm{};
	gmtime_r(&t, &tm);
	char text[32];
	std::strftime(text, sizeof text, "%Y%m%dT%H%M%SZ", &tm);
	return text;
}

// The names in a folder in order; none when it is not there.
std::vector<std::string> names(const std::string &folder)
{
	std::vector<std::string> out;
	std::error_code e;
	for (fs::directory_iterator it(folder, e), end; !e && it != end; it.increment(e)) out.push_back(it->path().filename().string());
	std::sort(out.begin(), out.end());
	return out;
}

std::string reason_of(int e) { return e == ENOSPC || e == EFBIG ? "space" : e == EROFS ? "readOnly" : "io"; }

bool sync_folder(const std::string &folder)
{
	Fd fd(::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
	return fd.fd >= 0 && ::fsync(fd.fd) == 0;
}

std::string make_folder(const std::string &folder)
{
	std::error_code e;
	fs::create_directories(folder, e);
	return e ? reason_of(e.value()) : "";
}

bool is_stamp(std::string_view s)
{
	if (s.size() != 16 || s[8] != 'T' || s[15] != 'Z') return false;
	for (std::size_t i = 0; i < 15; i++)
		if (i != 8 && (s[i] < '0' || s[i] > '9')) return false;
	return true;
}

// What a copy's name says it is a copy of, in the order of time; "" for a file that is not one: the user's own.
using Key = std::string (*)(std::string_view name);
std::string backup_key(std::string_view name)
{
	if (!name.starts_with(backup_start) || !name.ends_with(backup_end) || name.size() != backup_start.size() + 16 + backup_end.size()) return {};
	name.remove_prefix(backup_start.size());
	return is_stamp(name.substr(0, 16)) ? std::string(name.substr(0, 16)) : "";
}
// The parts of a recording have one key.
std::string recording_key(std::string_view name)
{
	if (name.size() < 24 || !is_stamp(name.substr(0, 16)) || name[16] != '-' || !name.ends_with(".mp4")) return {};
	return std::string(name.substr(0, name.rfind('-')));
}
// 000001-20261230T031209Z: the number begins again with a new system, the time does not.
std::string crash_key(std::string_view name)
{
	return name.size() == 23 && name[6] == '-' && is_stamp(name.substr(7)) ? std::string(name.substr(7)) : "";
}

std::set<std::string> keys(const std::vector<std::string> &all, Key key)
{
	std::set<std::string> out;
	for (const auto &name : all)
		if (auto k = key(name); !k.empty()) out.insert(std::move(k));
	return out;
}

// The oldest go until count are left, and before them those from after horizon: the clock was wrong.
void keep(const std::string &folder, Key key, std::size_t count, const std::string &horizon = "9")
{
	auto all = names(folder);
	auto there = keys(all, key);
	std::error_code e;
	while (there.size() > count) {
		auto old = *there.rbegin() > horizon ? std::prev(there.end()) : there.begin();
		for (const auto &name : all)
			if (key(name) == *old) fs::remove_all(folder + "/" + name, e);
		there.erase(old);
	}
}

// What a power cut or a pulled card left of a copy.
void remove_unfinished(const std::string &folder, Key key)
{
	std::error_code e;
	for (const auto &name : names(folder))
		if (name.ends_with(unfinished) && !key(std::string_view(name).substr(0, name.size() - unfinished.size())).empty())
			fs::remove_all(folder + "/" + name, e);
}

bool room(const std::string &folder, std::uint64_t bytes)
{
	struct statvfs sv{};
	return ::statvfs(folder.c_str(), &sv) == 0 && std::uint64_t(sv.f_bavail) * sv.f_frsize >= bytes + reserve;
}

// Whole or not at all: the name comes last.
std::string copy_file(const std::string &from, const std::string &to)
{
	Fd in(::open(from.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
	struct stat st{};
	if (in.fd < 0 || ::fstat(in.fd, &st) != 0 || !S_ISREG(st.st_mode)) return "";   // gone meanwhile
	const std::string part = to + std::string(unfinished);
	if (!room(fs::path(to).parent_path(), static_cast<std::uint64_t>(st.st_size))) return "space";
	Fd out(::open(part.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600));
	if (out.fd < 0) return reason_of(errno);
	std::string data(1 << 20, '\0');
	std::uint64_t unsynced = 0;
	int failure = 0;
	for (;;) {
		ssize_t n = ::read(in.fd, data.data(), data.size());
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) {
			failure = n < 0 ? errno : 0;
			break;
		}
		for (ssize_t done = 0; done < n && !failure;) {
			ssize_t w = ::write(out.fd, data.data() + done, static_cast<std::size_t>(n - done));
			if (w > 0) done += w;
			else if (w == 0 || errno != EINTR) failure = w == 0 ? EIO : errno;
		}
		if (loop::stopping()) failure = ECANCELED;
		// So that a long copy does not fill the memory.
		if (!failure && (unsynced += static_cast<std::uint64_t>(n)) >= (16u << 20)) {
			unsynced = 0;
			if (::fdatasync(out.fd) != 0) failure = errno;
		}
		if (failure) break;
	}
	if (!failure && ::fsync(out.fd) != 0) failure = errno;
	if (!failure && ::rename(part.c_str(), to.c_str()) != 0) failure = errno;
	if (!failure) return "";
	(void)::unlink(part.c_str());
	return reason_of(failure);
}

// "1767064329-bsod-1.mp4" as 20261230T031209Z-bsod-1.mp4
std::string recording_name(const std::string &name)
{
	auto dash = name.find('-');
	if (dash == std::string::npos || dash == 0 || dash > 12 || name.substr(0, dash).find_first_not_of("0123456789") != std::string::npos ||
	    !name.ends_with(".mp4"))
		return {};
	return stamp(std::stoll(name.substr(0, dash))) + name.substr(dash);
}

struct Result {
	std::int64_t at = 0;   // when everything was last copied, 0: not since the start
	std::string reason;
};
std::mutex mu;   // one pass or change at a time
std::chrono::steady_clock::time_point logs_at;   // when the logs were copied, to the card logs_card
std::uint64_t logs_card = 0;
// The last settings backup that failed, on the card backup_card: making one takes seconds of the processor.
std::chrono::steady_clock::time_point backup_failed_at;
std::uint64_t backup_card = 0;
std::string backup_failure;
std::mutex result_mutex;
Result result;

Choice load()
{
	Choice c;
	std::string text;
	if (go::read_file(choice_file, text)) return {};
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(c, text) || (c.every != "day" && c.every != "week")) {
		log::warn("{} is not valid: nothing is copied to the card", choice_file);
		return {};
	}
	return c;
}

// Holds mu.
void pass(const Choice &choice, bool always)
{
	Fd root;
	auto disk = card::find();
	std::string reason;
	if (auto e = card::open(root.fd)) reason = e.tag.empty() ? "io" : e.tag;
	else {
		// By the open directory: once the card is pulled out, nothing lands in the folder below its mount point.
		const Target to{"/proc/self/fd/" + std::to_string(root.fd) + "/NanoKVM", disk ? disk->sequence : 0};
		auto also = [&](std::string failure) {
			if (reason.empty()) reason = std::move(failure);
		};
		const auto at = std::chrono::steady_clock::now();
		also(disk && disk->read_only ? "readOnly" : make_folder(to.folder));
		const bool writable = reason.empty();
		if (writable && choice.settings) {
			if (always || backup_failure.empty() || backup_card != to.card || at - backup_failed_at >= retry_every) {
				backup_failure = copy_settings(choice, to, std::time(nullptr), always);
				backup_failed_at = at;
				backup_card = to.card;
			}
			also(backup_failure);
		}
		if (writable && choice.recordings && !loop::stopping()) also(copy_crashes("/data/.nanokvm/recordings", "/var/log/nanokvm-crash", to));
		if (writable && choice.logs && !loop::stopping() && (always || logs_card != to.card || at - logs_at >= logs_every)) {
			if (system::logs::copy_to_card(to.folder + "/logs", to.card)) logs_at = at, logs_card = to.card;
			else also("io");
		}
	}
	std::lock_guard lock(result_mutex);
	if (!reason.empty() && reason != result.reason) log::warn("copies to the SD card: {}", reason);
	result.reason = reason;
	if (reason.empty()) result.at = std::time(nullptr);
}

void watch()
{
	loop::after(std::chrono::minutes(1), [] {
		loop::blocking([] {
			{
				std::lock_guard lock(mu);
				// Without a card, or with one that was ejected or is in use otherwise, there is nothing to tell.
				if (auto choice = load(); choice.any())
					if (auto state = card::status().state; state == "mounted" || state == "ready") pass(choice, false);
			}
			loop::post(watch);
		});
	});
}

std::string status_json(const Choice &c)
{
	std::lock_guard lock(result_mutex);
	return std::format(R"({{"settings":{},"every":{},"password":{},"recordings":{},"logs":{},"at":{},"reason":{}}})", c.settings,
	                   gojson::quote(c.every), !c.password.empty(), c.recordings, c.logs, result.at, gojson::quote(result.reason));
}

void set(const std::string &body, http::Response &res)
{
	Choice c;
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(c, body) || (c.every != "day" && c.every != "week"))
		return api::err(res, -1, "path");
	// A pass copies for minutes when there are many recordings.
	std::unique_lock lock(mu, std::try_to_lock);
	if (!lock) return api::err(res, -4, "busy");
	if (c.password.empty()) c.password = load().password;
	if (c.settings && (c.password.size() < 6 || c.password.size() > 256)) return api::err(res, -2, "password");
	std::string json;
	(void)glz::write_json(c, json);
	if (!config::atomic_write(choice_file, json, 0600)) return api::err(res, -3, "io");
	api::send(res, 0, "success", status_json(c));
}

} // namespace

std::string copy_settings(const Choice &choice, const Target &to, std::int64_t now, bool always)
{
	const std::string folder = to.folder + "/settings";
	const std::int64_t day = 86400, period = choice.every == "week" ? 7 * day : day;
	// After a start the clock may be a little behind, and before the first look at a time server far off.
	if (now < clock_from) return "clock";
	const std::string horizon = stamp(now + day);
	auto there = keys(names(folder), backup_key);
	auto next = there.upper_bound(horizon);
	if (!always && next != there.begin() && *std::prev(next) > stamp(now - period)) return "";
	if (auto e = make_folder(folder); !e.empty()) return e;
	if (!room(folder, recovery::max_archive)) return "space";
	std::string why;
	auto update = osupdate::lock(why);
	if (!update) return "busy";
	auto archive = recovery::live().snapshot(why);
	auto data = archive ? recovery::seal(*archive, choice.password, why) : std::nullopt;
	if (!data) {
		log::warn("settings backup for the SD card: {}", why);
		return "io";
	}
	// What atomic_write leaves when the power is cut.
	std::error_code ignored;
	for (const auto &name : names(folder))
		if (name.starts_with("." + std::string(backup_start)) && name.find(".tmp-") != std::string::npos) fs::remove(folder + "/" + name, ignored);
	const std::string name = folder + "/" + std::string(backup_start) + stamp(now) + std::string(backup_end);
	if (!config::atomic_write(name, *data, 0600)) return reason_of(errno);
	keep(folder, backup_key, kept_backups, horizon);
	return "";
}

std::string copy_crashes(const std::string &recordings, const std::string &crashes, const Target &to)
{
	const std::string folder = to.folder + "/crashes", kernel = to.folder + "/kernel-crashes";
	std::string reason;
	// One that does not fit does not hold up the others; anything else is the card's trouble.
	auto over = [&](std::string failure) {
		if (reason.empty()) reason = failure;
		return !failure.empty() && failure != "space";
	};
	// Not there, and not older than all that are kept: that one was there and has made room.
	auto wanted = [](const std::vector<std::string> &there, const std::string &name, Key key, std::size_t count) {
		if (std::binary_search(there.begin(), there.end(), name)) return false;
		auto kept = keys(there, key);
		return kept.size() < count || key(name) >= *kept.begin();
	};
	remove_unfinished(folder, recording_key);
	remove_unfinished(kernel, crash_key);
	bool made = false;
	auto there = names(folder);
	for (const auto &name : names(recordings)) {
		auto copy = recording_name(name);
		if (copy.empty() || !wanted(there, copy, recording_key, kept_recordings)) continue;
		if (over(make_folder(folder)) || over(copy_file(recordings + "/" + name, folder + "/" + copy))) return reason;
		made = true;
	}
	if (made) {
		keep(folder, recording_key, kept_recordings);
		(void)sync_folder(folder);
	}
	there = names(kernel);
	for (const auto &name : names(crashes)) {
		if (crash_key(name).empty() || !wanted(there, name, crash_key, kept_crashes)) continue;
		const std::string part = kernel + "/" + name + std::string(unfinished);
		if (over(make_folder(part))) return reason;
		bool whole = true;
		for (const auto &file : names(crashes + "/" + name)) {
			auto failure = copy_file(crashes + "/" + name + "/" + file, part + "/" + file);
			whole = whole && failure.empty();
			if (over(std::move(failure))) return reason;
		}
		if (!whole) continue;
		if (!sync_folder(part) || ::rename(part.c_str(), (kernel + "/" + name).c_str()) != 0) return reason_of(errno);
		keep(kernel, crash_key, kept_crashes);
		(void)sync_folder(kernel);
	}
	return reason;
}

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	if (card::slot()) loop::post(watch);
	router.add("GET", "/api/storage/card/copies", auth::guarded([](http::Request &req, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		http::defer(req, res, [](http::Response &out) { api::send(out, 0, "success", status_json(load())); });
	}, admin));
	router.add("POST", "/api/storage/card/copies", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [body = req.body](http::Response &out) { set(body, out); });
	}, auth::Guard{{"admin"}, true}));
	router.add("POST", "/api/storage/card/copies/run", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			std::unique_lock lock(mu, std::try_to_lock);
			if (!lock) return api::err(out, -4, "busy");
			auto choice = load();
			if (choice.any()) pass(choice, true);
			api::send(out, 0, "success", status_json(choice));
		});
	}, admin));
}

} // namespace nkos::storage::copies
