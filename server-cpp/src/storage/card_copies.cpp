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
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <vector>

namespace nkos::storage::copies {

namespace fs = std::filesystem;
using files::Fd;

namespace {

constexpr const char *choice_file = "/etc/nkos/card-copies.json";
constexpr std::size_t kept_backups = 10, kept_recordings = 40, kept_crashes = 20;
constexpr std::int64_t clock_from = 1796083200;   // 1 December 2026: no copy was made before
constexpr auto logs_every = std::chrono::minutes(10);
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

// The oldest go until count are left, and before them those from after horizon: the clock was wrong.
void keep(const std::string &folder, std::string_view end, std::size_t count, const std::string &horizon = {})
{
	auto all = names(folder);
	std::erase_if(all, [&](const std::string &name) { return !name.ends_with(end); });
	if (!horizon.empty()) std::stable_partition(all.begin(), all.end(), [&](const std::string &name) { return name > horizon; });
	std::error_code e;
	for (std::size_t i = 0; i + count < all.size(); i++) fs::remove_all(folder + "/" + all[i], e);
}

// Whole or not at all: the name comes last.
std::string copy_file(const std::string &from, const std::string &to)
{
	Fd in(::open(from.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
	struct stat st{};
	if (in.fd < 0 || ::fstat(in.fd, &st) != 0 || !S_ISREG(st.st_mode)) return "";   // gone meanwhile
	const std::string part = to + std::string(unfinished);
	struct statvfs sv{};
	if (::statvfs(fs::path(to).parent_path().c_str(), &sv) != 0) return reason_of(errno);
	if (std::uint64_t(sv.f_bavail) * sv.f_frsize < static_cast<std::uint64_t>(st.st_size) + reserve) return "space";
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
		also(make_folder(to.folder));
		if (reason.empty() && choice.settings) also(copy_settings(choice, to, std::time(nullptr), always));
		if (choice.recordings && !loop::stopping()) also(copy_crashes("/data/.nanokvm/recordings", "/var/log/nanokvm-crash", to));
		const auto at = std::chrono::steady_clock::now();
		if (choice.logs && !loop::stopping() && (always || logs_card != to.card || at - logs_at >= logs_every)) {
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
	std::lock_guard lock(mu);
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
	auto name_at = [](std::int64_t at) { return std::string(backup_start) + stamp(at) + std::string(backup_end); };
	// After a start the clock may be a little behind, and before the first look at a time server far off.
	if (now < clock_from) return "";
	const std::string horizon = name_at(now + day);
	std::string last;
	for (const auto &name : names(folder))
		if (name.starts_with(backup_start) && name.ends_with(backup_end) && name <= horizon) last = name;
	if (!always && last > name_at(now - period)) return "";
	std::string why;
	auto update = osupdate::lock(why);
	if (!update) return "busy";
	auto archive = recovery::live().snapshot(why);
	auto data = archive ? recovery::seal(*archive, choice.password, why) : std::nullopt;
	if (!data) {
		log::warn("settings backup for the SD card: {}", why);
		return "io";
	}
	if (auto e = make_folder(folder); !e.empty()) return e;
	const std::string name = folder + "/" + name_at(now);
	if (!config::atomic_write(name, *data, 0600)) return reason_of(errno);
	keep(folder, backup_end, kept_backups, horizon);
	return "";
}

std::string copy_crashes(const std::string &recordings, const std::string &crashes, const Target &to)
{
	const std::string folder = to.folder + "/crashes", kernel = to.folder + "/kernel-crashes";
	auto there = names(folder);
	const auto has = [](const std::vector<std::string> &all, const std::string &name) { return std::binary_search(all.begin(), all.end(), name); };
	bool made = false;
	for (const auto &name : names(recordings)) {
		auto copy = recording_name(name);
		// Older than all that are kept there: it was, and has made room.
		if (copy.empty() || has(there, copy) || (there.size() >= kept_recordings && copy < there.front())) continue;
		if (!made)
			if (auto e = make_folder(folder); !e.empty()) return e;
		made = true;
		if (auto e = copy_file(recordings + "/" + name, folder + "/" + copy); !e.empty()) return e;
	}
	if (made) {
		keep(folder, ".mp4", kept_recordings);
		(void)sync_folder(folder);
	}
	there = names(kernel);
	for (const auto &name : names(crashes)) {
		if (has(there, name) || name.empty() || name[0] < '0' || name[0] > '9' || (there.size() >= kept_crashes && name < there.front())) continue;
		const std::string part = kernel + "/" + name + std::string(unfinished);
		std::error_code e;
		fs::remove_all(part, e);
		if (auto f = make_folder(part); !f.empty()) return f;
		for (const auto &file : names(crashes + "/" + name))
			if (auto f = copy_file(crashes + "/" + name + "/" + file, part + "/" + file); !f.empty()) return f;
		if (!sync_folder(part) || ::rename(part.c_str(), (kernel + "/" + name).c_str()) != 0) return reason_of(errno);
		keep(kernel, "Z", kept_crashes);
		(void)sync_folder(kernel);
	}
	return "";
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
			std::lock_guard lock(mu);
			auto choice = load();
			if (choice.any()) pass(choice, true);
			api::send(out, 0, "success", status_json(choice));
		});
	}, admin));
}

} // namespace nkos::storage::copies
