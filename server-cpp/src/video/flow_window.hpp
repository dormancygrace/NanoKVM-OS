#pragma once

// How many pictures may be on their way to a Direct viewer that acknowledges them. The limit keeps old pictures from
// piling up in the network, but one below what the round trip needs stops the sender between acknowledgements and its
// queue overflows: 8 pictures at 60 fps are 133 ms, less than one round trip over a distant VPN.

#include <algorithm>
#include <chrono>

namespace nkos::video {

// Keep most in step with flowControlWindow of direct.worker.ts.
constexpr int least_flow_window = 8, most_flow_window = 48;

// trip: the shortest round trip of the last minutes, as the kernel keeps it. Not the usual one, nor the time to an
// acknowledgement: both grow with the pictures in the network, and the limit would grow with them. Behind a proxy it is
// the way to the proxy, and the limit stays at the least. picture: how long the source shows one, zero when unknown.
constexpr int flow_window(std::chrono::microseconds trip, std::chrono::microseconds picture)
{
	if (picture.count() <= 0) return least_flow_window;
	// A lost packet takes a second round trip, and the page collects acknowledgements for up to 40 ms.
	auto pictures = (2 * trip + std::chrono::milliseconds(100)) / picture + 1;
	return static_cast<int>(std::clamp<decltype(pictures)>(pictures, least_flow_window, most_flow_window));
}

// How much longer than usual pictures may wait for the network after a key frame. A new connection sends some 14 KB in
// its first round trip and twice as much in each further one: a key frame of 200 KB takes four, and one more to its
// acknowledgement. The pictures behind it would overflow the queue, and those behind the next key frame again.
constexpr std::chrono::microseconds key_frame_delay(std::chrono::microseconds trip)
{
	return std::min<std::chrono::microseconds>(5 * trip, std::chrono::seconds(1));
}

} // namespace nkos::video
