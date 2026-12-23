#include "system/hardware.hpp"

#include "common/log.hpp"
#include "common/arch.hpp"

#include <fcntl.h>
#include <glob.h>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <fstream>
#include <sstream>

namespace nkos::system {

namespace {

std::string read_all(const char *path, bool &ok)
{
	std::ifstream in(path);
	ok = static_cast<bool>(in);
	std::ostringstream s;
	s << in.rdbuf();
	return s.str();
}

std::string trim(const std::string &s)
{
	auto a = s.find_first_not_of(" \t\r\n");
	if (a == std::string::npos) return {};
	return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::string path(const char *label, int offset) { return std::string("gpio-v2:") + label + ":" + std::to_string(offset); }

Hardware pro_hardware()
{
	// Resolve the board DT names without requesting the lines or driving a pin.
	Hardware h;
	h.version = "Pro";
	glob_t chips{};
	if (::glob("/dev/gpiochip*", 0, nullptr, &chips) == 0) {
		for (std::size_t i = 0; i < chips.gl_pathc; ++i) {
			int fd = ::open(chips.gl_pathv[i], O_RDONLY | O_CLOEXEC);
			if (fd < 0) continue;
			gpiochip_info chip{};
			if (::ioctl(fd, GPIO_GET_CHIPINFO_IOCTL, &chip) == 0) {
				for (unsigned n = 0; n < chip.lines; ++n) {
					gpio_v2_line_info line{};
					line.offset = n;
					if (::ioctl(fd, GPIO_V2_GET_LINEINFO_IOCTL, &line) < 0) continue;
					std::string_view name(line.name);
					if (name == "atx-power") h.gpio_power = path(chip.label, n);
					if (name == "atx-reset") h.gpio_reset = path(chip.label, n);
					if (name == "atx-power-led") h.gpio_power_led = path(chip.label, n);
					if (name == "atx-hdd-led") h.gpio_hdd_led = path(chip.label, n);
				}
			}
			::close(fd);
		}
	}
	::globfree(&chips);
	if (!h.gpio_power.empty()) h.board = "pro";
	return h;
}

Hardware load()
{
	if (std::string_view(alpine_arch) == "aarch64") return pro_hardware();
	bool ok = false;
	std::string declared = read_all("/var/lib/nanokvm/device/hw", ok);
	if (!ok) log::error("ATX requires board revision: /var/lib/nanokvm/device/hw is missing");
	std::string hw = declared;
	std::erase(hw, '\n');
	std::string version = hw == "beta" ? "Beta" : hw == "pcie" ? "PCIE" : "Alpha";
	bool profile_ok = false;
	std::string profile = read_all("/var/lib/nanokvm/device/board-profile", profile_ok);
	if (profile_ok) declared = profile;
	Hardware h;
	h.version = version;
	h.board = trim(declared);
	if (h.board == "lite") {
		// Base/Lite has no ATX of its own; with the KVM-B board it is wired as the Full (Beta) one.
		h.version = "Beta";
		h.gpio_reset = path("3020000.gpio", 25);
	} else if (h.board == "alpha") {
		h.version = "Alpha";
		h.gpio_reset = path("3020000.gpio", 27);
		h.gpio_hdd_led = path("3020000.gpio", 25);
	} else if (h.board == "beta") {
		h.version = "Beta";
		h.gpio_reset = path("3020000.gpio", 25);
	} else if (h.board == "pcie") {
		h.version = "PCIE";
		h.gpio_reset = path("3020000.gpio", 25);
		h.gpio_hdd_led = path("5021000.gpio", 3);
	} else {
		log::error("ATX disabled: no recognized board revision");
		h.board.clear();
		return h;
	}
	h.gpio_power = path("3020000.gpio", 23);
	h.gpio_power_led = path("3020000.gpio", 24);
	return h;
}

} // namespace

const Hardware &hardware()
{
	static const Hardware h = load();
	return h;
}

} // namespace nkos::system
