// Updates on trial: nkos-safe-update (firmware/alpine/safe-update) makes the root forget the update at any reboot
// until an administrator keeps it. The helper starts the trial before the first package change and reports the end of
// the transaction; the pages read its state from the tool's files.

#include "chip.hpp"
#include "common/oserr.hpp"
#include "osupdate/files.hpp"
#include "osupdate/gostr.hpp"
#include "osupdate/internal.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <fcntl.h>
#include <mntent.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

namespace nkos::osupdate {

namespace {

constexpr const char *tool = "/usr/sbin/nkos-safe-update";
// The tool's copy that started the trial also ends it, whichever version the update installed.
constexpr const char *running_tool = "/run/nkos-safe-update/tool";
constexpr const char *enabled_path = "/etc/nkos/update-trial.enabled";  // off without it
constexpr std::string_view root_devices[] = {"/dev/mmcblk0p2", "/dev/loop0", "/dev/root"};  // as nkos-safe-update's ROOTDEV
constexpr unsigned min_free_percent = 30;  // the tool's preflight: SPARE + 10
constexpr int tool_lock_fd = 9;

// The value of KEY= in a file of KEY=VALUE lines; empty when missing.
std::string value(const std::string &path, const std::string &key)
{
	for (const auto &line : gostr::split(files::read(path).value_or(""), "\n"))
		if (line.starts_with(key + "=")) return line.substr(key.size() + 1);
	return "";
}

std::int64_t number(const std::string &text)
{
	std::int64_t n = 0;
	std::from_chars(text.data(), text.data() + text.size(), n);
	return n;
}

// Why an update cannot run on trial here; empty when it can.
std::string unavailable()
{
	if (::access(tool, X_OK) != 0) return "unsupported";
	bool f2fs = false;
	if (FILE *mounts = ::setmntent("/proc/mounts", "re")) {
		while (const mntent *m = ::getmntent(mounts))
			if (std::string_view(m->mnt_dir) == "/")
				f2fs = std::ranges::count(root_devices, m->mnt_fsname) && std::string_view(m->mnt_type) == "f2fs";
		::endmntent(mounts);
	}
	if (!f2fs) return "unsupported";
	struct stat st{};
	if (::stat("/dev/watchdog0", &st) != 0 || !S_ISCHR(st.st_mode)) return "watchdog";
	struct statvfs fs{};
	if (::statvfs("/", &fs) != 0 || !fs.f_blocks || fs.f_bavail * 100 / fs.f_blocks < min_free_percent) return "space";
	return "";
}

// Runs the tool, its output going to the operation log. A lock is passed on as descriptor 9; the trial's guard keeps
// it for as long as the trial runs. The error is the tool's last line.
Error run_tool(const char *path, const char *command, int lock_fd = -1)
{
	int output = ::memfd_create("nkos-safe-update", MFD_CLOEXEC);
	if (output < 0) return oserr::errno_text(errno);
	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
	posix_spawn_file_actions_adddup2(&actions, output, 1);
	posix_spawn_file_actions_adddup2(&actions, output, 2);
	if (lock_fd >= 0) posix_spawn_file_actions_adddup2(&actions, lock_fd, tool_lock_fd);
	std::string shell = "/bin/sh", script = path, argument = command;
	char *argv[] = {shell.data(), script.data(), argument.data(), nullptr};
	pid_t pid = -1;
	int error = ::posix_spawn(&pid, argv[0], &actions, nullptr, argv, environ);
	posix_spawn_file_actions_destroy(&actions);
	int status = 0;
	if (!error)
		while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
		}
	std::string text;
	::lseek(output, 0, SEEK_SET);
	char buf[4096];
	for (ssize_t n; (n = ::read(output, buf, sizeof buf)) > 0;) text.append(buf, static_cast<std::size_t>(n));
	::close(output);
	if (error) return oserr::start_error(shell, error);
	(void)!::write(1, text.data(), text.size());
	if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return "";
	text = gostr::trim_space(text);
	auto last = text.rfind('\n');
	if (last != std::string::npos) text.erase(0, last + 1);
	return text.empty() ? "nkos-safe-update failed" : text;
}

} // namespace

