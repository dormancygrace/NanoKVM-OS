#include "chip.hpp"

#include "common/fs.hpp"
#include "common/text.hpp"
#include "device/identity.hpp"
#include "video/screen.hpp"

#include <sys/stat.h>

namespace nkos::soc {

std::string board_id()
{
	// Sipeed version_fix recognizes (Desk- and (ATX- in the receiver version.
	const auto version = fs::read_file("/proc/lt6911_info/version").value_or("");
	if (version.contains("(Desk-")) return "pro-desk";
	if (version.contains("(ATX-")) return "pro-pcie";
	return {};
}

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

std::string hdmi_receiver()
{
	auto chip_id = identity_value("/proc/lt6911_info/chip_id", {"lt6911uxc", "lt6911d"});
	if (chip_id == "lt6911uxc") return "ux";
	if (chip_id == "lt6911d") return "d";
	return "";
}

} // namespace nkos::soc
