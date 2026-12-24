#include "chip.hpp"

#include "common/fs.hpp"
#include "common/text.hpp"
#include "device/identity.hpp"
#include "system/hardware.hpp"
#include "video/screen.hpp"

#include <fcntl.h>
#include <glob.h>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nkos::soc {

system::Hardware detect_hardware()
{
	// Resolve the board DT names without requesting the lines or driving a pin.
	system::Hardware h;
	h.version = "Pro";
	glob_t chips{};
	if (::glob("/dev/gpiochip*", 0, nullptr, &chips) == 0) {
		for (std::size_t i = 0; i < chips.gl_pathc; ++i) {
			int fd = ::open(chips.gl_pathv[i], O_RDONLY | O_CLOEXEC);
			if (fd < 0) continue;
			gpiochip_info info{};
			if (::ioctl(fd, GPIO_GET_CHIPINFO_IOCTL, &info) == 0) {
				for (unsigned n = 0; n < info.lines; ++n) {
					gpio_v2_line_info line{};
					line.offset = n;
					if (::ioctl(fd, GPIO_V2_GET_LINEINFO_IOCTL, &line) < 0) continue;
					std::string_view name(line.name);
					if (name == "atx-power") h.gpio_power = system::gpio_line(info.label, n);
					if (name == "atx-reset") h.gpio_reset = system::gpio_line(info.label, n);
					if (name == "atx-power-led") h.gpio_power_led = system::gpio_line(info.label, n);
					if (name == "atx-hdd-led") h.gpio_hdd_led = system::gpio_line(info.label, n);
				}
			}
			::close(fd);
		}
	}
	::globfree(&chips);
	if (!h.gpio_power.empty()) h.board = "pro";
	return h;
}

std::string device_model()
{
	// Sipeed version_fix recognizes (Desk- and (ATX- in the receiver version.
	const auto version = fs::read_file("/proc/lt6911_info/version").value_or("");
	if (version.contains("(Desk-")) return "NanoKVM Pro Desk";
	if (version.contains("(ATX-")) return "NanoKVM Pro PCIe";
	return {};
}

std::string port_power() { return "pro"; }

bool standard_root(const std::string &source, const std::string &type)
{
	struct stat carrier{}, partition{};
	return source == "/dev/loop0" && type == "ext4" &&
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

std::string monitor_board() { return "pro"; }

std::string hdmi_receiver()
{
	auto chip_id = identity_value("/proc/lt6911_info/chip_id", {"lt6911uxc", "lt6911d"});
	if (chip_id == "lt6911uxc") return "ux";
	if (chip_id == "lt6911d") return "d";
	return "";
}

} // namespace nkos::soc