TrialStatus trial_progress(const std::string &root, const std::string &boot_id, std::int64_t uptime)
{
	const std::string state = root + "/var/lib/nkos-safe-update/", run = root + "/run/nkos-safe-update/";
	TrialStatus s;
	s.last = value(state + "last", "result");
	s.last_id = value(state + "last", "id");
	// Decided trials first: a kept one has no pending record any more while its boot files are being installed.
	const std::string decision = files::read(run + "decision").value_or("");
	if (decision.starts_with("rollback")) s.state = "undoing";
	else if (decision.starts_with("confirm") && !files::exists(run + "confirmed")) s.state = "keeping";
	// A record of an earlier boot is one that the boot service has not finished yet.
	else if (value(state + "pending", "boot") == boot_id && !boot_id.empty()) {
		if (!files::exists(state + "applied")) s.state = "applying";
		else {
			s.remaining = std::max<std::int64_t>(0, number(files::read(run + "deadline").value_or("")) - uptime);
			s.state = s.remaining ? "waiting" : "undoing";
		}
	}
	s.boot_files_failed = files::exists(state + "activate-failed");
	s.failed_kernel = gostr::trim_space(files::read(state + "kernel-failed").value_or(""));
	return s;
}

TrialStatus get_trial()
{
	auto s = trial_progress("", gostr::trim_space(files::read("/proc/sys/kernel/random/boot_id").value_or("")),
	                        number(files::read("/proc/uptime").value_or("")));
	// A Pro keeps the settings beside its root, and nkos-slots tries its kernels.
	if constexpr (constexpr auto carrier = soc::chip.system.root_carrier; !carrier.empty()) {
		s.settings_stay = true;
		const auto result = files::read(std::string(carrier) + "/nkos/update-result").value_or("");
		if (result.starts_with("failed ")) s.failed_kernel = gostr::trim_space(result.substr(7));
	}
	s.enabled = files::exists(enabled_path);
	s.unavailable = unavailable();
	return s;
}

std::string to_json(const TrialStatus &s)
{
	return "{\"enabled\":" + json::boolean(s.enabled) + ",\"unavailable\":" + json::str(s.unavailable) + ",\"state\":" +
	       json::str(s.state) + ",\"remaining\":" + std::to_string(s.remaining) + ",\"last\":" + json::str(s.last) +
	       ",\"lastId\":" + json::str(s.last_id) + ",\"bootFilesFailed\":" + json::boolean(s.boot_files_failed) +
	       ",\"failedKernel\":" + json::str(s.failed_kernel) + ",\"settingsStay\":" + json::boolean(s.settings_stay) + "}";
}

Error set_trial_enabled(bool enabled)
{
	if (enabled) return write_atomic(enabled_path, "", 0644);
	int e = files::remove(enabled_path);
	return e && e != ENOENT ? oserr::path_error("remove", enabled_path, e) : "";
}

Error end_trial(bool keep)
{
	if (get_trial().state != "waiting") return "no update is waiting to be kept";
	// Detached: keeping a new kernel writes the boot partition and must survive a server restart.
	Error e;
	start_detached({"/bin/sh", running_tool, keep ? "confirm" : "rollback"}, -1, -1, e);
	return e;
}

bool Trial::possible()
{
	auto status = get_trial();
	return status.enabled && status.unavailable.empty();
}

Error Trial::begin(int lock_fd)
{
	if (!possible()) return "";
	if (auto e = run_tool(tool, "begin", lock_fd); !e.empty()) return "the update did not start: " + e;
	running_ = true;
	return "";
}

Error Trial::end(Error result)
{
	if (!std::exchange(running_, false)) return result;
	if (result.empty()) result = run_tool(running_tool, "applied");
	// When this fails too, the trial's own deadline undoes the update.
	if (!result.empty()) (void)run_tool(running_tool, "failed");
	return result;
}

} // namespace nkos::osupdate
