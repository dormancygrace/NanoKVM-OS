#pragma once

// Parameter sets of key frames, rewritten before they reach a viewer.
//
// The SG2002 H.265 encoder in SmartP mode codes two temporal sub-layers: the IDR and every background ("virtual
// I") frame have TemporalId 0, all other frames TemporalId 1. Its VPS and SPS signal per-sub-layer ordering info
// with max_dec_pic_buffering_minus1[0] = 0, a one-picture DPB for sub-layer 0, although the background frame
// predicts from the long-term picture and so needs two. Chrome's hardware HEVC decoder rejects the first
// background frame; WebRTC then freezes and the Direct client resets its decoder and asks for an IDR each time.
// Signalling one set for all sub-layers (sub_layer_ordering_info_present_flag = 0, with the highest sub-layer's
// values) makes the parameter sets consistent; the slices are untouched.
//
// The encoders also write no VUI, so decoders guess how the YUV is coded: WebCodecs drew the limited-range BT.709
// picture of the HDMI receiver as full range (washed out). The SPS of each key frame gets a video_signal_type
// (limited range, BT.709 primaries, transfer and matrix); an SPS that has a VUI keeps its range and only gets what
// is missing.

#include "video/encoder.hpp"
#include "video/frame.hpp"

#include <array>
#include <optional>
#include <string_view>

namespace nkos::video {

// Two Annex B SPS units (four-byte start codes) differing only in H.264 VUI clock values.
bool h264_clock_change(std::string_view before, std::string_view after);

// Rewrites the parameter sets of an Annex B key frame in place: sets that shrink move the data start later; sets
// that grow (the colour description adds bytes) copy the frame into a new buffer with the same headroom.
void fix_parameter_sets(Codec codec, bool colour, Frame &frame);

// What a file with the stream says about it (recorder.hpp), from an SPS without its start code: the size of the
// shown picture and, for H.265, the fields its configuration record repeats.
struct SpsInfo {
	int width = 0, height = 0;
	std::array<unsigned char, 12> profile_tier_level{};
	int sub_layers = 1;
	bool temporal_id_nested = false;
	int chroma_format = 1, luma_bits = 8, chroma_bits = 8;
};
std::optional<SpsInfo> read_sps(Codec codec, std::string_view sps);

// Whether a key frame is an IDR picture. The encoder's key frames include the SmartP background pictures, which refer
// to a long-term picture: a viewer starts or resumes only at an IDR.
bool idr_picture(Codec codec, const Frame &frame);
// The picture size of an H.264 key frame, from its SPS; false when it has none that can be read.
bool h264_picture_size(const Frame &frame, int &width, int &height);

} // namespace nkos::video
