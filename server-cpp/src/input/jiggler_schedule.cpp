#include "input/jiggler_schedule.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <optional>

namespace nkos::input::jiggler {

namespace {

// Minutes since midnight of "HH:MM".
std::optional<int> minutes(std::string_view text)
{
	auto digit = [&](std::size_t i) { return text[i] >= '0' && text[i] <= '9'; };
	if (text.size() != 5 || text[2] != ':' || !digit(0) || !digit(1) || !digit(3) || !digit(4)) return std::nullopt;
	int hour = (text[0] - '0') * 10 + text[1] - '0', minute = (text[3] - '0') * 10 + text[4] - '0';
	if (hour > 23 || minute > 59) return std::nullopt;
	return hour * 60 + minute;
}

} // namespace

std::string check(const Schedule &s)
{
	if (s.interval < min_interval || s.interval > max_interval) return "the interval is 5 to 3600 seconds";
	if (!minutes(s.from) || !minutes(s.to)) return "a time is HH:MM";
	if (s.days.size() > 7) return "a day is listed twice";
	for (std::size_t i = 0; i < s.days.size(); i++) {
		if (s.days[i] < 0 || s.days[i] > 6) return "a day is 0 (Sunday) to 6";
		if (std::find(s.days.begin(), s.days.begin() + static_cast<std::ptrdiff_t>(i), s.days[i]) !=
		    s.days.begin() + static_cast<std::ptrdiff_t>(i))
			return "a day is listed twice";
	}
	if (s.limited && s.days.empty()) return "choose at least one day";
	return "";
}

Schedule parse_schedule(std::string_view json)
{
	Schedule s;
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(s, json) || !check(s).empty()) return {};
	return s;
}

std::string write_schedule(const Schedule &s)
{
	std::string out;
	(void)glz::write_json(s, out);
	return out;
}

bool allowed(const Schedule &s, const tz::Local &now)
{
	if (!s.limited) return true;
	auto from = minutes(s.from), to = minutes(s.to);
	if (!from || !to) return false;
	auto on = [&](int day) { return std::find(s.days.begin(), s.days.end(), day) != s.days.end(); };
	int at = now.hour * 60 + now.minute;
	if (*from < *to) return on(now.weekday) && at >= *from && at < *to;
	// The period ends on the day after it started (equal times: a whole day).
	return (at >= *from && on(now.weekday)) || (at < *to && on((now.weekday + 6) % 7));
}

} // namespace nkos::input::jiggler
