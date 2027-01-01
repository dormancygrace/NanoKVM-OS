#pragma once

// When a Direct viewer that dropped pictures asks the encoder for the key frame it resumes on.

#include <algorithm>
#include <chrono>

namespace nkos::video {

class KeyFrameRequests {
public:
	using Clock = std::chrono::steady_clock;
	// The capture applies a request at most every 500 ms and the encoder then needs a frame or two for the IDR.
	static constexpr Clock::duration least = std::chrono::seconds(1);
	// A viewer that drops again within relapse_window of an IDR that resumed it may be too slow for the stream. Every
	// IDR goes to all viewers and costs the bits of many pictures, so beside viewers that keep up its requests space
	// out, doubling up to most, until it has kept up for relapse_calm.
	static constexpr Clock::duration most = std::chrono::seconds(8), relapse_window = std::chrono::seconds(3),
	                                 relapse_calm = std::chrono::seconds(10);

	// Pictures were dropped. waiting: the viewer waited for a key frame already.
	void dropped(bool waiting, Clock::time_point now)
	{
		if (resumed_ != Clock::time_point{}) {
			if (now - resumed_ < relapse_window) interval_ = std::min(interval_ * 2, most);
			else if (now - resumed_ >= relapse_calm) interval_ = least;
		}
		if (!waiting) waiting_since_ = now;
	}
	void resumed(Clock::time_point now) { resumed_ = now; }

	// Whether to ask now. arrived: the viewer has acknowledged everything sent to it. Before that the network is
	// stalled: the IDR would only wait behind the old pictures, the ones after it overflow the queue again, and this
	// viewer would count as too slow when the network is back. others: another viewer keeps up.
	bool due(bool arrived, bool others, Clock::time_point now) const
	{
		if (asked_ != Clock::time_point{} && now - asked_ < (others ? interval_ : least)) return false;
		return arrived || now - std::max(asked_, waiting_since_) >= most;
	}
	void asked(Clock::time_point now) { asked_ = now; }

private:
	Clock::time_point asked_{}, resumed_{}, waiting_since_{};
	Clock::duration interval_ = least;
};

} // namespace nkos::video
