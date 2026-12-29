// Hostname, mDNS, SSH and reboot, as the Go server's service/vm hostname.go, mdns.go, ssh.go and system.go.

#include "system/device_settings.hpp"
#include "system/ssh_service.hpp"

#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/password.hpp"
#include "auth/routes.hpp"
#include "auth/session.hpp"
#include "auth/store.hpp"
#include "common/fs.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "config/config.hpp"

#include <algorithm>
#include <charconv>
#include <crypt.h>
#include <cerrno>
#include <fcntl.h>
#include <format>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <strings.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace nkos::system {

namespace {

constexpr const char *boot_hostname = "/boot/hostname";
constexpr const char *etc_hostname = "/etc/hostname";
constexpr const char *etc_hosts = "/etc/hosts";
constexpr const char *avahi_pid = "/run/avahi-daemon/pid";
constexpr const char *mdns_marker = "/etc/nkos/mdns_disabled";
constexpr const char *mdns_runlevel = "/etc/runlevels/default/nanokvm-mdns";
constexpr const char *ssh_script = "/usr/libexec/nanokvm/ssh-policy";
constexpr const char *ssh_stop_flag = "/etc/nkos/ssh_stop";
constexpr const char *ssh_rescue_marker = "/run/nanokvm/ssh-rescue";
constexpr const char *etc_shadow = "/etc/shadow";
// Daemons the server starts run at the normal OOM adjustment and nice value (oomscore.ResetPrefix).
constexpr const char *reset_prefix = "echo 0 >/proc/self/oom_score_adj; renice 0 \"$$\" >/dev/null; ";

std::optional<std::string> read(const char *path)
{
	std::ifstream in(path, std::ios::binary);
	if (!in) return std::nullopt;
	std::ostringstream s;
	s << in.rdbuf();
	return s.str();
}

bool exists(const char *path)
{
	struct stat st{};
	return ::stat(path, &st) == 0;
}

std::string trim(const std::string &s)
{
	auto a = s.find_first_not_of(" \t\r\n");
	if (a == std::string::npos) return "";
	return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::vector<std::string> unprotected(std::vector<std::string> argv)
{
	std::vector<std::string> out = {"/bin/sh", "-c", std::string(reset_prefix) + "exec \"$0\" \"$@\""};
	out.insert(out.end(), argv.begin(), argv.end());
	return out;
}

// --- hostname ---------------------------------------------------------------------------------------------------

std::optional<std::string> invalid_hostname(const std::string &name)
{
	// The kernel takes no longer name, and libexec/nanokvm/identity does not use one at the next boot.
	if (name.empty() || name.size() > 64) return "hostname must be 1-64 characters";
	std::size_t start = 0;
	for (;;) {
		auto dot = name.find('.', start);
		std::string label = name.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
		auto alnum = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; };
		bool ok = !label.empty() && label.size() <= 63 && alnum(label.front()) && alnum(label.back()) &&
		          std::all_of(label.begin(), label.end(), [&](char c) { return alnum(c) || c == '-'; });
		if (!ok) return "hostname labels may contain only letters, digits and inner hyphens (1-63 characters)";
		if (dot == std::string::npos) break;
		start = dot + 1;
	}
	return std::nullopt;
}

std::vector<std::string> fields(const std::string &s)
{
	std::vector<std::string> out;
	std::istringstream in(s);
	for (std::string f; in >> f;) out.push_back(f);
	return out;
}

// Renames oldName to newName in the host name columns of /etc/hosts, keeping comments.
std::string replace_host_entry(const std::string &hosts, const std::string &old_name, const std::string &new_name)
{
	if (old_name.empty()) return hosts;
	std::vector<std::string> lines;
	for (std::size_t start = 0;;) {
		auto nl = hosts.find('\n', start);
		lines.push_back(hosts.substr(start, nl == std::string::npos ? std::string::npos : nl - start));
		if (nl == std::string::npos) break;
		start = nl + 1;
	}
	for (auto &line : lines) {
		auto hash = line.find('#');
		std::string body = line.substr(0, hash), comment = hash == std::string::npos ? "" : line.substr(hash + 1);
		auto f = fields(body);
		if (f.size() < 2) continue;
		bool changed = false;
		for (std::size_t j = 1; j < f.size(); j++)
			if (f[j] == old_name) f[j] = new_name, changed = true;
		if (!changed) continue;
		std::string joined;
		for (std::size_t j = 0; j < f.size(); j++) joined += (j ? "\t" : "") + f[j];
		if (hash != std::string::npos) joined += "\t#" + comment;
		line = joined;
	}
	std::string out;
	for (std::size_t i = 0; i < lines.size(); i++) out += (i ? "\n" : "") + lines[i];
	return out;
}

// --- mDNS ---------------------------------------------------------------------------------------------------

std::mutex mdns_mutex;

std::string avahi_daemon_pid()
{
	auto content = read(avahi_pid);
	if (!content) return "";
	std::string v = *content;
	std::erase(v, '\n');
	return v;
}

bool sync_mdns_runlevel(bool enabled)
{
	struct stat st{};
	bool present = ::lstat(mdns_runlevel, &st) == 0;
	if (!present && errno != ENOENT) return false;
	if (enabled && !present) return process::run({"rc-update", "add", "nanokvm-mdns", "default"}).ok();
	if (!enabled && present) return process::run({"rc-update", "del", "nanokvm-mdns", "default"}).ok();
	return true;
}

void set_mdns(http::Request &req, http::Response &res, bool enabled)
{
	http::defer(req, res, [enabled](http::Response &out) {
		std::lock_guard lock(mdns_mutex);
		bool ok;
		if (enabled) {
			ok = ::unlink(mdns_marker) == 0 || errno == ENOENT;
		} else {
			std::ofstream f(mdns_marker, std::ios::trunc);
			ok = static_cast<bool>(f << "1\n");
			f.close();
			::chmod(mdns_marker, 0600);
		}
		ok = ok && sync_mdns_runlevel(enabled);
		ok = ok && process::run(unprotected({"rc-service", "avahi-daemon", enabled ? "start" : "stop"})).ok();
		if (!ok) return api::err(out, -1, "failed to change mDNS state");
		api::ok(out);
	});
}

// After a boot the saved choice and the service's runlevel agree again (an update may have added the service).
void reconcile_mdns()
{
	std::lock_guard lock(mdns_mutex);
	struct stat st{};
	bool enabled = ::stat(mdns_marker, &st) != 0;
	if (enabled && errno != ENOENT) {
		log::warn("mDNS setting unreadable");
		return;
	}
	bool missing = ::lstat(mdns_runlevel, &st) != 0;
	if (missing && errno != ENOENT) {
		log::warn("mDNS runlevel unreadable");
		return;
	}
	if (!sync_mdns_runlevel(enabled)) {
		log::warn("failed to update the mDNS service runlevel");
		return;
	}
	if (enabled && missing && avahi_daemon_pid().empty())
		if (!process::run(unprotected({"rc-service", "avahi-daemon", "start"})).ok()) log::warn("failed to start mDNS");
}

// --- SSH ----------------------------------------------------------------------------------------------------

constexpr const char *sshd_config = "/etc/ssh/sshd_config";
constexpr const char *boot_sshd_config = "/boot/sshd_config";
constexpr const char *sshd = "/usr/sbin/sshd";

std::optional<int> effective_ssh_port(const std::string &path)
{
	auto r = process::run({sshd, "-G", "-f", path});
	if (!r.ok()) return std::nullopt;
	std::istringstream lines(r.output);
	std::optional<int> port;
	std::vector<int> listen_ports;
	for (std::string line; std::getline(lines, line);) {
		std::string_view value;
		if (line.starts_with("port ")) value = std::string_view(line).substr(5);
		else if (line.starts_with("listenaddress ") && line.find_last_of(':') != std::string::npos)
			value = std::string_view(line).substr(line.find_last_of(':') + 1);
		else continue;
		int number = 0;
		auto [end, ec] = std::from_chars(value.data(), value.data() + value.size(), number);
		if (ec != std::errc{} || end != value.data() + value.size() || number < 1 || number > 65535)
			return std::nullopt;
		if (line.starts_with("listenaddress ")) listen_ports.push_back(number);
		else if (port && *port != number) return std::nullopt;
		else port = number;
	}
	if (!port || std::any_of(listen_ports.begin(), listen_ports.end(), [&](int bound) { return bound != *port; }))
		return std::nullopt;
	return port;
}

std::string change_ssh_port(std::string_view input, int port)
{
	// Keep the global Port ahead of any Match, without moving the policy Includes.
	const std::string setting = "Port " + std::to_string(port) + "\n";
	std::string out;
	bool inserted = false;
	while (!input.empty()) {
		const auto length = input.find('\n');
		auto line = input.substr(0, length);
		auto first = line.find_first_not_of(" \t");
		auto directive = first == std::string_view::npos ? std::string_view{} : line.substr(first);
		auto name = directive.substr(0, directive.find_first_of(" \t=\r"));
		const bool is_port = name.size() == 4 && ::strncasecmp(name.data(), "port", 4) == 0;
		const bool is_match = name.size() == 5 && ::strncasecmp(name.data(), "match", 5) == 0;
		if ((is_port || is_match) && !inserted) {
			out += setting;
			inserted = true;
		}
		if (is_port) {
			if (auto comment = line.find('#'); comment != std::string_view::npos) {
				out += line.substr(comment);
				out += '\n';
			}
		} else {
			out += line;
			out += '\n';
		}
		if (length == std::string_view::npos) break;
		input.remove_prefix(length + 1);
	}
	if (!inserted) out += setting;
	return out;
}

bool validate_sshd_config(const std::string &contents, int port)
{
	std::string trial = "/run/nanokvm/sshd-port-XXXXXX";
	const int fd = ::mkostemp(trial.data(), O_CLOEXEC);
	if (fd < 0) return false;
	::close(fd);
	const bool ok = config::atomic_write(trial, contents, 0600) &&
	                effective_ssh_port(trial) == port;
	::unlink(trial.c_str());
	return ok;
}

void set_ssh_port(int port, http::Response &out)
{
	std::lock_guard lock(ssh_service_mutex);
	std::string old, boot;
	if (fs::read_file(sshd_config, old))
		return api::err(out, -3, "Could not read the SSH configuration.");
	const int boot_error = fs::read_file(boot_sshd_config, boot);
	if (boot_error && boot_error != ENOENT)
		return api::err(out, -3, "Could not read the boot SSH configuration.");

	auto target = change_ssh_port(old, port);
	auto boot_target = boot_error == ENOENT ? target : change_ssh_port(boot, port);
	if (!validate_sshd_config(target, port) ||
	    (boot_target != target && !validate_sshd_config(boot_target, port)))
		return api::err(out, -4, "OpenSSH rejected this port. Check included Port or ListenAddress settings.");
	if (effective_ssh_port(sshd_config) == port) return api::ok(out);

	const std::string filter = "sport = :" + std::to_string(port);
	const auto listeners = process::run({"ss", "-H", "-lnt", filter});
	if (!listeners.ok() || !listeners.output.empty())
		return api::err(out, -5, "The SSH port is already in use or could not be checked.");
	const auto status = process::run({"rc-service", "sshd", "status"});
	const bool running = status.ok();
	if (!running && status.exit_code != 3)
		return api::err(out, -3, "Could not check the SSH service.");

	bool etc_changed = false, boot_changed = false, reload_attempted = false;
	auto rollback = [&] {
		bool restored = true;
		if (etc_changed) restored = config::atomic_write(sshd_config, old, 0600) && restored;
		if (boot_changed) {
			const bool boot_restored = boot_error == ENOENT ? ::unlink(boot_sshd_config) == 0
			                                              : config::atomic_write(boot_sshd_config, boot, 0600);
			restored = boot_restored && restored;
		}
		if (reload_attempted) {
			auto reload = process::run({"rc-service", "sshd", "reload"});
			if (!reload.ok()) reload = process::run({"rc-service", "sshd", "restart"});
			restored = reload.ok() && restored;
		}
		if (!restored) log::error("could not restore the previous SSH port");
		api::err(out, -6, restored ? "Could not apply the SSH port. The previous settings were restored."
		                           : "Could not apply or restore the SSH port. Check the device configuration.");
	};
	if (!config::atomic_write(sshd_config, target, 0600, &etc_changed)) return rollback();
	if (!config::atomic_write(boot_sshd_config, boot_target, 0600, &boot_changed))
		return rollback();
	if (!running) return api::ok(out);

	reload_attempted = true;
	if (!process::run({"rc-service", "sshd", "reload"}).ok()) return rollback();
	for (int attempt = 0; attempt < 20; ++attempt) {
		auto result = process::run({"ss", "-H", "-lntp", filter});
		if (result.ok() && result.output.find(R"("sshd",pid=)") != std::string::npos) return api::ok(out);
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
	rollback();
}

bool ssh_enabled() { return !exists(ssh_stop_flag); }

// Whether SSH needs a new root password before it starts. A new image gives root the password "root"
// (nanokvm-base.post-install), as stock firmware does, and a migrated card keeps stock's; the device owner's
// password replaces it (auth change_user_password). Anything but a hash of another password needs a new one: no
// entry, an empty or locked one, a hash of "root", or a hash crypt cannot check. Runs on the worker: crypt is slow.
bool root_password_required()
{
	auto shadow = read(etc_shadow);
	if (!shadow) return true;
	std::istringstream lines(*shadow);
	for (std::string line; std::getline(lines, line);) {
		if (!line.starts_with("root:")) continue;
		auto end = line.find(':', 5);
		std::string hash = line.substr(5, end == std::string::npos ? std::string::npos : end - 5);
		if (hash.empty() || hash.front() != '$') return true;
		crypt_data data{};
		const char *result = crypt_r("root", hash.c_str(), &data);
		return !result || result[0] != '$' || hash == result;
	}
	return true;
}

// Turns SSH on for good and answers. Runs on the worker.
void start_ssh(http::Response &out)
{
	std::lock_guard lock(ssh_service_mutex);
	if (!process::run({"sh", "-c", std::string(reset_prefix) + ssh_script + " permanent_on"}).ok()) {
		log::error("failed to run SSH script");
		return api::err(out, -1, "operation failed");
	}
	::unlink(ssh_rescue_marker);
	api::ok(out);
}

} // namespace

void start_device_settings()
{
	loop::after(std::chrono::seconds(30), [] { loop::blocking(reconcile_mdns); });
}

void add_device_settings_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	auth::Guard admin_recent{{"admin"}, true};

