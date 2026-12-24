#include "system/hardware.hpp"

#include "device/soc.hpp"

namespace nkos::system {

std::string gpio_line(const char *controller, int offset)
{
	return std::string("gpio-v2:") + controller + ":" + std::to_string(offset);
}

const Hardware &hardware()
{
	static const Hardware h = soc::detect_hardware();
	return h;
}

} // namespace nkos::system
