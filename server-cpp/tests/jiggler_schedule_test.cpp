// The mouse jiggler's interval and hours: what is accepted, and which times they cover.

#include "check.hpp"
#include "input/jiggler_schedule.hpp"

using namespace nkos::input::jiggler;

namespace {

nkos::tz::Local at(int weekday, int hour, int minute)
{
	nkos::tz::Local l;
	l.weekday = weekday;
	l.hour = hour;
	l.minute = minute;
	return l;
}

} // namespace

int main()
{
	Schedule s;
	CHECK(check(s).empty());
	CHECK(allowed(s, at(0, 3, 0)));  // not limited

	s.limited = true;
	CHECK(!allowed(s, at(1, 8, 59)));
	CHECK(allowed(s, at(1, 9, 0)));
	CHECK(allowed(s, at(5, 17, 59)));
	CHECK(!allowed(s, at(5, 18, 0)));
	CHECK(!allowed(s, at(6, 12, 0)));
	CHECK(!allowed(s, at(0, 12, 0)));

	// Over midnight: the night belongs to the day it starts on.
	s.days = {6};
	s.from = "22:00";
	s.to = "06:00";
	CHECK(!allowed(s, at(6, 5, 0)));
	CHECK(allowed(s, at(6, 22, 0)));
	CHECK(allowed(s, at(0, 5, 59)));
	CHECK(!allowed(s, at(0, 6, 0)));
	CHECK(!allowed(s, at(0, 22, 0)));

	// Equal times are a whole day from that time.
	s.from = s.to = "00:00";
	CHECK(allowed(s, at(6, 0, 0)));
	CHECK(allowed(s, at(6, 23, 59)));
	CHECK(!allowed(s, at(0, 0, 0)));

	auto refused = [](auto change) {
		Schedule t;
		t.limited = true;
		change(t);
		return !check(t).empty();
	};
	CHECK(refused([](Schedule &t) { t.interval = 4; }));
	CHECK(refused([](Schedule &t) { t.interval = 3601; }));
	CHECK(refused([](Schedule &t) { t.days = {}; }));
	CHECK(refused([](Schedule &t) { t.days = {7}; }));
	CHECK(refused([](Schedule &t) { t.days = {1, 1}; }));
	CHECK(refused([](Schedule &t) { t.from = "24:00"; }));
	CHECK(refused([](Schedule &t) { t.to = "9:00"; }));
	CHECK(refused([](Schedule &t) { t.to = "12:6x"; }));

	s.interval = 120;
	Schedule back = parse_schedule(write_schedule(s));
	CHECK(back.interval == 120 && back.limited && back.days == s.days && back.from == s.from && back.to == s.to);
	CHECK(parse_schedule("").interval == 15);
	CHECK(parse_schedule("{\"interval\":1}").interval == 15);
	CHECK(parse_schedule("{\"interval\":60,\"later\":true}").interval == 60);
	return finish("jiggler_schedule_test");
}