	router.add("GET", "/api/vm/hostname", auth::guarded([](http::Request &, http::Response &res) {
		auto data = read(etc_hostname);
		if (!data) return api::err(res, -1, "read Hostname failed");
		std::string name = *data;
		std::erase(name, '\n');
		api::send(res, 0, "success", "{\"hostname\":" + api::quote(name) + "}");
	}, auth::viewer_guard()));
	router.add("POST", "/api/vm/hostname", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		std::optional<std::string> hostname;
		if (params) hostname = params->string("hostname", ok);
		if (!params || !ok || !hostname || hostname->empty()) return api::err(res, -1, "invalid arguments");
		if (auto e = invalid_hostname(*hostname)) return api::err(res, -1, *e);
		http::defer(req, res, [name = *hostname](http::Response &out) {
			auto current = read(etc_hostname);
			if (!current) return api::err(out, -1, "read Hostname failed");
			std::string old_name = trim(*current);
			if (old_name != name) {
				auto hosts = read(etc_hosts);
				if (!hosts) return api::err(out, -1, "read Hosts failed");
				if (!config::atomic_write(etc_hosts, replace_host_entry(*hosts, old_name, name), 0644))
					return api::err(out, -2, "failed to write data");
			}
			if (!config::atomic_write(boot_hostname, name, 0644)) return api::err(out, -2, "failed to write data");
			if (!config::atomic_write(etc_hostname, name, 0644)) return api::err(out, -3, "failed to write data");
			api::ok(out);
			log::debug("set Hostname: {}", name);
			// Applied after the answer, as the Go server does.
			loop::post([] {
				loop::blocking([] {
					if (!process::run({"hostname", "-F", etc_hostname}).ok()) log::warn("apply hostname failed");
				});
			});
		});
	}, admin));

	router.add("GET", "/api/vm/mdns", auth::guarded([](http::Request &, http::Response &res) {
		api::send(res, 0, "success", std::string("{\"enabled\":") + (avahi_daemon_pid().empty() ? "false" : "true") + "}");
	}, admin));
	router.add("POST", "/api/vm/mdns/enable", auth::guarded([](http::Request &req, http::Response &res) { set_mdns(req, res, true); }, admin));
	router.add("POST", "/api/vm/mdns/disable", auth::guarded([](http::Request &req, http::Response &res) { set_mdns(req, res, false); }, admin));

	router.add("GET", "/api/vm/ssh", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			bool enabled = ssh_enabled();
			bool rescue = !enabled && exists(ssh_rescue_marker);
			api::send(out, 0, "success",
			          std::format(R"({{"enabled":{},"rescue":{},"passwordRequired":{}}})", enabled, rescue,
			                      root_password_required()));
		});
	}, admin));
	router.add("GET", "/api/vm/ssh/port", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			std::lock_guard lock(ssh_service_mutex);
			if (auto port = effective_ssh_port(sshd_config))
				return api::send(out, 0, "success", std::format(R"({{"port":{}}})", *port));
			api::err(out, -3, "SSH settings do not specify a single effective port.");
		});
	}, admin));
	router.add("POST", "/api/vm/ssh/port", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		auto port = params ? params->integer("port", ok) : std::nullopt;
		if (!ok || !port || *port < 1 || *port > 65535) return api::err(res, -1, "Use a port from 1 to 65535.");
		http::defer(req, res, [port = static_cast<int>(*port)](http::Response &out) { set_ssh_port(port, out); });
	}, admin_recent));

	router.add("POST", "/api/vm/ssh/enable", auth::guarded([](http::Request &req, http::Response &res) {
		bool ok = true;
		auto params = api::Params::bind(req);
		if (!params) return api::err(res, -1, "invalid request");
		auto password = params->string("password", ok);
		auto encoding = params->string("passwordEncoding", ok);
		if (!ok) return api::err(res, -1, "invalid request");
		// No password keeps root's, unless it is still a default one.
		if (!password || password->empty()) {
			http::defer(req, res, [](http::Response &out) {
				if (root_password_required()) return api::err(out, -1, "a new root password is required");
				start_ssh(out);
			});
			return;
		}
		auto plain = auth::decode_new_password(*password, encoding.value_or(""));
		std::string lowered = plain ? trim(*plain) : "";
		for (auto &c : lowered) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		if (!plain || lowered == "root") return api::err(res, -1, "invalid root password");
		if (auto e = auth::validate_password(*plain)) return api::err(res, -1, *e);
		http::defer(req, res, [plain = *plain](http::Response &out) {
			// passwd reads the new password twice from standard input.
			auto r = process::run({"passwd", "root"}, {.input = plain + "\n" + plain + "\n"});
			if (!r.ok()) {
				log::error("failed to change root password before enabling SSH");
				return api::err(out, -1, "could not set root password");
			}
			auth::note_root_password();
			start_ssh(out);
		});
	}, admin_recent));
	router.add("POST", "/api/vm/ssh/disable", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			std::lock_guard lock(ssh_service_mutex);
			if (!process::run({"sh", "-c", std::string(ssh_script) + " permanent_off"}).ok()) {
				log::error("failed to run SSH script");
				return api::err(out, -1, "operation failed");
			}
			::unlink(ssh_rescue_marker);
			api::ok(out);
		});
	}, admin));

	router.add("POST", "/api/vm/system/reboot", auth::guarded([](http::Request &req, http::Response &res) {
		log::info("reboot system...");
		http::defer(req, res, [](http::Response &out) {
			if (!process::run({"reboot"}).ok()) {
				log::error("failed to reboot");
				return api::err(out, -1, "operation failed");
			}
			api::ok(out);
		});
	}, admin));
}

} // namespace nkos::system
