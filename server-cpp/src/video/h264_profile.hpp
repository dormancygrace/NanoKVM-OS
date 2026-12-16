#pragma once

// H.264 profiles as an SDP names them, and the stream the device has for a page that offers one.

#include "video/encoder.hpp"

#include <optional>
#include <string_view>

namespace nkos::video {

// The H.264 sub-profile a profile-level-id names (RFC 6184, 8.1, Table 5: profile_idc and the constraint bits of
// profile-iop); none for a profile outside the table.
enum class H264Profile { none, constrained_baseline, baseline, main, extended, high, constrained_high };

struct ProfileLevel {
	H264Profile profile = H264Profile::none;
	unsigned level = 0;  // level_idc times two, so that level 1b (between 1 and 1.1) has a place: 21

	bool accepts(ProfileLevel stream) const
	{
		return profile != H264Profile::none && profile == stream.profile && level >= stream.level;
	}
};

// Of the six hexadecimal digits of a profile-level-id; no profile when they are not that.
ProfileLevel profile_level(std::string_view hex);

// The device stream for one offered H.264 payload, and how well the payload suits: the larger rank is answered.
struct OfferedH264 {
	H264Profile profile;
	StreamProfile stream;
	int rank;
};

// From the fmtp parameters of an offered payload; nullopt for one the device has no stream for (packetization mode
// 0, a profile outside the table, Extended). Main gets the Main stream and High the High one. Baseline and
// Constrained Baseline get Constrained Baseline. So does Constrained High: the encoder's High stream does not carry
// its constraint flags, and Constrained Baseline is a stream every High decoder takes. A payload without
// profile-level-id is Baseline (RFC 6184, 8.1). The level is not looked at.
std::optional<OfferedH264> offered_h264(std::string_view fmtp);

} // namespace nkos::video
