#include "chip.hpp"

#include "common/fs.hpp"
#include "common/text.hpp"
#include "device/identity.hpp"
#include "video/screen.hpp"

#include <chrono>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <string_view>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace nkos::soc {

std::string board_id()
{
	// The label in the receiver's flash, as Sipeed's server reads it. An EDID write could damage it, and then the touch
	// controller decides: its driver binds only where the controller answers (0062-desk-identity.patch).
	const auto label = fs::read_file("/proc/lt6911_info/version").value_or("");
	if (label.contains("Desk")) return "pro-desk";
	if (label.contains("ATX")) return "pro-pcie";
	std::error_code ec;
	for (const auto &device : std::filesystem::directory_iterator("/sys/bus/i2c/drivers/cst816x", ec))
		if (device.path().filename().string().ends_with("-0015")) return "pro-desk";
	return {};
}

bool standard_root(const std::string &source, const std::string &type)
{
	struct stat carrier{}, partition{};
	return source == "/dev/loop0" && (type == "f2fs" || type == "ext4") &&
	       text::trim_space(fs::read_file("/sys/block/loop0/loop/backing_file").value_or("")) == "/media/stock/nkos/rootfs.img" &&
	       ::stat("/media/stock", &carrier) == 0 && ::stat("/dev/mmcblk0p17", &partition) == 0 &&
	       S_ISBLK(partition.st_mode) && carrier.st_dev == partition.st_rdev;
}

std::optional<video::VideoPool> video_pool()
{
	// Direct and WebRTC only after the video encoder has registered its V4L2 device.
	struct stat st{};
	bool encoder = ::stat("/sys/bus/platform/devices/4010000.video-encoder/video4linux", &st) == 0;
	return video::VideoPool{.dedicated = true, .mjpeg_only = !encoder};
}

std::string hdmi_receiver()
{
	auto chip_id = identity_value("/proc/lt6911_info/chip_id", {"lt6911uxc", "lt6911d"});
	if (chip_id == "lt6911uxc") return "ux";
	if (chip_id == "lt6911d") return "d";
	return "";
}

namespace {

bool switch_receiver_file(const char *name, bool on)
{
	const std::string_view state = on ? "on" : "off";
	int fd = ::open((std::string("/proc/lt6911_info/") + name).c_str(), O_WRONLY | O_CLOEXEC);
	if (fd < 0) return false;
	bool ok = ::write(fd, state.data(), state.size()) == static_cast<ssize_t>(state.size());
	::close(fd);
	return ok;
}

} // namespace

// The LT6911's rail alone. Never the splitter's (hdmi_power): powered up with the receiver off, it shows the computer no
// monitor.
bool receiver_power(bool on) { return switch_receiver_file("power", on); }

bool receiver_signal()
{
	if (fs::read_file("/proc/lt6911_info/status").value_or("").starts_with("disappear")) return false;
	return std::atoi(fs::read_file("/proc/lt6911_info/width").value_or("1").c_str()) > 0;
}

// The splitter drops the computer's hot-plug line about 4 s after the picture ends, and this pin with it.
bool monitor_present() { return !fs::read_file("/proc/lt6911_info/hdmi_rx_status").value_or("").starts_with("extract"); }

// The splitter joins the EDID of a display on HDMI OUT with ours while the output is on. The computer reads the result
// again when the splitter restarts. It restarts with the receiver on (receiver_power), after the 3 s it was tested with.
bool hdmi_output(bool on)
{
	auto state = [](const char *file) {
		return text::trim_space(fs::read_file(std::string("/proc/lt6911_info/") + file).value_or(""));
	};
	if (!receiver_power(true)) return false;
	const auto previous = state("loopout_power");
	// A server that ended during the restart left the splitter without power.
	if (previous == (on ? "on" : "off") && state("hdmi_power") == "on") return true;
	if (!switch_receiver_file("loopout_power", on)) return false;
	if (switch_receiver_file("hdmi_power", false)) {
		std::this_thread::sleep_for(std::chrono::seconds(3));
		if (switch_receiver_file("hdmi_power", true)) return true;
	}
	// A failed restart did not apply the new EDID. Restore the previous choice if known and try to leave the splitter on.
	if (previous == "on" || previous == "off") switch_receiver_file("loopout_power", previous == "on");
	switch_receiver_file("hdmi_power", true);
	return false;
}

// COMM_ABORT_STATUS, which U-Boot passes on the command line. No bit is a power-on, but a loader that does not read
// the register passes the same: unknown. A restart of the stock system shows as a watchdog reset (bringup/init.c).
std::string boot_reason()
{
	const std::string line = fs::read_file("/proc/cmdline").value_or("");
	const std::string key = "boot_reason=";
	auto at = line.find(key);
	if (at == std::string::npos) return "";
	auto value = std::strtoul(line.c_str() + at + key.size(), nullptr, 0);
	// The stock restart uses WDT0. Keep independent WDT2 and thermal indications.
	if ((value & 0x04) && ::access("/dev/nkos-from-stock", F_OK) == 0) value = (value & ~0x04UL) | 0x01;
	if (value & 0x14) return "watchdog";  // WDT2, WDT0
	if (value & 0x02) return "overheat";
	if (value & 0x01) return "restart";
	return "";
}

} // namespace nkos::soc
