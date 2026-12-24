#include "system/hardware.hpp"

#include "common/log.hpp"
#include "device/board.hpp"

#include <fcntl.h>
#include <glob.h>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <map>

namespace nkos::system {

namespace {

// The lines with a name in the Device Tree, found without requesting a line or driving a pin.
std::map<std::string, std::string, std::less<>> named_lines()
{
	std::map<std::string, std::string, std::less<>> out;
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
					if (::ioctl(fd, GPIO_V2_GET_LINEINFO_IOCTL, &line) == 0 && line.name[0])
						out[line.name] = std::string("gpio-v2:") + chip.label + ":" + std::to_string(n);
				}
			}
			::close(fd);
		}
	}
	::globfree(&chips);
	return out;
}

Hardware load()
{
	Hardware h;
	const device::Board *b = device::board();
	if (!b) {
		log::error("ATX disabled: no recognized board revision");
		return h;
	}
	h.board = b->id;
	h.version = b->version;
	std::map<std::string, std::string, std::less<>> named;
	bool scanned = false;
	auto line = [&](std::string_view name) -> std::string {
		if (name.empty()) return {};
		if (name.contains(':')) return "gpio-v2:" + std::string(name);
		if (!scanned) named = named_lines(), scanned = true;
		auto it = named.find(name);
		return it == named.end() ? "" : it->second;
	};
	h.gpio_power = line(b->power);
	h.gpio_reset = line(b->reset);
	h.gpio_power_led = line(b->power_led);
	h.gpio_hdd_led = line(b->hdd_led);
	return h;
}

} // namespace

const Hardware &hardware()
{
	static const Hardware h = load();
	return h;
}

} // namespace nkos::system
