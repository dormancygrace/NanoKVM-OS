#include "system/emmc_install.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/process.hpp"
#include "osupdate/osupdate.hpp"
#include "storage/go.hpp"

#include <fcntl.h>
#include <mutex>
#include <optional>
#include <sys/file.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace nkos::system::emmc_install {

namespace {

const std::string installer = "/usr/sbin/nkos-install-emmc", run_dir = "/run/nkos-install";
// One at a time: the script's look at the eMMC mounts it.
std::mutex mu;

std::string text(const std::string &path)
{
	std::string data;
	(void)storage::go::read_file(path, data);
	return storage::go::trim_space(data);
}

// The system always runs from mmcblk0: from the eMMC, from a card on the other boards.
bool available()
{
	return text("/sys/block/mmcblk0/device/type") == "SD" && text("/sys/block/mmcblk1/device/type") == "MMC" &&
	       ::access(installer.c_str(), X_OK) == 0;
}

// The script holds its lock for as long as it runs.
bool running()
{
	int fd = ::open((run_dir + "/lock").c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) return false;
	bool held = ::flock(fd, LOCK_SH | LOCK_NB) != 0;
	::close(fd);
	return held;
}

// The phase, "done", or "failed REASON"; empty when nothing was installed since the start.
std::string state() { return text(run_dir + "/state"); }
bool over(const std::string &s) { return s == "done" || s.starts_with("failed"); }

void status(http::Response &res)
{
	if (!available()) return api::send(res, 0, "success", "{\"available\":false}");
	std::lock_guard lock(mu);
	const bool busy = running();
	std::string phase = state(), reason;
	if (phase.starts_with("failed")) reason = phase.size() > 7 ? phase.substr(7) : "write";
	else if (!busy && !phase.empty() && phase != "done") reason = "interrupted";
	if (!reason.empty()) phase = "failed";
	// It still unmounts what it used; the next read tells the end.
	if (busy && over(phase)) phase = "boot", reason.clear();
	std::string json = std::string("{\"available\":true,\"running\":") + (busy ? "true" : "false") + ",\"phase\":" + gojson::quote(phase) +
	                   ",\"reason\":" + gojson::quote(reason);
	if (!busy) {
		// "SYSTEM DATA BYTES"
		auto found = process::run({installer, "status"});
		auto words = storage::go::fields(found.output);
		if (found.ok() && words.size() == 3 && (words[1] == "true" || words[1] == "false") &&
		    words[2].find_first_not_of("0123456789") == std::string::npos)
			json += ",\"system\":" + gojson::quote(words[0]) + ",\"data\":" + words[1] + ",\"size\":" + words[2];
	}
	api::send(res, 0, "success", json + "}");
}

void install(http::Response &res, bool wipe)
{
	if (!available()) return api::err(res, -1, "target");
	std::lock_guard lock(mu);
	if (running()) return api::err(res, -2, "busy");
	(void)::mkdir(run_dir.c_str(), 0755);
	(void)::unlink((run_dir + "/state").c_str());
	int log = ::open((run_dir + "/log").c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0600);
	std::vector<std::string> command{installer, "install"};
	if (wipe) command.push_back("wipe");
	osupdate::Error error;
	bool started = osupdate::start_detached(command, log, -1, error);
	if (log >= 0) ::close(log);
	if (!started) {
		log::error("installation on the eMMC: {}", error);
		return api::err(res, -3, "write");
	}
	// From here on GET tells.
	for (int i = 0; i < 60 && !running() && !over(state()); i++) std::this_thread::sleep_for(std::chrono::milliseconds(50));
	if (!running() && !over(state())) {
		log::error("installation on the eMMC: it did not start");
		return api::err(res, -3, "write");
	}
	log::info("installation on the eMMC started");
	api::ok(res);
}

void start(http::Response &res)
{
	if (!available()) return api::err(res, -1, "target");
	std::lock_guard lock(mu);
	if (running()) return api::err(res, -2, "busy");
	// No update and no recovery of this system runs or begins from here until the restart, and none waits for its own.
	static std::optional<osupdate::UpdateLock> update;
	osupdate::Error why;
	if (!update) update = osupdate::lock(why);
	if (!update) {
		log::warn("restart from the eMMC: {}", why);
		return api::err(res, -2, "busy");
	}
	if (auto r = process::run({installer, "idle"}); !r.ok()) {
		log::warn("restart from the eMMC: not finished: {}", r.started ? storage::go::trim_space(r.output) : r.error);
		update.reset();
		return api::err(res, -2, "busy");
	}
	// It refuses an eMMC without a system that starts.
	if (auto r = process::run({"nkos-boot-from", "emmc"}); !r.ok()) {
		log::error("restart from the eMMC: {}", r.started ? storage::go::trim_space(r.output) : r.error);
		update.reset();
		// Status 3: the eMMC has a system, but the chip did not take the boot mode. A power cut without the button does it.
		return api::err(res, -3, r.exit_code == 3 ? "mode" : "noSystem");
	}
	log::info("restarting from the eMMC");
	if (!process::run({"reboot"}).ok()) {
		if (auto r = process::run({"nkos-boot-from", "card"}); !r.ok()) log::error("start from the card again: {}", r.output);
		update.reset();
		return api::err(res, -4, "reboot");
	}
	api::ok(res);
}

} // namespace

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	router.add("GET", "/api/system/emmc", auth::guarded([](http::Request &req, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		http::defer(req, res, status);
	}, admin));
	router.add("POST", "/api/system/emmc/install", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [wipe = req.query_value("wipe") == "1"](http::Response &out) { install(out, wipe); });
	}, auth::Guard{{"admin"}, true}));
	router.add("POST", "/api/system/emmc/start", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, start);
	}, admin));
}

} // namespace nkos::system::emmc_install
