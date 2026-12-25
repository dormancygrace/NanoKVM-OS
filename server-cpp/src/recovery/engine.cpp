// Backup, restore and reset of the settings directory (docs/SETTINGS-RECOVERY.md): the server previews and stages,
// nkos-update settings-boot applies at boot.

#include "recovery/internal.hpp"
#include "recovery/yaml_edit.hpp"

#include "common/base64.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/oserr.hpp"
#include "common/path.hpp"
#include "osupdate/files.hpp"
#include "osupdate/godecode.hpp"
#include "osupdate/gostr.hpp"
#include "osupdate/apkrun.hpp"
#include "osupdate/osupdate.hpp"

#include <dirent.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <ctime>
#include <map>
#include <set>

namespace nkos::recovery {

namespace {

constexpr const char *status_path = "var/lib/nanokvm-recovery/status.json";
const std::string archive_root = "etc/nkos/";
// The crontab of Alpine's baselayout, for a device that lost its own.
constexpr const char *alpine_crontab =
	"# do daily/weekly/monthly maintenance\n# min\thour\tday\tmonth\tweekday\tcommand\n"
	"*/15\t*\t*\t*\t*\trun-parts /etc/periodic/15min\n0\t*\t*\t*\t*\trun-parts /etc/periodic/hourly\n"
	"0\t2\t*\t*\t*\trun-parts /etc/periodic/daily\n0\t3\t*\t*\t6\trun-parts /etc/periodic/weekly\n"
	"0\t5\t1\t*\t*\trun-parts /etc/periodic/monthly\n";

const std::vector<std::string> core_packages{
	"nanokvm", "nanokvm-web", "nanokvm-app", "nanokvm-release", "nanokvm-base", "nanokvm-keys", "nanokvm-kernel",
	"nanokvm-kmod", "nanokvm-firmware", "nanokvm-bootloader", "nanokvm-zlib", "nanokvm-musl", "nanokvm-openssl",
	"nanokvm-openssl3", "nanokvm-exfatprogs", "nanokvm-exfatprogs1", "nanokvm-i2c-tools", "nanokvm-tpu", "nanokvm-npu"};

std::string strings_json(const std::optional<std::vector<std::string>> &list)
{
	if (!list) return "null";
	std::string out = "[";
	for (std::size_t i = 0; i < list->size(); i++) out += (i ? "," : "") + gojson::quote((*list)[i]);
	return out + "]";
}

// time.Now().UTC() as encoding/json writes a time.Time (RFC 3339 with nanoseconds, trailing zeros dropped).
std::string now_rfc3339()
{
	timespec ts{};
	clock_gettime(CLOCK_REALTIME, &ts);
	std::tm tm{};
	gmtime_r(&ts.tv_sec, &tm);
	char buf[64];
	std::snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour,
	              tm.tm_min, tm.tm_sec);
	std::string out = buf;
	if (ts.tv_nsec) {
		char frac[16];
		std::snprintf(frac, sizeof frac, "%09ld", static_cast<long>(ts.tv_nsec));
		std::string f = frac;
		while (!f.empty() && f.back() == '0') f.pop_back();
		out += "." + f;
	}
	return out + "Z";
}

long long atoi_clamped(const std::string &digits)
{
	long long v = 0;
	for (char c : digits) {
		if (v > (LLONG_MAX - (c - '0')) / 10) return LLONG_MAX;
		v = v * 10 + (c - '0');
	}
	return v;
}

// The same or a newer version. An archive of an earlier layout is read as such (archive.cpp).
bool compatible(const std::string &from, const std::string &to)
{
	std::string a1, a2, a3, b1, b2, b3;
	if (!version_pattern(from, a1, a2, a3) || !version_pattern(to, b1, b2, b3)) return false;
	for (auto [x, y] : {std::pair{atoi_clamped(a1), atoi_clamped(b1)}, std::pair{atoi_clamped(a2), atoi_clamped(b2)}, std::pair{atoi_clamped(a3), atoi_clamped(b3)}})
		if (x != y) return x < y;
	return true;
}

std::optional<std::vector<std::string>> removable(const std::string &world, Error &error)
{
	// nanokvm-release keeps the complete OS dependency closure installed. Never --recursive: removing optional world
	// roots must not remove dependents.
	std::set<std::string> protected_names{"nanokvm-release", "alpine-base", "alpine-baselayout", "alpine-keys", "apk-tools",
	                                      "busybox", "libc-utils"};
	protected_names.insert(core_packages.begin(), core_packages.end());
	std::vector<std::string> result;
	bool release = false;
	for (const auto &line : gostr::fields(world)) {
		auto parts = gostr::fields_ascii(line, "<>=~@");
		if (parts.empty() || !package_name(parts[0])) return error = "unsupported APK world entry", std::nullopt;
		const std::string &name = parts[0];
		if (name == "nanokvm-release") release = true;
		if (protected_names.count(name)) continue;
		result.push_back(name);
	}
	if (!release) return error = "factory package reset requires the nanokvm-release system package", std::nullopt;
	std::sort(result.begin(), result.end());
	return result;
}

// How the page names a setting: by its place outside the directory when it has one.
std::string shown(const std::string &name) { return name.starts_with("system/") ? name.substr(7) : archive_root + name; }

} // namespace

