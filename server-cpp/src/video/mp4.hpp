#pragma once

// An MP4 file with one H.264 or H.265 track, its index (moov) before the pictures: players can seek in it and show it
// while it is still being loaded. Everything but the pictures themselves is made here.

#include "video/clip_store.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace nkos::video::mp4 {

// The NAL units of an Annex B access unit, without start codes and trailing zeros.
std::vector<Nal> nal_units(const unsigned char *data, std::size_t size);

// Splits a key picture into its parameter sets (the format) and what goes into the file as its sample; nullopt when
// it has no complete, readable parameter sets.
std::optional<ClipFormat> key_picture(Codec codec, const std::vector<Nal> &units, std::vector<Nal> &sample);
// The units of another picture that go into its sample.
std::vector<Nal> delta_picture(Codec codec, const std::vector<Nal> &units);

struct Sample {
	std::uint32_t size = 0;
	std::int64_t at_us = 0;
};
struct Track {
	ClipFormat format;
	std::vector<Sample> samples;
	std::vector<std::uint32_t> gop_samples;  // how many samples each GOP has; its first is a key picture
	std::int64_t end_us = 0;                 // the end of the last sample
	std::int64_t created = 0;                // seconds since 1970, of the first picture
};
// The file up to its first sample; the samples follow in order. nullopt without samples or for 4 GiB and more.
std::optional<std::string> file_head(const Track &track);

} // namespace nkos::video::mp4
