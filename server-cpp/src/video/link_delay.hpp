#pragma once

// The delay a WebRTC viewer's link adds: a link narrower than the stream that has long buffers (Wi-Fi, mobile) queues
// the packets for seconds before it drops one, so the share of lost packets says nothing for long.

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace nkos::video {

// The middle 32 bits of an NTP time (1/65536 s), as sender reports carry it and receiver reports return it.
inline std::uint32_t ntp_middle(std::chrono::system_clock::time_point t)
{
	auto us = std::chrono::duration_cast<std::chrono::microseconds>(t.time_since_epoch()).count();
	// 1900 to 1970 is a number of whole seconds, of which 16 bits stay.
	return static_cast<std::uint32_t>(((us / 1000000 + 2208988800) << 16) + (us % 1000000 << 16) / 1000000);
}

// The round trip of the stream ssrc by the reports in one RTCP message (RFC 3550, 6.4.1): now, less the time of the
// sender report the page answers, less the time the page held it. Nothing without such a report, or when the device's
// clock was set in between.
inline std::optional<std::chrono::milliseconds> report_round_trip(const unsigned char *d, std::size_t size,
                                                                 std::uint32_t ssrc, std::uint32_t now)
{
	auto word = [&](std::size_t at) {
		return static_cast<std::uint32_t>(d[at]) << 24 | static_cast<std::uint32_t>(d[at + 1]) << 16 |
		       static_cast<std::uint32_t>(d[at + 2]) << 8 | d[at + 3];
	};
	for (std::size_t at = 0; at + 8 <= size;) {
		std::size_t end = at + (static_cast<std::size_t>(d[at + 2]) << 8 | d[at + 3]) * 4 + 4;
		if (end > size) break;
		// A receiver report (201), or the sender report (200) of a page that sends too: it has 20 bytes more.
		if (d[at + 1] == 200 || d[at + 1] == 201) {
			std::size_t block = at + (d[at + 1] == 200 ? 28 : 8);
			for (int left = d[at] & 31; left > 0 && block + 24 <= end; left--, block += 24) {
				if (word(block) != ssrc || word(block + 16) == 0) continue;
				std::uint32_t trip = now - word(block + 16) - word(block + 20);
				if (trip > 60u << 16) return std::nullopt;
				return std::chrono::milliseconds(static_cast<std::uint64_t>(trip) * 1000 >> 16);
			}
		}
		at = end;
	}
	return std::nullopt;
}

// Whether the packets pile up on a viewer's link, by the round trips of its reports (about one a second): two running
// are well above the shortest of the last half to one minute, and the last is not clearly shorter than the one before,
// which would be a queue that already drains.
class LinkDelay {
public:
	using Clock = std::chrono::steady_clock;
	static constexpr auto queued = std::chrono::milliseconds(250);
	static constexpr auto base_window = std::chrono::seconds(30), fresh = std::chrono::seconds(3);

	void add(std::chrono::milliseconds trip, Clock::time_point now)
	{
		// A gap can span both windows. Keep their boundaries even when a report arrives late.
		if (at_ == Clock::time_point{} || now - base_since_ >= 2 * base_window) {
			older_ = newer_ = trip;
			base_since_ = now;
		} else if (now - base_since_ >= base_window) {
			older_ = newer_;
			newer_ = trip;
			base_since_ += base_window;
		}
		newer_ = std::min(newer_, trip);
		bool high = trip >= std::min(older_, newer_) + queued;
		piling_ = high && high_ && trip >= last_ * 7 / 8;
		high_ = high;
		last_ = trip;
		at_ = now;
	}
	bool piling_up(Clock::time_point now) const { return piling_ && now - at_ < fresh; }

private:
	std::chrono::milliseconds older_{}, newer_{}, last_{};  // the shortest of the two windows, and the last one
	Clock::time_point base_since_{}, at_{};
	bool high_ = false, piling_ = false;
};

} // namespace nkos::video