std::string to_json(const Plan &p)
{
	return "{\"format\":2,\"started\":" + std::string(p.started ? "true" : "false") + ",\"undo\":" + gojson::quote(p.undo) + ",\"options\":{\"action\":" + gojson::quote(p.options.action) +
	       ",\"mode\":" + gojson::quote(p.options.mode) + ",\"keepUsers\":" + (p.options.keep_users ? "true" : "false") + ",\"keepApps\":" +
	       (p.options.keep_apps ? "true" : "false") + "},\"removePackages\":" + strings_json(p.remove_packages) +
	       ",\"world\":" + (p.world ? gojson::quote(base64::encode(*p.world)) : std::string("null")) +
	       ",\"archive\":" + (p.archive ? to_json(*p.archive) : std::string("null")) + "}";
}

std::string to_json(const Preview &v)
{
	return "{\"token\":" + gojson::quote(v.token) + ",\"changed\":" + strings_json(v.changed) + ",\"skipped\":" + strings_json(v.skipped) +
	       ",\"removePackages\":" + strings_json(v.remove_packages) + ",\"packages\":" + strings_json(v.packages) +
	       ",\"version\":" + gojson::quote(v.version) + "}";
}

std::string to_json(const Status &s) { return "{\"state\":" + gojson::quote(s.state) + ",\"message\":" + gojson::quote(s.message) + "}"; }

std::optional<Archive> Engine::snapshot(Error &error) const
{
	if (error = sync(); !error.empty()) return std::nullopt;
	Archive a;
	a.format = 2;
	a.version = version;
	a.board = board;
	a.created = now_rfc3339();
	a.files = std::vector<File>{};
	auto names = settings(error);
	if (!error.empty()) return std::nullopt;
	std::size_t total = 0;
	for (const auto &name : names) {
		auto f = read(root, store + "/" + name, max_file, error);
		if (!error.empty()) return error = name + ": " + error, std::nullopt;
		if (!f) continue;
		if (total += f->data->size(); total > max_data || a.files->size() == max_files) return error = "settings exceed archive limit", std::nullopt;
		f->path = archive_root + name;
		a.files->push_back(std::move(*f));
	}
	// A group the device had no state of is not covered, and its other files stay out: a backup made before ZeroTier
	// started says nothing about an identity made later, which no restore could bring back once deleted.
	a.covers = covered_groups(names);
	std::erase_if(*a.files, [&](const File &f) {
		auto g = group(f.path.substr(archive_root.size()));
		return !g.empty() && std::find(a.covers.begin(), a.covers.end(), g) == a.covers.end();
	});
	auto world = read(root, "etc/apk/world", max_file, error);
	if (!error.empty()) return std::nullopt;
	if (world) {
		for (const auto &line : gostr::fields(world->data.value_or(""))) {
			auto parts = gostr::fields_ascii(line, "<>=~@");
			if (parts.empty()) return error = "invalid APK world", std::nullopt;
			if (!package_name(parts[0])) return error = "unsupported package name in world", std::nullopt;
			if (!a.packages) a.packages = std::vector<std::string>{};
			a.packages->push_back(parts[0]);
		}
	}
	if (auto e = validate(a); !e.empty()) return error = e, std::nullopt;
	return a;
}

