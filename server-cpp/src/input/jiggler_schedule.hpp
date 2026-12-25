#pragma once

// When the mouse jiggler moves the mouse: how long after the last input, and at which hours of which days of the
// device's clock (/etc/nkos/mouse-jiggler.json).

#include "common/tz.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace nkos::input::jiggler {

inline constexpr int min_interval = 5, max_interval = 3600;

struct Schedule {
	int interval = 15;             // seconds without input before a move, and between two moves
	bool limited = false;          // false: at all times
	std::vector<int> days{1, 2, 3, 4, 5};  // 0 = Sunday; the day a period starts on
	std::string from = "09:00", to = "18:00";  // to at or before from is on the next day
};

// Empty when s can be used, else what is wrong with it.
std::string check(const Schedule &s);
// The file's content; one that does not parse or is not usable gives the defaults.
Schedule parse_schedule(std::string_view json);
std::string write_schedule(const Schedule &s);
// Whether the mouse may be moved at this time of the device.
bool allowed(const Schedule &s, const tz::Local &now);

} // namespace nkos::input::jiggler
