#include "chip.hpp"

#include "common/fs.hpp"
#include "common/log.hpp"
#include "common/text.hpp"
#include "device/identity.hpp"
#include "system/hardware.hpp"
#include "video/screen.hpp"

#include <cerrno>
#include <cstdint>
#include <fstream>
#include <sys/stat.h>

namespace nkos::soc {

system::Hardware detect_hardware()
{
	using system::gpio_line;
	auto declared = fs::read_file("/var/lib/nanokvm/device/hw");
	if (!declared) log::error("ATX requires board revision: /var/lib/nanokvm/device/hw is missing");
	std::string board = declared.value_or("");
	if (auto profile = fs::read_file("/var/lib/nanokvm/device/board-profile")) board = *profile;
	system::Hardware h;
	h.board = text::trim_space(board);
	if (h.board == "lite") {
		// Base/Lite has no ATX of its own; with the KVM-B board it is wired as the Full (Beta) one.
		h.version = "Beta";
		h.gpio_reset = gpio_line("3020000.gpio", 25);
	} else if (h.board == "alpha") {
		h.version = "Alpha";
		h.gpio_reset = gpio_line("3020000.gpio", 27);
		h.gpio_hdd_led = gpio_line("3020000.gpio", 25);
	} else if (h.board == "beta") {
		h.version = "Beta";
		h.gpio_reset = gpio_line("3020000.gpio", 25);
	} else if (h.board == "pcie") {
		h.version = "PCIE";
		h.gpio_reset = gpio_line("3020000.gpio", 25);
		h.gpio_hdd_led = gpio_line("5021000.gpio", 3);
	} else {
		log::error("ATX disabled: no recognized board revision");
		std::string hw = declared.value_or("");
		std::erase(hw, '\n');
		h.version = hw == "beta" ? "Beta" : hw == "pcie" ? "PCIE" : "Alpha";
		h.board.clear();
		return h;
	}
	h.gpio_power = gpio_line("3020000.gpio", 23);
	h.gpio_power_led = gpio_line("3020000.gpio", 24);
	return h;
}

std::string device_model()
{
	const auto &board = system::hardware().board;
	if (board == "alpha" || board == "beta") return "NanoKVM Cube";
	if (board == "pcie") return "NanoKVM PCIe";
	// The base profile also covers boards whose OLED did not respond.
	if (board == "lite") return "NanoKVM Lite";
	return {};
}

std::string port_power()
{
	if (text::trim_space(fs::read_file("/var/lib/nanokvm/device/hw").value_or("")) == "pcie") return "none";
	struct stat st{};
	if (::stat("/var/lib/nanokvm/device/oled_exist", &st) != 0) return "shared";
	return "board";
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

std::string monitor_board() { return identity_value("/var/lib/nanokvm/device/hw", {"alpha", "beta", "pcie"}); }
std::string hdmi_receiver() { return identity_value("/var/lib/nanokvm/device/hdmi_version", {"c", "ux", "d", "ue"}); }

} // namespace nkos::soc
