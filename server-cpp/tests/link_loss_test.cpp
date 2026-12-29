// When a Direct viewer's connection changes from CUBIC to BBR (video/link_loss).

#include "check.hpp"
#include "video/link_loss.hpp"

using namespace nkos::video;
using namespace std::chrono_literals;

int main()
{
	const LinkLoss::Clock::time_point t{1h};
	LinkLoss link;
	link.start(500);
	CHECK(!link.stalled(500, 40ms, 40ms, t));        // a stall without loss
	CHECK(!link.stalled(503, 45ms, 40ms, t + 1s));   // the first with loss
	CHECK(!link.stalled(509, 90ms, 40ms, t + 3s));   // lost in a full queue
	CHECK(!link.stalled(512, 45ms, 40ms, t + 32s));  // too long after the first
	CHECK(link.stalled(513, 45ms, 40ms, t + 62s));
	CHECK(link.stalled(520, 90ms, 40ms, t + 90s));   // still losing
	CHECK(link.stalled(520, 45ms, 40ms, t + 91s) && !link.stalled(520, 45ms, 40ms, t + 95s));  // BBR stalls by itself
	CHECK(!link.stalled(520, 45ms, 40ms, t + 100s) && link.stalled(530, 45ms, 40ms, t + 101s));
	return finish("link loss");
}