// The settings after the plan by their names in the directory: new contents, or nullopt for a file that stays as it
// is. What is not named goes.
bool Engine::build(const Plan &p, std::map<std::string, std::optional<File>> &next, std::vector<std::string> &skipped, Error &error) const
{
	const Options &o = p.options;
	const bool reset = o.action == "reset", migrate = !reset && o.mode == "migrate";
	auto names = settings(error);
	if (!error.empty()) return false;
	const auto covers = [&](const std::string &name) {
		auto g = group(name);
		return g.empty() || std::find(p.archive->covers.begin(), p.archive->covers.end(), g) != p.archive->covers.end();
	};
	for (const auto &name : names) {
		bool keep = board_policy(name);
		if (reset) keep = keep || (o.keep_users && (users(name) || name == "ssh_stop" || name.starts_with("system/etc/ssh/")));
		// Settings the archive cannot say anything about.
		else keep = keep || (migrate && !portable(name)) || !covers(name) || name == root_password_file ||
		            (p.archive->format == 1 && !known_to_format_1(name));
		if (keep) next[name] = std::nullopt;
	}
	if (reset) {
		// Other cron jobs stay; the index refresh and the scheduled tasks, whose scripts go, do not.
		auto cron = read(root, store + "/cron/crontabs/root", max_file, error);
		if (!error.empty()) return false;
		std::string crontab = alpine_crontab;
		if (cron) {
			std::vector<std::string> lines;
			for (const auto &line : gostr::split(*cron->data, "\n"))
				if (!line.starts_with("# nanokvm-") && line.find("/usr/libexec/nanokvm/run-task") == std::string::npos &&
				    line.find("/usr/sbin/nkos-update refresh-indexes") == std::string::npos && line.find("/etc/kvm/scripts/") == std::string::npos &&
				    line.find("/etc/nkos/scripts/") == std::string::npos)
					lines.push_back(line);
			crontab = gostr::join(lines, "\n");
		}
		for (auto &f : fresh(crontab, error))
			if (!o.keep_users || (f.path != "ssh_stop" && f.path != root_password_file)) next[f.path] = f;
		if (!error.empty()) return false;
	} else {
		for (auto &f : store_files(*p.archive)) {
			if (migrate && !portable(f.path)) {
				skipped.push_back(f.path);
				continue;
			}
			f.mode = f.path.starts_with("scripts/") ? 0700 : 0600;
			next[f.path] = std::move(f);
		}
		// Backups of format 1 do not say which services start at boot, so one that is off stays off.
		if (p.archive->format == 1 && !migrate)
			for (const auto &[state, service] : {std::pair{"var/lib/tailscale/tailscaled.state", "tailscale"},
			                                     {"etc/netbird/config.json", "netbird"}, {"var/lib/zerotier-one/identity.secret", "zerotier-one"}}) {
				const std::string link = std::string("system/etc/runlevels/default/") + service;
				if (next.contains(std::string("system/") + state) && !next.contains(link)) skipped.push_back(link);
			}
		if (!migrate) next["usb/.layout-v1"] = File{"usb/.layout-v1", "1\n", 0600};
	}
	if (!root_password) next.erase(root_password_file);
	// The sessions signed before end with the secret, which is no setting; so does a key of the user's own.
	if (auto it = next.find("server.yaml"); it != next.end()) {
		auto f = it->second ? it->second : read(root, store + "/server.yaml", max_file, error);
		if (!error.empty()) return false;
		if (f) {
			auto out = yamledit::reset_web_settings(*f->data, error);
			if (!out) return false;
			it->second = File{"server.yaml", *out, f->mode};
		}
	}
	return true;
}

