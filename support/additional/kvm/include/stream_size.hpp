#pragma once
#include <cstdint>
namespace nanokvm {
// Portrait profiles share the ordinary landscape rate for their pixel tier.
inline unsigned portrait_fps_limit(unsigned w, unsigned h) {
    if (w == 720 && h == 1280) return 120;
    if (w == 1080 && h == 1920) return 75;
    if (w == 1088 && h == 1920) return 75;
    if (w == 1440 && h == 2560) return 50;
    return 0;
}
struct StreamSize { uint16_t width; uint16_t height; };
inline StreamSize limit_stream_width(StreamSize size, uint16_t maximum) {
    if (!maximum || size.width <= maximum) return size;
    return {uint16_t(maximum & ~1u),
            uint16_t((uint32_t(size.height) * (maximum & ~1u) / size.width) & ~1u)};
}
inline StreamSize stream_size(uint16_t iw, uint16_t ih, uint16_t mw, uint16_t mh,
                              bool portrait_preset = true) {
    uint32_t w = iw, h = ih;
    if (!w || !h) return {0, 0};
    if (((iw == 720 && ih == 1280) || (iw == 1080 && ih == 1920) ||
         (iw == 1088 && ih == 1920) || (iw == 1440 && ih == 2560)) && mw && mh) {
        // Stream presets are expressed in landscape coordinates. Keep the
        // qualified full portrait at FHD or larger; smaller presets fit it
        // without MMF silently widening/cropping an unaligned VPSS channel.
        if (portrait_preset && iw == 1088 && ih == 1920 && mw >= 1920 && mh >= 1080) return {iw, ih};
        const uint32_t capw = portrait_preset ? mh : mw, caph = portrait_preset ? mw : mh;
        w = capw;
        if (w * ih > caph * iw) w = caph * iw / ih;
        // Standard profiles preserve their exact width; legacy profiles retain
        // their existing scaled sizes. VB strides carry the memory alignment.
        const uint32_t mask = iw == 1088 ? ~63u : ~1u;
        w = (w < iw ? w : iw) & mask;
        h = w * ih / iw;
        return {uint16_t(w), uint16_t(h & ~1u)};
    }
    if (mw && mh && (w > mw || h > mh)) {
        if (uint32_t(mw) * h <= uint32_t(mh) * w) {
            h = h * mw / w; w = mw;
        } else { w = w * mh / h; h = mh; }
    }
    // NV21 chroma requires even dimensions.
    return {uint16_t(w & ~1u), uint16_t(h & ~1u)};
}
// One-axis screenshot bounds are in image coordinates. The shared stream
// presets below are in landscape coordinates for the known portrait modes.
inline StreamSize screenshot_size(uint16_t iw, uint16_t ih, uint16_t mw, uint16_t mh) {
    if ((!mw) == (!mh)) return stream_size(iw, ih, mw, mh);
    if (!mw) mw = UINT16_MAX;
    if (!mh) mh = UINT16_MAX;
    return stream_size(iw, ih, mw, mh, false);
}
// The H.264 encoder (CODA980) writes corrupted blocks at 3840x2160; H.264 runs
// up to 2560x1440, and 1080x1920 in portrait. The server uses the same limits
// (server-cpp/src/video/screen.cpp).
inline constexpr unsigned h264_max_long_side = 2560;
inline constexpr unsigned h264_max_height = 1920;
inline bool h264_output_allowed(StreamSize size) {
    const unsigned longer = size.width > size.height ? size.width : size.height;
    return longer <= h264_max_long_side && size.height <= h264_max_height;
}
}
