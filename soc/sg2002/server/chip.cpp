#include "chip.hpp"

#include "common/fs.hpp"
#include "common/text.hpp"
#include "device/identity.hpp"
#include "video/screen.hpp"

#include <cerrno>
#include <cstdint>
#include <fstream>
#include <sys/stat.h>

namespace nkos::soc {

// The boot profile (rootfs/compat/hardware); hw alone, which calls a Lite beta, on systems from before it.
std::string board_id()
{
	auto profile = fs::read_file("/var/lib/nanokvm/device/board-profile");
	return text::trim_space(profile ? *profile : fs::read_file("/var/lib/nanokvm/device/hw").value_or(""));
}

bool standard_root(const std::string &source, const std::string &type)
{
	return source == "/dev/mmcblk0p2" && (type == "ext4" || type == "f2fs");
}

// The ION pool (Device Tree).
std::optional<video::VideoPool> video_pool()
{
	std::ifstream in("/proc/device-tree/reserved-memory/ion/size", std::ios::binary);
	unsigned char b[4];
	if (!in.read(reinterpret_cast<char *>(b), 4) || in.gcount() != 4 || in.peek() != std::char_traits<char>::eof())
		return std::nullopt;
	std::uint32_t size = std::uint32_t(b[0]) << 24 | std::uint32_t(b[1]) << 16 | std::uint32_t(b[2]) << 8 | b[3];
	struct stat st{};
	// Any doubt about the property counts as reusable: it only withholds UHD.
	bool reusable = ::stat("/proc/device-tree/reserved-memory/ion/reusable", &st) == 0 || errno != ENOENT;
	return video::VideoPool{.mib = static_cast<int>(size >> 20), .reusable = reusable};
}

std::string hdmi_receiver() { return identity_value("/var/lib/nanokvm/device/hdmi_version", {"c", "ux", "d", "ue"}); }

// RTC_ST_ON_REASON.
std::string boot_reason()
{
	std::ifstream in("/sys/bus/nvmem/devices/cv1800-rtc-reason/nvmem", std::ios::binary);
	unsigned char raw[4];
	if (!in.read(reinterpret_cast<char *>(raw), 4)) return "";
	std::uint32_t value = raw[0] | raw[1] << 8 | raw[2] << 16 | static_cast<std::uint32_t>(raw[3]) << 24;
	std::uint32_t inputs = value >> 16;
	if ((value & 0xf) == 0) return "power";
	if (inputs & 0x800) return "watchdog";
	if (inputs & 0x200) return "overheat";
	if (inputs & 0x500) return "restart";
	return "";
}

} // namespace nkos::soc