bool Engine::prepare(const Archive *a, const Options &o, Plan &p, Preview &v, Error &error) const
{
	p = Plan{};
	p.options = o;
	v = Preview{};
	v.packages = std::vector<std::string>{};
	if (o.action != "restore" && o.action != "reset") return error = "invalid action", false;
	if (o.action == "restore") {
		if (!a) return error = "archive required", false;
		if (auto e = validate(*a); !e.empty()) return error = e, false;
		if (!compatible(a->version, version))
			return error = "install the same or a newer application version before restoring", false;
		if (o.mode != "device" && o.mode != "migrate") return error = "invalid restore mode", false;
		if (o.mode == "device" && (a->board.empty() || a->board != board))
			return error = "board profile differs or is unknown; use migration mode", false;
		v.version = a->version;
		v.packages = a->packages;
		p.archive = *a;
	} else if (!o.keep_apps) {
		auto world = read(root, "etc/apk/world", max_file, error);
		if (!error.empty()) return false;
		if (!world) return error = "APK world missing", false;
		p.world = world->data;
		auto names = removable(world->data.value_or(""), error);
		if (!names) return false;
		p.remove_packages = *names;
		v.remove_packages = *names;
	}
	// A copy that cannot be read does not stop a reset.
	if (auto e = sync(); !e.empty() && o.action != "reset") return error = e, false;
	std::map<std::string, std::optional<File>> next;
	std::vector<std::string> skipped;
	if (!build(p, next, skipped, error)) return false;
	auto names = settings(error);
	if (!error.empty()) return false;
	for (const auto &name : names) {
		auto it = next.find(name);
		if (it != next.end()) {
			if (!it->second) continue;
			Error unreadable;
			if (auto f = read(root, store + "/" + name, any_file, unreadable); f && *f->data == *it->second->data) continue;
		}
		v.changed.push_back(shown(name));
	}
	for (const auto &[name, f] : next)
		if (f && !std::binary_search(names.begin(), names.end(), name)) v.changed.push_back(shown(name));
	std::sort(v.changed.begin(), v.changed.end());
	for (const auto &name : skipped) v.skipped.push_back(shown(name));
	// What the administrator confirms: the plan and what it changes.
	v.token = sha256(to_json(p) + strings_json(v.changed) + strings_json(v.skipped));
	return true;
}

bool Engine::pending() const
{
	struct stat st{};
	return ::lstat((root + "/" + pending_path).c_str(), &st) == 0 || errno != ENOENT;
}

Status Engine::status() const
{
	if (pending()) return Status{"pending", "Recovery is queued; reboot to apply it."};
	Error error;
	auto f = read(root, status_path, 4096, error);
	if (!error.empty()) return Status{"error", error};
	Status s{"idle", ""};
	if (f)
		if (auto doc = godecode::parse_document(f->data.value_or("")); doc && doc->kind == godecode::Value::Kind::object)
			for (const auto &[k, val] : doc->members) {
				if (godecode::key_matches(k, "state")) godecode::get(val, s.state);
				else if (godecode::key_matches(k, "message")) godecode::get(val, s.message);
			}
	return s;
}

Error Engine::stage(const Plan &p) const
{
	if (pending()) return "a recovery operation is already pending";
	std::string data = to_json(p);
	if (data.size() > 2 * max_archive) return "recovery journal too large";
	File journal{"", data, 0600};
	return write(root, pending_path, &journal);
}

