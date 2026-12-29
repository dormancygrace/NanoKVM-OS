// Wi-Fi after the chip stopped answering. The AIC8800 driver refuses every command after one that timed out, until it is
// loaded again, which also resets the chip (parts/aic8800, 0011 and 0029). It says so in firmware_failed; this loads it
// again. Wi-Fi drops for some seconds and comes back as it was: joined, as an access point, with Bluetooth.

#include "network/internal.hpp"

#include "common/log.hpp"

#include <algorithm>
#include <mutex>
#include <thread>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace nkos::network {
namespace {

using std::chrono::seconds;
using std::chrono::steady_clock;

constexpr seconds check_interval{5};
// Between two reloads: doubled up to the longest, so that a broken chip does not keep Wi-Fi and the SDIO bus busy, and
// short again once Wi-Fi was well for the longest.
constexpr seconds shortest_pause{30}, longest_pause{300};
// For a reload that did not bring Wi-Fi back although the chip answers: likely to fail the same way for ever.
constexpr int max_incomplete = 5;
// A run of the script that takes longer hangs.
constexpr seconds longest_run{120};

bool firmware_failed()
{
	auto value = read_file("/sys/module/aic8800_fdrv/parameters/firmware_failed");
	return value && value->starts_with('Y');
}

// The script's mark: a reload has not brought back Wi-Fi yet, and nobody asked for something else since. wlan0 alone does
// not tell: it is also there when only the access point or wpa_supplicant did not start, or when Bluetooth loaded the driver.
bool reload_incomplete() { return exists("/run/nanokvm-wifi.reload"); }

// The script holds this lock while it changes Wi-Fi: the mark may then only mean that a reload is under way.
bool script_running()
{
	int fd = ::open("/run/nanokvm-wifi.lock", O_RDONLY | O_CLOEXEC);
	if (fd < 0) return false;
	bool running = ::flock(fd, LOCK_SH | LOCK_NB) != 0;
	::close(fd);
	return running;
}

void watch()
{
	std::optional<steady_clock::time_point> next, well_since, running_since;
	seconds pause = shortest_pause;
	int incomplete = 0;
	for (;; std::this_thread::sleep_for(check_interval)) {
		auto now = steady_clock::now();
		bool failed = firmware_failed();
		if (!failed && !reload_incomplete()) {
			incomplete = 0;
			if (!well_since) well_since = now;
			if (now - *well_since >= longest_pause) pause = shortest_pause;
			continue;
		}
		well_since.reset();
		if (!script_running()) running_since.reset();
		else if (!running_since) running_since = now;
		if (!failed && running_since && now - *running_since < longest_run) continue;
		if (next && now < *next) continue;
		// A Wi-Fi change is being applied: look again after it.
		if (!reserve_wifi()) continue;
		failed = firmware_failed();
		if (!failed && !reload_incomplete()) {
			finish_wifi({});
			continue;
		}
		auto release = trial_work_begin();
		log::warn("Wi-Fi: {}; loading the driver again", failed ? "the chip stopped answering" : "not back yet");
		// After the last attempt the script forgets what it was to bring back.
		bool last = incomplete + 1 >= max_incomplete;
		auto r = wifi_control.run(wifi_script, {"recover", last ? "last" : ""});
		auto err = r.ok() ? Error{} : make_error(r.error);
		failed = firmware_failed();
		bool back = !err || (!last && !failed && !reload_incomplete());
		auto ended = steady_clock::now();
		next = ended + pause;
		pause = std::min(pause * 2, longest_pause);
		auto took = std::chrono::duration_cast<std::chrono::milliseconds>(ended - now).count();
		if (!back) {
			// A chip that does not answer may still come back: that has no limit.
			if (!failed) incomplete++;
			log::error("Wi-Fi: not back after {} ms: {}", took, err.text);
		} else {
			incomplete = 0;
			log::info("Wi-Fi: back after {} ms{}", took, err ? ", but not Bluetooth" : "");
		}
		finish_wifi(back ? Error{} : err);
		release();
	}
}

} // namespace

void start_wifi_recovery()
{
	static std::once_flag once;
	std::call_once(once, [] { std::thread(watch).detach(); });
}

} // namespace nkos::network
