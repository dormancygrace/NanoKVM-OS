// When a Direct viewer that dropped pictures asks for a key frame (video/key_frame_requests).

#include "check.hpp"
#include "video/key_frame_requests.hpp"

using namespace nkos::video;
using namespace std::chrono_literals;

namespace {

const KeyFrameRequests::Clock::time_point start{1h};

// Drops and resumes n times in a row, each request answered at once. Returns the time of the last drop.
KeyFrameRequests::Clock::time_point relapse(KeyFrameRequests &r, int n)
{
	auto now = start;
	for (int i = 0; i < n; i++, now += 1s) {
		r.dropped(false, now);
		r.asked(now);
		r.resumed(now);
	}
	r.dropped(false, now);
	return now;
}

} // namespace

int main()
{
	{
		KeyFrameRequests joined;
		CHECK(joined.due(true, false, start));
		joined.asked(start);
		CHECK(!joined.due(true, false, start + 900ms) && joined.due(true, false, start + 1s));
	}
	{
		// A stall: nothing until the old pictures have arrived, then at once.
		KeyFrameRequests stalled;
		stalled.dropped(false, start);
		CHECK(!stalled.due(false, false, start) && !stalled.due(false, false, start + 7900ms));
		CHECK(stalled.due(true, false, start + 1200ms));
		// Without acknowledgements for that long it asks anyway, and as rarely again.
		CHECK(stalled.due(false, false, start + 8s));
		stalled.asked(start + 8s);
		CHECK(!stalled.due(false, false, start + 15s) && stalled.due(false, false, start + 16s));
	}
	{
		// One drop after another: a viewer alone is not held back, one beside others up to 8 s.
		KeyFrameRequests slow;
		auto now = relapse(slow, 5);
		CHECK(slow.due(true, false, now));
		CHECK(!slow.due(true, true, now + 6900ms) && slow.due(true, true, now + 7s));
		// Forgotten after a calm while.
		slow.asked(now);
		slow.resumed(now);
		slow.dropped(false, now + 10s);
		slow.asked(now + 10s);
		CHECK(!slow.due(true, true, now + 10900ms) && slow.due(true, true, now + 11s));
	}
	return finish("key frame requests");
}
