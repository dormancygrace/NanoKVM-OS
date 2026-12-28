// Wi-Fi after the chip stopped answering. The AIC8800 driver refuses every command after one that timed out, until it is
// loaded again, which also resets the chip (parts/aic8800, 0011 and 0029). It says so in firmware_failed; this loads it
// again. Wi-Fi drops for some seconds and comes back as it was: joined, as an access point, with Bluetooth.

#include "network/internal.hpp"

#include "common/log.hpp"

#include <algorithm>
#include <mutex>
#include <thread>

namespace nkos::network {
namespace {

using std::chrono::seconds;
using std::chrono::steady_clock;

constexpr seconds check_interval{5};
// Between two reloads: doubled up to the longest while the chip fails again within it, so that a broken chip does not
// keep Wi-Fi and the SDIO bus busy.
constexpr seconds shortest_pause{30}, longest_pause{300};
constexpr int max_failed_reloads = 5;

bool firmware_failed()
{
	auto value = read_file("/sys/module/aic8800_fdrv/parameters/firmware_failed");
	return value && value->starts_with('Y');
}

Error reload_driver()
{
	RunOptions options;
	// Longer than the Wi-Fi settings wait: the script must not end between unloading and loading.
	options.timeout = seconds(90);
	options.wait_delay = seconds(2);
	auto r = run(unprotected(wifi_script, {"reload-driver"}), options);
	return r.ok() ? Error{} : make_error(r.error);
}

void watch()
{
	std::optional<steady_clock::time_point> last;
	seconds pause = shortest_pause;
	int failed_reloads = 0;
	for (;; std::this_thread::sleep_for(check_interval)) {
		// A reload that ended without wlan0 is tried again; Wi-Fi turned off meanwhile stays off. The button's setup
		// access point also runs with Wi-Fi turned off, and the script marks that it is still owed.
		bool wanted = wifi_control.enabled() || exists("/run/nanokvm-wifiap.reload");
		bool missing = failed_reloads > 0 && failed_reloads < max_failed_reloads && wanted && !wifi_control.present();
		if (!firmware_failed() && !missing) continue;
		if (last && steady_clock::now() - *last < pause) continue;
		// A Wi-Fi change is being applied: look again after it.
		if (!reserve_wifi()) continue;
		auto release = trial_work_begin();
		log::warn("Wi-Fi: {}; loading the driver again", missing ? "still no wlan0" : "the chip stopped answering");
		auto began = steady_clock::now();
		pause = last && began - *last < longest_pause ? std::min(pause * 2, longest_pause) : shortest_pause;
		auto err = reload_driver();
		last = steady_clock::now();
		auto took = std::chrono::duration_cast<std::chrono::milliseconds>(*last - began).count();
		if (err) {
			failed_reloads++;
			log::error("Wi-Fi: the driver did not load again after {} ms: {}", took, err.text);
		} else {
			failed_reloads = 0;
			log::info("Wi-Fi: the driver is loaded again after {} ms", took);
		}
		finish_wifi(err);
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
