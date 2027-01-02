#include "check.hpp"
#include "video/key_frame_requests.hpp"

using namespace std::chrono_literals;

int main()
{
	nkos::video::KeyFrameRequests r;
	decltype(r)::Clock::time_point now{1h};
	// Not during a stall, at once after it, and without acknowledgements every 8 s.
	r.dropped(false, now);
	CHECK(!r.due(false, false, now + 7900ms) && r.due(true, false, now) && r.due(false, false, now + 8s));
	// One drop after another: a viewer alone is held back for 1 s, one beside others for up to 8 s.
	for (int i = 0; i < 5; i++, now += 1s) {
		r.asked(now);
		r.resumed(now);
		r.dropped(false, now + 1s);
	}
	CHECK(r.due(true, false, now) && !r.due(true, true, now + 6900ms) && r.due(true, true, now + 7s));
	return finish("key frame requests");
}
