#include "system/time_settings.hpp"

#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/fs.hpp"
#include "common/log.hpp"
#include "common/oserr.hpp"
#include "common/process.hpp"
#include "common/tz.hpp"
#include "config/config.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <format>
#include <fstream>
#include <mutex>
#include <sstream>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

namespace nkos::system {

namespace {

constexpr const char *etc = "/etc";
constexpr const char *crond_zone_stale = "/run/nanokvm/crond-zone-stale";
constexpr const char *web_title_file = "/etc/nkos/web-title";

struct TimeConfig {
	std::vector<std::string> servers{"0.pool.ntp.org", "1.pool.ntp.org", "2.pool.ntp.org", "3.pool.ntp.org"};
	std::string timezone = "UTC";
	std::string format = "24";
	std::string dateFormat = "auto";
};

std::mutex store_mutex;

struct ClockReq {
	std::int64_t now = 0;
};

using fs::read_file;

// A settings file: its text, nullopt when it does not exist, or nullopt and error set when it exists and cannot be
// read (nothing may then be written in its place).
std::optional<std::string> read_setting(const std::string &path, std::string &error)
{
	std::string data;
	const char *op = nullptr;
	int e = read_file(path, data, &op);
	if (e == 0) return data;
	if (e != ENOENT) error = oserr::path_error(op, path, e);
	return std::nullopt;
}

std::string trim(const std::string &s)
{
	auto a = s.find_first_not_of(" \t\r\n");
	if (a == std::string::npos) return {};
	return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::vector<std::string> fields(const std::string &line)
{
	std::istringstream in(line);
	std::vector<std::string> out;
	std::string f;
	while (in >> f) out.push_back(f);
	return out;
}

std::vector<std::string> zones()
{
	std::vector<std::string> names{"UTC"};
	std::istringstream in(read_file("/usr/share/zoneinfo/zone.tab").value_or(""));
	std::string line;
	while (std::getline(in, line)) {
		auto f = fields(line);
		if (f.size() >= 3 && !f[0].starts_with("#")) names.push_back(f[2]);
	}
	// Fixed offsets without daylight saving time, where tzdata has them. Etc/GMT0 is UTC, already listed.
	for (int hours = -14; hours <= 12; ++hours) {
		if (hours == 0) continue;
		auto name = std::format("Etc/GMT{:+d}", hours);
		if (::access(("/usr/share/zoneinfo/" + name).c_str(), R_OK) == 0) names.push_back(name);
	}
	std::sort(names.begin(), names.end());
	names.erase(std::unique(names.begin(), names.end()), names.end());
	return names;
}

// The zone's TZif data; an error message when the name is not a zone or its file cannot be read (*unreadable then
// set, when given).
std::optional<std::string> zone_data(const std::string &name, std::string &error, bool *unreadable = nullptr)
{
	if (name.empty() || name.find('\\') != std::string::npos || name.front() == '/' || name == ".." ||
	    name.starts_with("../") || name.find("/../") != std::string::npos || name.ends_with("/..") ||
	    name.find("//") != std::string::npos || name.find("/./") != std::string::npos || name.starts_with("./") ||
	    name.ends_with("/.") || name == ".") {
		error = "unknown time zone";
		return std::nullopt;
	}
	std::string path = "/usr/share/zoneinfo/" + name, data;
	const char *op = nullptr;
	if (int e = read_file(path, data, &op)) {
		// No such file (or a directory of zones): not a zone. Any other error is the device's.
		if (e == ENOENT || e == ENOTDIR) error = "unknown time zone; install tzdata";
		else if (e == EISDIR) error = "invalid time zone";
		else {
			error = oserr::path_error(op, path, e);
			if (unreadable) *unreadable = true;
		}
		return std::nullopt;
	}
	if (data.size() < 44 || data.compare(0, 4, "TZif") != 0) {
		error = "invalid time zone";
		return std::nullopt;
	}
	return data;
}

bool hostname_label(const std::string &l)
{
	if (l.empty() || l.size() > 63) return false;
	auto alnum = [](char c) { return std::isalnum(static_cast<unsigned char>(c)); };
	if (!alnum(l.front()) || !alnum(l.back())) return false;
	for (char c : l)
		if (!alnum(c) && c != '-') return false;
	return true;
}

std::optional<std::string> validate(const TimeConfig &c)
{
	if (c.format != "24" && c.format != "12") return "time format must be 24 or 12";
	if (c.dateFormat != "auto" && c.dateFormat != "dmy" && c.dateFormat != "mdy" && c.dateFormat != "ymd")
		return "date format must be auto, dmy, mdy or ymd";
	std::string error;
	if (!zone_data(c.timezone, error)) return error;
	if (c.servers.empty() || c.servers.size() > 6) return "choose between 1 and 6 NTP servers";
	std::vector<std::string> seen;
	for (const auto &server : c.servers) {
		if (server.empty() || server.size() > 253 || trim(server) != server) return "invalid NTP server";
		unsigned char buf[16];
		bool ip = ::inet_pton(AF_INET, server.c_str(), buf) == 1 || ::inet_pton(AF_INET6, server.c_str(), buf) == 1;
		if (!ip) {
			std::string host = server.ends_with(".") ? server.substr(0, server.size() - 1) : server;
			std::istringstream in(host);
			std::string label;
			while (std::getline(in, label, '.'))
				if (!hostname_label(label)) return "NTP server must be a hostname or IP address";
			if (host.empty() || host.ends_with(".")) return "NTP server must be a hostname or IP address";
		}
		std::string key = server.ends_with(".") ? server.substr(0, server.size() - 1) : server;
		for (auto &ch : key) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
		if (std::find(seen.begin(), seen.end(), key) != seen.end()) return "duplicate NTP server";
		seen.push_back(key);
	}
	return std::nullopt;
}

std::pair<TimeConfig, std::optional<std::string>> read_config()
{
	TimeConfig c;
	std::string error;
	if (auto data = read_setting(std::string(etc) + "/nkos/date-time.json", error)) {
		if (auto e = glz::read<glz::opts{.error_on_unknown_keys = false}>(c, *data); e) return {c, "invalid date-time.json"};
		if (c.dateFormat.empty()) c.dateFormat = "auto";
		return {c, validate(c)};
	}
	if (!error.empty()) return {c, error};
	if (auto tz = read_setting(std::string(etc) + "/timezone", error)) {
		std::string zone_error;
		bool unreadable = false;
		if (zone_data(trim(*tz), zone_error, &unreadable)) c.timezone = trim(*tz);
		else if (unreadable) return {c, zone_error};
	}
	if (!error.empty()) return {c, error};
	if (auto conf = read_setting(std::string(etc) + "/chrony.conf", error)) {
		std::vector<std::string> servers;
		std::istringstream in(*conf);
		std::string line;
		while (std::getline(in, line)) {
			auto f = fields(line);
			if (f.size() >= 2 && (f[0] == "server" || f[0] == "pool")) servers.push_back(f[1]);
		}
		if (!servers.empty()) c.servers = servers;
	}
	if (!error.empty()) return {c, error};
	return {c, std::nullopt};
}

std::string server_config(const std::string &old_text, const std::vector<std::string> &servers)
{
	std::string old = old_text;
	if (old.empty()) old = "driftfile /var/lib/chrony/drift\nmakestep 1.0 3\nrtcsync\nport 0\ncmdport 0\nbindcmdaddress /run/chrony/chronyd.sock\n";
	std::vector<std::string> lines;
	for (const auto &h : servers) lines.push_back("server " + h + " iburst");
	while (!old.empty() && old.back() == '\n') old.pop_back();
	std::istringstream in(old);
	std::string line;
	while (std::getline(in, line)) {
		auto f = fields(line);
		if (!f.empty() && (f[0] == "server" || f[0] == "pool")) continue;
		lines.push_back(line);
	}
	std::string out;
	for (std::size_t i = 0; i < lines.size(); i++) out += (i ? "\n" : "") + lines[i];
	return out + "\n";
}

// Puts a symbolic link to target at path in place of what is there: made in a directory of its own beside path and
// renamed over it, so nothing else beside path is touched.
bool restore_link(const std::string &path, const std::string &target)
{
	auto slash = path.rfind('/');
	std::string stage = path.substr(0, slash + 1) + "." + path.substr(slash + 1) + ".restore-XXXXXX";
	if (!::mkdtemp(stage.data())) return false;
	std::string link = stage + "/link";
	bool ok = ::symlink(target.c_str(), link.c_str()) == 0 && ::rename(link.c_str(), path.c_str()) == 0;
	if (!ok) ::unlink(link.c_str());
	::rmdir(stage.c_str());
	return ok;
}

// Writes the files (each atomically), restores every one on a failure, restarts chrony when the servers changed.
std::optional<std::string> save_config(TimeConfig c)
{
	if (c.dateFormat.empty()) c.dateFormat = "auto";
	if (auto e = validate(c)) return e;
	std::lock_guard lock(store_mutex);
	auto [old, read_error] = read_config();
	if (read_error) return read_error;
	std::string error;
	auto tz = zone_data(c.timezone, error);
	if (!tz) return error;
	std::string ntp_path = std::string(etc) + "/chrony.conf";
	std::string ntp = read_setting(ntp_path, error).value_or("");
	if (!error.empty()) return error;
	std::string json;
	struct Pretty : glz::opts {
		std::uint8_t indentation_width = 2;
	};
	(void)glz::write<Pretty{{.prettify = true}}>(c, json);
	std::vector<std::pair<std::string, std::string>> files = {
		{std::string(etc) + "/localtime", *tz},
		{std::string(etc) + "/timezone", c.timezone + "\n"},
		{std::string(etc) + "/nkos/date-time.json", json + "\n"},
	};
	bool restart = old.servers != c.servers;
	if (restart) files.push_back({ntp_path, server_config(ntp, c.servers)});
	// Every file's previous state, all taken before the first write: the target of a symbolic link (/etc/localtime
	// usually is one), the bytes of a file, or that there was none.
	struct Backup {
		std::string path, data, link;
		bool missing = false;
	};
	std::vector<Backup> backups;
	for (const auto &file : files) {
		Backup b{file.first};
		char target[4096];
		ssize_t n = ::readlink(b.path.c_str(), target, sizeof target);
		if (n >= 0 && static_cast<std::size_t>(n) < sizeof target) {
			b.link.assign(target, static_cast<std::size_t>(n));
		} else if (n >= 0 || (errno != EINVAL && errno != ENOENT)) {
			return oserr::path_error("readlink", b.path, n >= 0 ? ENAMETOOLONG : errno);
		} else {
			auto before = read_setting(b.path, error);
			if (!error.empty()) return error;
			b.data = before.value_or("");
			b.missing = !before;
		}
		backups.push_back(std::move(b));
	}
	std::size_t written = 0;
	auto rollback = [&] {
		while (written > 0) {
			const Backup &b = backups[--written];
			if (b.missing) {
				::unlink(b.path.c_str());
			} else if (!b.link.empty()) {
				restore_link(b.path, b.link);
			} else {
				config::atomic_write(b.path, b.data, 0644);
			}
		}
	};
	for (const auto &[path, data] : files) {
		bool replaced = false;
		bool ok = config::atomic_write(path, data, 0644, &replaced);
		// A failed fsync of the directory comes after the rename: the file is replaced and is restored too.
		if (replaced) written++;
		if (!ok) {
			std::string e = std::strerror(errno);
			rollback();
			return e;
		}
	}
	if (restart) {
		auto restart_chrony = [] {
			return process::run({"/bin/sh", "-c", "echo 0 >/proc/self/oom_score_adj; renice 0 \"$$\" >/dev/null; exec \"$0\" \"$@\"",
			                     "/sbin/rc-service", "chronyd", "restart"},
			                    {.timeout = std::chrono::seconds(12)});
		};
		if (!restart_chrony().ok()) {
			rollback();
			restart_chrony();
			return std::string("NTP restart failed");
		}
	}
	return std::nullopt;
}

std::optional<bool> chrony_synchronized()
{
	auto r = process::run({"/usr/bin/chronyc", "-n", "-c", "-u", "root", "-h", "/run/chrony/chronyd.sock", "tracking"},
	                      {.timeout = std::chrono::seconds(2), .env = {"LC_ALL=C"}});
	if (!r.ok()) return std::nullopt;
	std::string line = trim(r.output);
	std::vector<std::string> f;
	std::istringstream in(line);
	std::string part;
	while (std::getline(in, part, ',')) f.push_back(part);
	if (line.find('\n') != std::string::npos || f.size() != 14) return std::nullopt;
	int stratum = std::atoi(f[2].c_str());
	if (stratum < 1 || stratum > 15 || f[0] == "00000000" || f[0] == "7F7F0101") return false;
	if (f[13] == "Normal" || f[13] == "Insert second" || f[13] == "Delete second") return true;
	if (f[13] == "Not synchronised") return false;
	return std::nullopt;
}

void date_time(http::Response &res)
{
	auto [cfg, error] = [] {
		std::lock_guard lock(store_mutex);
		return read_config();
	}();
	if (error) {
		log::warn("read date and time settings: {}", *error);
		return api::err(res, -1, "Cannot read date and time settings");
	}
	bool synced = chrony_synchronized().value_or(false);
	std::string config_json;
	(void)glz::write_json(cfg, config_json);
	std::string zones_json;
	(void)glz::write_json(zones(), zones_json);
	auto now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	api::send(res, 0, "success",
	          std::format(R"({{"config":{},"daemon":"chrony","now":{},"synchronized":{},"zones":{}}})", config_json, now,
	                      synced, zones_json));
}

// musl reads /etc/localtime once per process: a running crond keeps the old zone's times until it restarts. The mark
// in /run says what a failed attempt knew, for the next save.
std::optional<std::string> restart_crond_for_zone()
{
	std::string pending = trim(read_file(crond_zone_stale).value_or(""));
	auto mark = [](const char *state) {
		::mkdir("/run/nanokvm", 0755);
		std::ofstream(crond_zone_stale, std::ios::trunc) << state << "\n";
	};
	std::string action = "restart";
	auto status = process::run({"rc-service", "crond", "status"});
	if (status.started && status.exit_code == 3) {
		if (pending != "running") {
			::unlink(crond_zone_stale);
			return std::nullopt;
		}
		action = "start";
	} else if (!status.ok()) {
		if (pending != "running") mark("unknown");
		return "cannot ask whether cron runs";
	}
	auto r = process::run({"rc-service", "crond", action});
	if (!r.ok()) {
		mark("running");
		return "cron " + action + ": " + trim(r.output);
	}
	::unlink(crond_zone_stale);
	return std::nullopt;
}

} // namespace

void add_time_routes(http::Router &router)
{
	router.add("GET", "/api/vm/date-time", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) { date_time(out); });
	}, auth::viewer_guard()));
	router.add("POST", "/api/vm/date-time", auth::guarded([](http::Request &req, http::Response &res) {
		TimeConfig cfg;
		if (auto e = glz::read<glz::opts{.error_on_unknown_keys = false}>(cfg, req.body); e || req.body.empty())
			return api::err(res, -1, "Invalid date and time settings");
		if (auto e = validate(cfg)) return api::err(res, -1, *e);
		http::defer(req, res, [cfg](http::Response &out) {
			std::string previous_zone = [] {
				std::lock_guard lock(store_mutex);
				return read_config().first.timezone;
			}();
			if (auto e = save_config(cfg)) {
				log::warn("save date and time settings: {}", *e);
				return api::err(out, -2, "Cannot apply date and time settings; previous configuration was restored where possible");
			}
			tz::reload();
			struct stat st{};
			if (previous_zone != cfg.timezone || ::stat(crond_zone_stale, &st) == 0) {
				if (auto e = restart_crond_for_zone()) {
					log::warn("restart crond for the new time zone: {}", *e);
					return api::err(out, -3, "The time zone is saved, but cron could not be restarted: scheduled tasks may still run at the previous zone's times. Save again to retry.");
				}
			}
			date_time(out);
		});
	}, {{"admin"}}));
	router.add("POST", "/api/vm/date-time/clock", auth::guarded([](http::Request &req, http::Response &res) {
		ClockReq r;
		if (auto e = glz::read<glz::opts{.error_on_unknown_keys = false}>(r, req.body); e) return api::err(res, -1, "Invalid time");
		// Later than this OS can be built, earlier than any RTC it runs with keeps counting.
		if (r.now < 1735689600000LL || r.now >= 4102444800000LL) return api::err(res, -1, "Invalid time");
		http::defer(req, res, [now = r.now](http::Response &out) {
			if (chrony_synchronized().value_or(false)) return api::err(out, -1, "The clock is synchronised by NTP");
			timeval tv{static_cast<time_t>(now / 1000), static_cast<suseconds_t>(now % 1000 * 1000)};
			if (::settimeofday(&tv, nullptr) != 0) {
				log::error("set the clock: {}", std::strerror(errno));
				return api::err(out, -2, "Cannot set the clock");
			}
			struct stat st{};
			if (::stat("/dev/rtc0", &st) == 0) {
				if (!process::run({"hwclock", "-w", "-u"}, {.timeout = std::chrono::seconds(5)}).ok()) {
					log::warn("save the clock to the RTC failed");
					return api::err(out, -2, "System clock set, but could not save it to the RTC");
				}
			}
			date_time(out);
		});
	}, {{"admin"}}));

	router.add("GET", "/api/vm/web-title", auth::guarded([](http::Request &, http::Response &res) {
		auto data = read_file(web_title_file);
		if (!data) return api::err(res, -1, "read web title failed");
		std::erase(*data, '\n');
		api::send(res, 0, "success", std::format(R"({{"title":{}}})", api::quote(*data)));
	}, auth::viewer_guard()));
	router.add("POST", "/api/vm/web-title", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		std::optional<std::string> title;
		if (params) title = params->string("title", ok);
		if (!params || !ok) return api::err(res, -1, "invalid arguments");
		std::string t = title.value_or("");
		if (t.empty() || t == "NanoKVM OS") {
			if (::unlink(web_title_file) != 0) return api::err(res, -2, "reset failed");
		} else {
			std::ofstream out(web_title_file, std::ios::trunc);
			if (!(out << t)) return api::err(res, -3, "write failed");
		}
		api::ok(res);
	}, {{"admin"}}));
}

} // namespace nkos::system
