// The settings directory (docs/SETTINGS-RECOVERY.md): the move from the layout of earlier releases, a clean directory,
// and the copies of the settings that other programs read elsewhere.

#include "recovery/internal.hpp"

#include "common/oserr.hpp"
#include "common/path.hpp"
#include "osupdate/files.hpp"
#include "osupdate/gostr.hpp"

#include <fcntl.h>
#include <grp.h>
#include <openssl/evp.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>

namespace nkos::recovery {

namespace {

namespace stdfs = std::filesystem;

constexpr const char *copies_path = "var/lib/nanokvm-recovery/copies";
// While it exists the settings directory wins over the files outside it that it names, or over all when it is empty.
constexpr const char *push_path = "var/lib/nanokvm-recovery/push";
// Services whose link sync has changed, until the server starts or stops them.
constexpr const char *services_path = "run/nkos-services";
constexpr const char *device_dir = "var/lib/nanokvm/device";

enum class Kind {
	file,
	marked,    // only a file NanoKVM OS wrote: the package's own default is no setting
	nut,       // marked, and readable by the group nut
	tree,      // every file below a directory
	service,   // whether an optional service starts at boot: the link in the default runlevel
	password,  // the hash of root's password: one field of /etc/shadow
};

struct Copy {
	const char *path;
	std::uint32_t mode;
	Kind kind = Kind::file;
};

// The settings that another program reads at its own place, and those kept where releases before the settings
// directory look for them, so that going back to one keeps the network and the picture. Each has a copy in the
// settings directory, under system/ and the path it has outside.
constexpr Copy copies[] = {
	// The network and the names, also set from a computer on the boot partition of the card.
	{"boot/hostname", 0600}, {"boot/hostname.prefix", 0600}, {"boot/eth.mac", 0600}, {"boot/eth.disabled", 0600},
	{"boot/eth.nodhcp", 0600}, {"boot/eth.vlan", 0600}, {"boot/eth.link", 0600}, {"boot/wifi.nodhcp", 0600},
	{"boot/resolv.conf", 0600}, {"boot/resolv.conf.manual.bak", 0600}, {"boot/sshd_config", 0600},
	// The video settings.
	{"kvmapp/kvm/fps", 0644}, {"kvmapp/kvm/qlty", 0644}, {"kvmapp/kvm/bitrate", 0644}, {"kvmapp/kvm/res", 0644},
	{"kvmapp/kvm/type", 0644}, {"kvmapp/kvm/transport", 0644}, {"kvmapp/kvm/mjpeg_chroma", 0644},
	{"etc/hostname", 0644}, {"etc/hosts", 0644}, {"etc/timezone", 0644}, {"etc/localtime", 0644}, {"etc/chrony.conf", 0644},
	{"etc/shadow", 0600, Kind::password}, {"root/.ssh/authorized_keys", 0600},
	{"etc/ssh/ssh_host_ed25519_key", 0600}, {"etc/ssh/ssh_host_ed25519_key.pub", 0644},
	{"etc/ssh/ssh_host_rsa_key", 0600}, {"etc/ssh/ssh_host_rsa_key.pub", 0644},
	{"etc/ssh/ssh_host_ecdsa_key", 0600}, {"etc/ssh/ssh_host_ecdsa_key.pub", 0644},
	{"etc/ssh/ssh_host_mldsa44_ed25519_key", 0600}, {"etc/ssh/ssh_host_mldsa44_ed25519_key.pub", 0644},
	{"etc/modprobe.d/nanokvm-bluetooth.conf", 0644},
	{"etc/conf.d/lldpd", 0644, Kind::marked}, {"etc/snmp/snmpd.conf", 0600, Kind::marked},
	{"etc/nut/nut.conf", 0640, Kind::nut}, {"etc/nut/ups.conf", 0640, Kind::nut},
	{"etc/nut/upsd.conf", 0640, Kind::nut}, {"etc/nut/upsd.users", 0640, Kind::nut},
	{"var/lib/tailscale/tailscaled.state", 0600}, {"etc/netbird/config.json", 0600},
	{"var/lib/netbird", 0600, Kind::tree}, {"etc/nanokvm-rustdesk", 0600, Kind::tree},
	{"var/lib/zerotier-one/identity.secret", 0600}, {"var/lib/zerotier-one/identity.public", 0644},
	{"var/lib/zerotier-one/local.conf", 0600}, {"var/lib/zerotier-one/networks.d", 0600, Kind::tree},
	{"etc/runlevels/default/lldpd", 0600, Kind::service}, {"etc/runlevels/default/snmpd", 0600, Kind::service},
	{"etc/runlevels/default/nut-upsd", 0600, Kind::service}, {"etc/runlevels/default/tailscale", 0600, Kind::service},
	{"etc/runlevels/default/netbird", 0600, Kind::service}, {"etc/runlevels/default/zerotier-one", 0600, Kind::service},
	{"etc/runlevels/default/nanokvm-rustdesk", 0600, Kind::service},
};

// What detection and the updates noted about this device in /etc/kvm: no settings, a reset keeps them.
constexpr const char *records[] = {
	"hw", "board-profile", "hdmi_version", "hdmi_uid", "oled_exist", "wifi_exist", "base-packages", "monitor_edid_checked",
	"monitor_edid_deferred", "monitor_edid_initial", "monitor_edid_memory_pending", "monitor_edid_replug_pending",
	"monitor_edid_verified", "monitor_rgb_range_checked", "monitor_power_cycle_pending", "factory-macs", "eth.mac.legacy",
	"addon-settings-checked", "cpufreq.boot-pending", "cpufreq.boot-failed", "tailscale.restore"};

// The first line of what NanoKVM OS writes for another program (extensions/netsvc.cpp).
constexpr std::string_view marker = "# Written by NanoKVM OS ";

// Defaults that a program or the first boot needs as files.
constexpr const char *hosts = "127.0.0.1 localhost nanokvm\n::1 localhost\n";
// As firmware/alpine/etc/chrony.conf.
constexpr const char *chrony =
	"server 0.pool.ntp.org iburst\nserver 1.pool.ntp.org iburst\nserver 2.pool.ntp.org iburst\nserver 3.pool.ntp.org iburst\n\n"
	"driftfile /var/lib/chrony/drift\nmakestep 1.0 3\nrtcsync\nport 0\ncmdport 0\nbindcmdaddress /run/chrony/chronyd.sock\n";

bool exists(const std::string &path)
{
	struct stat st{};
	return ::lstat(path.c_str(), &st) == 0;
}

bool is_dir(const std::string &path)
{
	struct stat st{};
	return ::lstat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

// On another file system than the directory above it.
bool mounted(const std::string &path)
{
	struct stat st{}, up{};
	return ::lstat(path.c_str(), &st) == 0 && ::lstat(path::dir(path).c_str(), &up) == 0 && st.st_dev != up.st_dev;
}

// Moves what from holds over what to holds; to's other entries stay.
Error merge(const std::string &from, const std::string &to)
{
	std::error_code ec;
	for (const auto &entry : stdfs::directory_iterator(from, ec)) {
		const std::string source = entry.path().string(), target = to + "/" + entry.path().filename().string();
		if (is_dir(source) && is_dir(target)) {
			if (auto e = merge(source, target); !e.empty()) return e;
			continue;
		}
		if (is_dir(target)) stdfs::remove_all(target, ec);
		if (::rename(source.c_str(), target.c_str()) != 0) return oserr::path_error("rename", source, errno);
	}
	if (ec) return from + ": " + ec.message();
	if (auto e = sync_dir(to); !e.empty()) return e;
	return ::rmdir(from.c_str()) == 0 ? "" : oserr::path_error("remove", from, errno);
}

const Copy *find_copy(const std::string &path)
{
	for (const auto &c : copies)
		if (c.kind == Kind::tree ? path.starts_with(std::string(c.path) + "/") : path == c.path) return &c;
	return nullptr;
}

// The second field of root's line, or nullopt; replaced when hash is given.
std::optional<std::string> root_field(std::string &shadow, const std::string *hash)
{
	auto lines = gostr::split(shadow, "\n");
	for (auto &line : lines) {
		auto fields = gostr::split(line, ":");
		if (fields.size() < 2 || fields[0] != "root") continue;
		std::string old = fields[1];
		if (hash) {
			fields[1] = *hash;
			line = gostr::join(fields, ":");
			shadow = gostr::join(lines, "\n");
		}
		return old;
	}
	return std::nullopt;
}

std::optional<File> read_outside(const Engine &e, const Copy &c, const std::string &path, Error &error)
{
	if (c.kind == Kind::service) {
		error.clear();
		if (!exists(e.root + "/" + path)) return std::nullopt;
		return File{path, "on\n", c.mode};
	}
	auto f = read(e.root, path, any_file, error);
	if (!f) return std::nullopt;
	if (c.kind == Kind::password) {
		auto hash = root_field(*f->data, nullptr);
		if (!hash) return std::nullopt;
		return File{path, *hash + "\n", c.mode};
	}
	if ((c.kind == Kind::marked || c.kind == Kind::nut) && !f->data->starts_with(marker)) return std::nullopt;
	return f;
}

Error write_outside(const Engine &e, const Copy &c, const std::string &path, const std::optional<File> &value)
{
	const std::string full = e.root + "/" + path;
	if (c.kind == Kind::service) {
		if (!value) return ::unlink(full.c_str()) == 0 || errno == ENOENT ? "" : oserr::path_error("remove", full, errno);
		const std::string script = "/etc/init.d/" + path::base(path);
		// The program is not installed: the service starts at boot once it is.
		if (!exists(e.root + script)) return "";
		return ::symlink(script.c_str(), full.c_str()) == 0 || errno == EEXIST ? "" : oserr::path_error("symlink", full, errno);
	}
	if (c.kind == Kind::password) {
		Error error;
		auto shadow = read(e.root, path, any_file, error);
		if (!shadow) return error.empty() ? "root password database missing" : error;
		// Without a password in the settings nobody signs in as root with one.
		std::string hash = value ? gostr::trim_space(*value->data) : "!";
		if (hash.find_first_of(std::string(":\r\n\0", 4)) != std::string::npos) return "invalid root password record";
		if (!root_field(*shadow->data, &hash)) return "root account missing";
		return write(e.root, path, &*shadow);
	}
	if (!value) return write(e.root, path, nullptr);
	File f{path, value->data, c.mode};
	if (auto err = write(e.root, path, &f); !err.empty()) return err;
	if (c.kind == Kind::nut)
		if (const struct group *g = ::getgrnam("nut"); g && ::lchown(full.c_str(), 0, g->gr_gid) != 0) return oserr::path_error("chown", full, errno);
	return "";
}

using Records = std::map<std::string, std::string>;

std::optional<Records> read_records(const Engine &e, Error &error)
{
	auto f = read(e.root, copies_path, max_data, error);
	if (!f) return std::nullopt;
	Records out;
	for (const auto &line : gostr::split(*f->data, "\n"))
		if (line.size() > 65 && line[64] == ' ') out[line.substr(65)] = line.substr(0, 64);
	return out;
}

void add_below(const std::string &root, const std::string &dir, std::set<std::string> &names)
{
	std::error_code ec;
	stdfs::recursive_directory_iterator it(root + "/" + dir, ec), end;
	for (; !ec && it != end; it.increment(ec))
		if (it->is_regular_file(ec) && !it->is_symlink(ec) && !it->path().filename().string().starts_with(".nkos-recovery-"))
			names.insert(it->path().string().substr(root.size() + 1));
}

} // namespace

const std::vector<std::string> &reset_history()
{
	static const std::vector<std::string> list{"var/lib/nanokvm/events.jsonl", "var/lib/zeroclaw/chats", "var/lib/nanokvm/print-jobs"};
	return list;
}

std::string sha256(const std::string &data)
{
	unsigned char sum[32];
	unsigned int n = 0;
	if (!EVP_Digest(data.data(), data.size(), sum, &n, EVP_sha256(), nullptr)) return "";
	std::string out;
	static const char hex[] = "0123456789abcdef";
	for (unsigned i = 0; i < n; i++) out += hex[sum[i] >> 4], out += hex[sum[i] & 15];
	return out;
}

bool copied(const std::string &path) { return find_copy(path) != nullptr; }

Error sync_dir(const std::string &path)
{
	int fd = ::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd < 0) return oserr::path_error("open", path, errno);
	Error e;
	if (::fsync(fd) != 0) e = oserr::path_error("sync", path, errno);
	::close(fd);
	return e;
}

Error remove_tree(const std::string &path)
{
	std::error_code ec;
	stdfs::remove_all(path, ec);
	return ec ? path + ": " + ec.message() : "";
}

std::vector<std::string> Engine::settings(Error &error) const
{
	error.clear();
	std::vector<std::string> names;
	const std::string dir = root + "/" + store;
	std::error_code ec;
	stdfs::recursive_directory_iterator it(dir, ec), end;
	for (; !ec && it != end; it.increment(ec)) {
		std::string name = it->path().string().substr(dir.size() + 1);
		// Files being written are none either.
		if (no_setting(name) || it->path().filename().string().starts_with(".nkos-recovery-")) continue;
		if (!it->is_symlink(ec) && it->is_directory(ec)) continue;
		names.push_back(name);
	}
	if (ec && ec != std::errc::no_such_file_or_directory) error = dir + ": " + ec.message();
	std::sort(names.begin(), names.end());
	return names;
}

std::vector<File> Engine::fresh(const std::string &crontab, Error &error) const
{
	int err = 0;
	const std::string zone = root + "/usr/share/zoneinfo/UTC";
	auto utc = osupdate::files::read(zone, err);
	if (!utc) return error = osupdate::files::read_error(zone, err), std::vector<File>{};
	// As a new installation starts: SSH and mDNS off, the first USB composition.
	const std::string list = root + "/usr/share/nanokvm/first-settings";
	auto first = osupdate::files::read(list, err);
	if (!first) return error = osupdate::files::read_error(list, err), std::vector<File>{};
	error.clear();
	std::vector<File> files;
	for (const auto &name : gostr::fields(*first)) files.push_back({name, "", 0600});
	files.insert(files.end(), {
	        // The marker of where the USB flags are (nanokvm-usb-flags-migrate), not a setting.
	        {"usb/.layout-v1", "1\n", 0600},
	        {"cron/crontabs/root", crontab, 0600},
	        // identity needs these to exist before it applies the chip's host name.
	        {"system/etc/hostname", "nanokvm\n", 0644},
	        {"system/etc/hosts", hosts, 0644},
	        {"system/etc/timezone", "UTC\n", 0644},
	        {"system/etc/localtime", *utc, 0644},
	        {"system/etc/chrony.conf", chrony, 0644},
	        {"system/etc/shadow", "!\n", 0600}});
	return files;
}

Error Engine::layout(bool server_stopped) const
{
	const std::string dir = root + "/" + store, legacy = path::dir(dir) + "/kvm";
	const std::string next = dir + ".next";
	struct stat st{};
	const bool legacy_dir = is_dir(legacy);
	bool moved = legacy_dir;
	if (legacy_dir && mounted(legacy)) {
		// An update of a running device that mounts the directory: it moves at the next boot, before the mount.
		if (!exists(dir) && ::symlink("kvm", dir.c_str()) != 0) return oserr::path_error("symlink", dir, errno);
		return "";
	}
	if (::lstat(dir.c_str(), &st) == 0 && S_ISLNK(st.st_mode) && ::unlink(dir.c_str()) != 0) return oserr::path_error("remove", dir, errno);
	if (legacy_dir) {
		if (is_dir(dir)) {
			if (auto e = merge(legacy, dir); !e.empty()) return e;
		} else if (::rename(legacy.c_str(), dir.c_str()) != 0) {
			return oserr::path_error("rename", legacy, errno);
		}
	}
	// Releases before the move, scripts and a card opened on a computer still find it at the earlier name.
	if (!exists(legacy) && (exists(dir) || exists(next))) {
		if (::symlink(path::base(dir).c_str(), legacy.c_str()) != 0) return oserr::path_error("symlink", legacy, errno);
		moved = true;
	}
	if (moved)
		if (auto e = sync_dir(path::dir(dir)); !e.empty()) return e;
	// The earlier server reads the records at their former place until it stops.
	if (!server_stopped || !is_dir(dir)) return "";
	if (auto e = osupdate::files::mkdir_all(root + "/" + device_dir, 0755); !e.empty()) return e;
	for (const char *name : records) {
		const std::string from = dir + "/" + name;
		if (!exists(from)) continue;
		Error e;
		auto f = read(root, store + "/" + name, max_file, e);
		if (!f) return from + ": " + e;
		f->mode = 0644;
		if (e = write(root, std::string(device_dir) + "/" + name, &*f); e.empty()) e = write(root, store + "/" + name, nullptr);
		if (!e.empty()) return from + ": " + e;
	}
	const std::string program = dir + "/acme/bin", programs = root + "/var/lib/nanokvm/acme";
	if (is_dir(program)) {
		if (auto e = osupdate::files::mkdir_all(programs, 0700); !e.empty()) return e;
		if (!exists(programs + "/bin") && ::rename(program.c_str(), (programs + "/bin").c_str()) != 0) {
			// Another mount, as on the Pro: a copy, on the disk before it gets the name.
			const std::string next = programs + "/bin.staging";
			std::error_code ec;
			stdfs::remove_all(next, ec);
			stdfs::copy(program, next, stdfs::copy_options::recursive | stdfs::copy_options::copy_symlinks, ec);
			if (!ec) {
				::sync();
				stdfs::rename(next, programs + "/bin", ec);
			}
			if (ec) {
				std::fprintf(stderr, "acme.sh could not be moved (%s); install it again\n", ec.message().c_str());
				stdfs::remove_all(next, ec);
			}
		}
		if (auto e = remove_tree(program); !e.empty()) return e;
	}
	for (const char *name : {"acme/bin.staging", "acme/bin.old", "video-memory-mode"})
		if (auto e = remove_tree(dir + "/" + name); !e.empty()) return e;
	return "";
}

Error Engine::sync() const
{
	Error error, errors;
	auto fail = [&](const std::string &path, const Error &e) { errors += (errors.empty() ? "" : "\n") + path + ": " + e; };
	auto known = read_records(*this, error);
	if (!error.empty()) return copies_path + (": " + error);
	const auto marker_file = read(root, push_path, max_data, error);
	if (!error.empty()) return push_path + (": " + error);
	const bool push_every = marker_file && marker_file->data->empty();
	std::set<std::string> pushed, unfinished;
	if (marker_file)
		for (const auto &name : gostr::split(*marker_file->data, "\n"))
			if (!name.empty()) pushed.insert(name);
	Records before = known.value_or(Records{}), after = before;
	std::string services;
	// Settings on a volume that is not mounted are not gone.
	bool boot = true;
	for (const auto &line : gostr::split(osupdate::files::read(root + "/etc/fstab").value_or(""), "\n")) {
		auto fields = gostr::fields(line);
		if (fields.size() > 1 && fields[0][0] != '#' && fields[1] == "/boot") boot = mounted(root + "/boot");
	}
	for (const auto &c : copies) {
		const std::string base = c.path;
		if (c.kind == Kind::password && !root_password) continue;
		if (base.starts_with("boot/") && !boot) {
			if (push_every || pushed.contains(base)) unfinished.insert(base);
			continue;
		}
		std::set<std::string> names;
		if (c.kind == Kind::tree) {
			add_below(root, base, names);
			std::set<std::string> kept;
			add_below(root + "/" + store + "/system", base, kept);
			names.insert(kept.begin(), kept.end());
			for (const auto &[name, sum] : before)
				if (find_copy(name) == &c) names.insert(name);
		} else {
			names.insert(base);
		}
		for (const auto &name : names) {
			const std::string inside = store + "/system/" + name;
			// One named in the marker is written again even when it looks right: its last write may not be on the disk.
			const bool again = pushed.contains(name), push = push_every || again;
			if (push) unfinished.insert(name);
			auto outer = read_outside(*this, c, name, error);
			if (!error.empty()) {
				fail(name, error);
				continue;
			}
			auto inner = read(root, inside, any_file, error);
			if (!error.empty()) {
				fail(inside, error);
				continue;
			}
			auto sum = [](const std::optional<File> &f) { return f ? sha256(*f->data) : std::string(); };
			std::string in = sum(inner), out = sum(outer);
			const std::string was = before.contains(name) ? before.at(name) : "";
			if (in != out || again) {
				// The file changed where its program or the user keeps it: that is the setting. Otherwise the copy
				// changed, by a restore, a reset or by hand; and so it did when this system has never been compared
				// with the directory, as after a new image that kept it.
				if (!push && (known ? out != was : in.empty())) {
					if (outer) outer->mode = 0600;
					error = write(root, inside, outer ? &*outer : nullptr);
					in = out;
				} else {
					error = write_outside(*this, c, name, inner);
					if (error.empty() && c.kind == Kind::service && in != out) services += path::base(name) + "\n";
				}
				if (!error.empty()) {
					fail(name, error);
					continue;
				}
				// Not installed yet: compared again at the next start.
				if (c.kind == Kind::service && !in.empty() && !exists(root + "/" + name)) {
					unfinished.erase(name);
					continue;
				}
			}
			unfinished.erase(name);
			if (in.empty()) after.erase(name);
			else after[name] = in;
		}
	}
	bool recorded = true;
	if (!known || after != before) {
		std::string text;
		for (const auto &[name, sum] : after) text += sum + " " + name + "\n";
		File f{"", text, 0600};
		if (auto e = write(root, copies_path, &f); !e.empty()) fail(copies_path, e), recorded = false;
	}
	if (!services.empty()) {
		File f{"", osupdate::files::read(root + "/" + services_path).value_or("") + services, 0600};
		if (auto e = write(root, services_path, &f); !e.empty()) fail(services_path, e);
	}
	if (marker_file && recorded && (push_every || unfinished != pushed)) {
		std::string text;
		for (const auto &name : unfinished) text += name + "\n";
		File f{"", text, 0600};
		if (auto e = write(root, push_path, unfinished.empty() ? nullptr : &f); !e.empty()) fail(push_path, e);
	}
	return errors;
}

std::map<std::string, bool> Engine::changed_services() const
{
	std::map<std::string, bool> out;
	for (const auto &name : gostr::fields(osupdate::files::read(root + "/" + services_path).value_or("")))
		if (exists(root + "/etc/init.d/" + name)) out[name] = exists(root + "/etc/runlevels/default/" + name);
	(void)write(root, services_path, nullptr);
	return out;
}

Error Engine::push_all() const
{
	File f{"", "", 0600};
	return write(root, push_path, &f);
}

} // namespace nkos::recovery
