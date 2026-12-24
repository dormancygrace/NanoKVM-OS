#pragma once

// For the chips' parts (device/soc.hpp).

#include <initializer_list>
#include <string>

namespace nkos::soc {

// A value the boot scripts or the kernel publish before the server starts, read once; anything but a known value is
// read again.
std::string identity_value(const char *path, std::initializer_list<const char *> known);

} // namespace nkos::soc