Engine live()
{
	Engine e;
	e.version = osupdate::installed_version();
	e.board = gostr::trim_space(osupdate::files::read("/var/lib/nanokvm/device/hw").value_or(""));
	// A board without the record: the first name of its device tree.
	if (e.board.empty()) e.board = osupdate::files::read("/sys/firmware/devicetree/base/compatible").value_or("").c_str();
	// Where the system is an image beside another one, the settings are on the partition that outlives the image
	// (nkos-state), and the root password is the other system's unless there is none.
	struct stat st{};
	const std::string outer = "/media/stock/nkos/state/etc/nkos";
	if (::lstat(outer.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) e.store = outer.substr(1);
	e.root_password = ::lstat("/media/stock/nkos", &st) != 0 || ::lstat("/media/stock/nkos/carrier", &st) == 0;
	return e;
}

bool available()
{
	for (const char *script : {"/etc/init.d/nanokvm-board", "/etc/init.d/nkos-state"})
		if (auto data = osupdate::files::read(script); data && data->find("nkos-update settings-boot") != std::string::npos) return true;
	return false;
}

Error reboot()
{
	Error e;
	if (!osupdate::start_detached({osupdate::helper, "recovery-reboot"}, -1, -1, e)) return e;
	return "";
}

namespace {

// A plan staged by this release. An earlier release's names each file it changes, at places that have moved.
bool decode_plan(const std::string &data, Plan &p, Error &error)
{
	auto doc = godecode::unmarshal(data, error);
	if (!doc) return false;
	std::int64_t format = 0;
	bool ok = doc->kind == godecode::Value::Kind::object;
	for (const auto &[k, m] : doc->members) {
		if (k == "format") ok = godecode::get_int(m, format, INT64_MIN, INT64_MAX) && ok;
		else if (k == "started") ok = godecode::get(m, p.started) && ok;
		else if (k == "undo") ok = godecode::get(m, p.undo) && ok;
		else if (k == "options") ok = decode_options_value(m, p.options) && ok;
		else if (k == "removePackages") ok = godecode::get_strings(m, p.remove_packages) && ok;
		else if (k == "world") ok = godecode::get_bytes(m, p.world) && ok;
		else if (k == "archive" && m.kind != godecode::Value::Kind::null) ok = decode_archive(m, p.archive.emplace()) && ok;
	}
	if (!ok || format != 2) return error = "it was queued by another release; start it again", false;
	if (p.options.action == "restore") {
		if (!p.archive) return error = "archive required", false;
		error = validate(*p.archive);
	} else if (p.options.action != "reset") {
		error = "invalid action";
	} else if (!p.options.keep_apps) {
		auto names = removable(p.world.value_or(""), error);
		if (names && strings_json(*names) != strings_json(p.remove_packages)) error = "invalid package reset";
	}
	return error.empty();
}

// remainingRemovals: a retry may find fewer optional roots, never new or changed ones.
std::optional<std::vector<std::string>> remaining_removals(const std::string &original, const std::string &current,
                                                           const std::vector<std::string> &approved, Error &error)
{
	if (!removable(current, error)) return std::nullopt;
	std::set<std::string> old;
	for (const auto &line : gostr::fields(original)) old.insert(line);
	std::set<std::string> present;
	for (const auto &line : gostr::fields(current)) {
		if (!old.count(line)) return error = "APK world changed after recovery was queued", std::nullopt;
		present.insert(gostr::fields_ascii(line, "<>=~@")[0]);
	}
	std::vector<std::string> result;
	for (const auto &name : approved)
		if (present.count(name)) result.push_back(name);
	return result;
}

} // namespace

// The new directory beside the present one, on the disk before it takes its place.
Error Engine::write_next(const Plan &p) const
{
	const std::string next = root + "/" + store + ".next";
	// A directory that was renamed to reset the settings still tells what a reset keeps.
	Engine present = *this;
	if (struct stat st{}; ::lstat((root + "/" + store).c_str(), &st) != 0) present.store += ".old";
	const std::string dir = root + "/" + present.store;
	Error error;
	std::map<std::string, std::optional<File>> files;
	std::vector<std::string> skipped;
	if (!present.build(p, files, skipped, error)) return error;
	if (error = remove_tree(next); !error.empty()) return error;
	if (error = osupdate::files::mkdir_all(next, 0755); !error.empty()) return error;
	for (const auto &[name, f] : files) {
		if (f) {
			error = write(root, store + ".next/" + name, &*f);
		} else {
			if (name.find('/') != std::string::npos) error = osupdate::files::mkdir_all(path::dir(next + "/" + name), 0700);
			if (error.empty() && ::link((dir + "/" + name).c_str(), (next + "/" + name).c_str()) != 0) error = oserr::errno_text(errno);
		}
		if (!error.empty()) return name + ": " + error;
	}
	int fd = ::open(next.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd < 0) return oserr::path_error("open", next, errno);
	if (::syncfs(fd) != 0) error = oserr::path_error("sync", next, errno);
	::close(fd);
	return error;
}

// next becomes the settings directory and the present one becomes old.
Error Engine::swap(const std::string &next, const std::string &old) const
{
	const std::string dir = root + "/" + store;
	struct stat st{};
	if (::lstat((dir + old).c_str(), &st) != 0 && ::lstat(dir.c_str(), &st) == 0 && ::rename(dir.c_str(), (dir + old).c_str()) != 0)
		return oserr::path_error("rename", dir, errno);
	if (::rename((dir + next).c_str(), dir.c_str()) != 0) return oserr::path_error("rename", dir + next, errno);
	return sync_dir(path::dir(dir));
}

Error Engine::resume(const std::function<Error(const std::vector<std::string> &)> &remove) const
{
	Error error;
	auto f = read(root, pending_path, 2 * max_archive, error);
	if (!error.empty()) return error;
	if (!f) return "";
	auto finish = [&](const Status &s) -> Error {
		File status{"", to_json(Status{s.state, s.message.substr(0, 3000)}), 0600};
		if (auto e = write(root, status_path, &status); !e.empty()) return e;
		return write(root, pending_path, nullptr);
	};
	auto there = [&](const char *suffix) {
		struct stat st{};
		return ::lstat((root + "/" + store + suffix).c_str(), &st) == 0;
	};
	auto abandon = [&](const Error &e) {
		(void)remove_tree(root + "/" + store + ".next");
		return finish({"failed", "Recovery cancelled before settings were changed: " + e});
	};
	Plan p;
	if (!decode_plan(*f->data, p, error)) return abandon(error);
	const bool package_reset = p.options.action == "reset" && !p.options.keep_apps;
	if (!p.started) {
		// What the services saved while they stopped.
		if (error = sync(); !error.empty() && p.options.action != "reset") return abandon(error);
		if (package_reset) {
			auto world = read(root, "etc/apk/world", max_file, error);
			if (!world || *world->data != p.world.value_or("")) return abandon("APK world changed after recovery was queued");
		}
		for (const char *suffix : {".next", ".old"})
			if (error = remove_tree(root + "/" + store + suffix); !error.empty()) return abandon(error);
		// From here on .old is this recovery's.
		p.started = true;
		File journal{"", to_json(p), 0600};
		if (error = write(root, pending_path, &journal); !error.empty()) return abandon(error);
	}
	// Brings back the settings of before in every place. The journal goes only when they are confirmed there.
	auto undo = [&](const Error &failed) -> Error {
		const std::string next = root + "/" + store + ".next";
		if (p.undo.empty()) {
			p.undo = failed.substr(0, 2000);
			File journal{"", to_json(p), 0600};
			// Without the note a restart goes forward again, from whichever directory is in place.
			(void)write(root, pending_path, &journal);
		}
		Error e;
		if (there(".old")) {
			// A restore may have changed the other places already: they are no newer settings. A reset gets here only
			// before it touches them.
			if (p.options.action == "restore") e = push_all();
			if (e.empty() && there("")) e = remove_tree(next);
			if (e.empty()) e = swap(".old", ".next");
		} else {
			e = sync_dir(path::dir(root + "/" + store));
		}
		// The second time is for an error that has passed.
		if (e.empty())
			if (e = sync(); !e.empty()) e = sync();
		if (!e.empty()) return "recovery failed: " + p.undo + "\nand so did the way back: " + e;
		(void)remove_tree(next);
		return finish({"failed", "Settings restored after a recovery error: " + p.undo +
		                         (package_reset ? ". Some optional packages may have been removed." : "")});
	};
	if (!p.undo.empty()) return undo(p.undo);
	if (!there(".old")) {
		if (error = write_next(p); !error.empty()) return abandon(error);
		if (package_reset) {
			auto world = read(root, "etc/apk/world", max_file, error);
			if (!world) return abandon("APK world missing during recovery");
			auto names = remaining_removals(p.world.value_or(""), *world->data, p.remove_packages.value_or(std::vector<std::string>{}), error);
			if (names) error = remove(*names);
			if (!error.empty()) return abandon(error + ". Some optional packages may have been removed.");
		}
	}
	// A power loss between the two renames leaves .old and .next, one after them only .old.
	if (there(".next"))
		if (error = swap(".next", ".old"); !error.empty()) return undo(error);
	error = push_all();
	if (auto e = sync(); !e.empty()) error += (error.empty() ? "" : "\n") + e;
	if (!error.empty() && p.options.action != "reset") return undo(error);
	if (p.options.action == "reset")
		for (const auto &name : reset_history())
			if (auto e = remove_tree(root + "/" + name); !e.empty()) error += (error.empty() ? "" : "\n") + e;
	// A reset stands, with whatever it could not clean.
	if (!error.empty()) return finish({"failed", "The settings were reset, except: " + error});
	return finish({"complete", "Recovery completed."});
}

Error Engine::start() const
{
	struct stat st{};
	const std::string dir = root + "/" + store;
	auto there = [&](const std::string &path) { return ::lstat(path.c_str(), &st) == 0; };
	if (auto e = layout(true); !e.empty()) return e;
	if (there(dir) || pending()) return "";
	// Without its directory a device that had one starts as after a reset: every other place follows.
	if (!there(dir + ".old") && !there(root + "/var/lib/nanokvm-recovery/copies")) {
		if (auto e = osupdate::files::mkdir_all(dir, 0755); !e.empty()) return e;
		return layout(true);
	}
	Plan p;
	p.options = {"reset", "", false, true};
	if (auto e = push_all(); !e.empty()) return e;
	if (auto e = write_next(p); !e.empty()) return e;
	if (auto e = swap(".next", ".old"); !e.empty()) return e;
	for (const auto &name : reset_history())
		if (auto e = remove_tree(root + "/" + name); !e.empty()) log::warn("reset: {}", e);
	return layout(true);
}

Error boot()
{
	Engine e = live();
	// Before the first start with the directory, and without it, live() does not see where it belongs.
	if (struct stat st{}; ::lstat("/media/stock/nkos/state", &st) == 0 && S_ISDIR(st.st_mode)) {
		// The mount point: a package update leaves it at the earlier name.
		Engine image = e;
		image.store = "etc/nkos";
		if (auto err = image.layout(true); !err.empty()) return err;
		if (auto err = osupdate::files::mkdir_all("/media/stock/nkos/state/etc", 0755); !err.empty()) return err;
		e.store = "media/stock/nkos/state/etc/nkos";
	}
	if (auto err = e.start(); !err.empty()) return err;
	if (e.pending()) {
		// The pending marker deliberately blocks normal lock() callers.
		if (DIR *d = ::opendir("/proc")) {
			bool server = false;
			while (dirent *ent = ::readdir(d)) {
				std::string pid = ent->d_name;
				if (pid.empty() || pid.find_first_not_of("0123456789") != std::string::npos) continue;
				if (gostr::trim_space(osupdate::files::read("/proc/" + pid + "/comm").value_or("")) == "NanoKVM-Server") server = true;
			}
			::closedir(d);
			if (server) return "a queued recovery is only for early boot; reboot the device";
		}
		Error error;
		auto lock = osupdate::recovery_lock(error);
		if (!lock) return error;
		error = e.resume([](const std::vector<std::string> &names) -> Error {
			if (!names.empty()) {
				apkrun::Cmd cmd;
				cmd.path = "/sbin/apk";
				cmd.args = {"del", "--no-network", "--no-progress"};
				cmd.args.insert(cmd.args.end(), names.begin(), names.end());
				cmd.deadline = apkrun::Clock::now() + std::chrono::minutes(5);
				auto r = apkrun::combined_output(cmd);
				if (!r.ok) return "APK reset failed: " + r.error + " (" + gostr::trim_space(r.output) + ")";
			}
			return remove_tree("/var/lib/nanokvm/acme");
		});
		if (!error.empty()) return error;
	}
	// A copy that cannot be read or written keeps its device; the others are up to date.
	if (auto err = e.sync(); !err.empty()) std::fprintf(stderr, "settings: %s\n", err.c_str());
	return "";
}

Error package_layout() { return live().layout(false); }

} // namespace nkos::recovery
