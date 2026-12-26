// The delay of a WebRTC viewer's link (video/link_delay): the round trip in a page's report, and when it means a queue.

#include "check.hpp"
#include "video/link_delay.hpp"
#include <vector>

using namespace nkos::video;
using namespace std::chrono_literals;

// A receiver report of one block: stream 0x01020304, sent at 10.0 s, held for 0.5 s.
static std::vector<unsigned char> report()
{
	std::vector<unsigned char> d(32);
	d[0] = 0x81, d[1] = 201, d[3] = 7;
	d[8] = 1, d[9] = 2, d[10] = 3, d[11] = 4, d[25] = 10, d[30] = 0x80;
	return d;
}
int main()
{
	auto d = report();
	const std::uint32_t at = (10u << 16) + (3u << 14);  // 10.75 s
	CHECK(report_round_trip(d.data(), d.size(), 0x01020304, at) == 250ms);
	CHECK(!report_round_trip(d.data(), d.size(), 5, at) && !report_round_trip(d.data(), 31, 0x01020304, at));
	CHECK(!report_round_trip(d.data(), d.size(), 0x01020304, 10u << 16));  // the clock went back
	CHECK(ntp_middle(std::chrono::system_clock::time_point(1500ms)) == ((2208988801u << 16) | 0x8000));

	LinkDelay link;
	LinkDelay::Clock::time_point t{1h};
	auto after = [&](std::chrono::milliseconds trip) { return link.add(trip, t += 1s), link.piling_up(t); };
	CHECK(!after(20ms) && !after(400ms) && !after(30ms));    // one late report
	CHECK(!after(400ms) && after(900ms) && after(1600ms));   // a growing queue
	CHECK(!link.piling_up(t + 3s));                          // no reports
	CHECK(!after(1000ms) && !after(500ms) && !after(30ms));  // it drains
	for (int i = 0; i < 70; i++) after(600ms);
	CHECK(!after(620ms));  // a longer way, not a queue
	t += 61s;
	CHECK(!after(1000ms) && !after(1000ms));  // both old windows expired while reports stopped
	return finish("link delay");
}
