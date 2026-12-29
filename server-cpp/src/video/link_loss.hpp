#pragma once

// Which congestion control a Direct viewer's connection needs. CUBIC, the kernel's default, takes every lost packet for
// congestion and slows down: over a VPN or a mobile link that loses 1 % the picture freezes on a connection with room
// to spare. BBR sends at the rate it measures and is not slowed by such loss. It is not for every link: over a round
// trip of 120 ms without loss a simulated viewer froze most of the time in every run with BBR, in one of six with CUBIC.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>

namespace nkos::video {

class LinkLoss {
public:
	using Clock = std::chrono::steady_clock;
	static constexpr auto repeats_within = std::chrono::seconds(30), clean_after = std::chrono::seconds(5);
	static constexpr auto queue_min = std::chrono::microseconds(20'000);

	// retransmitted: the packets the connection has sent again so far, here and below. It may have carried other
	// requests before this viewer.
	void start(std::uint32_t retransmitted) { retransmitted_ = retransmitted; }

	// The viewer dropped pictures; trip and shortest: the connection's round trip now and at best. Returns whether to
	// send with BBR from now on. That takes a second such stall in a short time with lost packets but no queue on the
	// link: one alone may be a passing disturbance. It ends with a stall after clean_after without loss.
	bool stalled(std::uint32_t retransmitted, std::chrono::microseconds trip, std::chrono::microseconds shortest,
	             Clock::time_point now)
	{
		bool lost = retransmitted != retransmitted_;
		retransmitted_ = retransmitted;
		if (!lost) return bbr_ = bbr_ && now - *last_ < clean_after;
		if (!bbr_ && trip > shortest + std::max(shortest / 2, queue_min)) return false;
		bbr_ = bbr_ || (last_ && now - *last_ <= repeats_within);
		last_ = now;
		return bbr_;
	}

private:
	std::uint32_t retransmitted_ = 0;
	std::optional<Clock::time_point> last_;
	bool bbr_ = false;
};

} // namespace nkos::video
