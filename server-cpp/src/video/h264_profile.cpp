#include "video/h264_profile.hpp"

#include <cctype>

namespace nkos::video {

ProfileLevel profile_level(std::string_view hex)
{
	if (hex.size() < 6) return {};
	unsigned v = 0;
	for (int i = 0; i < 6; i++) {
		char c = static_cast<char>(std::tolower(static_cast<unsigned char>(hex[i])));
		int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
		if (d < 0) return {};
		v = v << 4 | unsigned(d);
	}
	unsigned idc = v >> 16, iop = v >> 8 & 0xff;
	// A pattern of profile-iop, most significant bit first: 1 and 0 must match, x is either.
	auto is = [&](unsigned want, const char *pattern) {
		if (idc != want) return false;
		for (int b = 0; b < 8; b++) {
			bool bit = iop >> (7 - b) & 1;
			if ((pattern[b] == '1' && !bit) || (pattern[b] == '0' && bit)) return false;
		}
		return true;
	};
	H264Profile p = H264Profile::none;
	if (is(0x42, "x1xx0000") || is(0x4d, "1xxx0000") || is(0x58, "11xx0000")) p = H264Profile::constrained_baseline;
	else if (is(0x42, "x0xx0000") || is(0x58, "10xx0000")) p = H264Profile::baseline;
	else if (is(0x4d, "0x0x0000")) p = H264Profile::main;
	else if (is(0x58, "00xx0000")) p = H264Profile::extended;
	else if (is(0x64, "00000000")) p = H264Profile::high;
	else if (is(0x64, "00001100")) p = H264Profile::constrained_high;
	// Level 1b: level_idc 11 with constraint_set3 in the Baseline, Main and Extended profiles, level_idc 9 in others.
	unsigned level = v & 0xff;
	bool one_b = level == 9 || (level == 11 && (iop & 0x10) && (idc == 0x42 || idc == 0x4d || idc == 0x58));
	return {p, one_b ? 21 : level * 2};
}

std::optional<OfferedH264> offered_h264(std::string_view fmtp)
{
	if (fmtp.find("packetization-mode=1") == std::string_view::npos) return std::nullopt;
	auto at = fmtp.find("profile-level-id=");
	auto profile = profile_level(at == std::string_view::npos ? std::string_view("42000a") : fmtp.substr(at + 17)).profile;
	switch (profile) {
	case H264Profile::main:
		return OfferedH264{profile, StreamProfile::main, 5};
	case H264Profile::high:
		return OfferedH264{profile, StreamProfile::high, 4};
	case H264Profile::constrained_baseline:
		return OfferedH264{profile, StreamProfile::constrained_baseline, 3};
	case H264Profile::baseline:
		return OfferedH264{profile, StreamProfile::constrained_baseline, 2};
	case H264Profile::constrained_high:
		return OfferedH264{profile, StreamProfile::constrained_baseline, 1};
	default:
		return std::nullopt;
	}
}

} // namespace nkos::video
