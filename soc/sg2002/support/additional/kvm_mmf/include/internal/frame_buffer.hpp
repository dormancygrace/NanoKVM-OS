#pragma once
#include "cvi_buffer.h"
#include "cvi_sys.h"
#include "cvi_vb.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <sys/mman.h>

namespace nanokvm::media {
// Only frames created here may be released here. One VB allocation has one
// mapping, irrespective of the number of planes or gaps between planes.
struct OwnedFrame {
    VIDEO_FRAME_INFO_S info;
    VB_BLK block;
    void *mapping;
    CVI_U32 mapping_length;
};
static_assert(offsetof(OwnedFrame, info) == 0);
inline CVI_S32 release(VIDEO_FRAME_INFO_S *frame) {
    if (!frame) return CVI_SUCCESS;
    auto *owned = reinterpret_cast<OwnedFrame *>(frame);
    CVI_S32 result = CVI_SUCCESS;
    if (owned->mapping) result = CVI_SYS_Munmap(owned->mapping, owned->mapping_length);
    const CVI_S32 released = CVI_VB_ReleaseBlock(owned->block);
    free(owned);
    return result != CVI_SUCCESS ? result : released;
}
inline VIDEO_FRAME_INFO_S *allocate(VB_POOL pool, SIZE_S size, PIXEL_FORMAT_E format,
                                    const VB_CAL_CONFIG_S &layout) {
    if (!size.u32Width || !size.u32Height || !layout.u32VBSize || !layout.plane_num
        || layout.plane_num > 3 || !layout.u16AddrAlign) return nullptr;
    auto *owned = static_cast<OwnedFrame *>(calloc(1, sizeof(OwnedFrame)));
    if (!owned) return nullptr;
    owned->block = CVI_VB_GetBlock(pool, layout.u32VBSize);
    if (owned->block == VB_INVALID_HANDLE) { free(owned); return nullptr; }
    const CVI_U64 physical = CVI_VB_Handle2PhysAddr(owned->block);
    auto &frame = owned->info.stVFrame;
    owned->info.u32PoolId = CVI_VB_Handle2PoolId(owned->block);
    if (!physical || physical > UINT64_MAX - layout.u32VBSize
        || owned->info.u32PoolId == VB_INVALID_POOLID) { release(&owned->info); return nullptr; }
    frame.enCompressMode = COMPRESS_MODE_NONE;
    frame.enPixelFormat = format;
    frame.enVideoFormat = VIDEO_FORMAT_LINEAR;
    frame.enColorGamut = COLOR_GAMUT_BT709;
    frame.enDynamicRange = DYNAMIC_RANGE_SDR8;
    frame.u32Width = size.u32Width;
    frame.u32Height = size.u32Height;
    CVI_U64 end = physical;
    for (unsigned i = 0; i < layout.plane_num; ++i) {
        const CVI_U64 gap = i == 0 ? 0 : (layout.u16AddrAlign - end % layout.u16AddrAlign) % layout.u16AddrAlign;
        const CVI_U64 offset = end - physical + gap;
        const CVI_U32 length = i == 0 ? layout.u32MainYSize : layout.u32MainCSize;
        if (!length || offset > layout.u32VBSize || length > layout.u32VBSize - offset) {
            release(&owned->info); return nullptr;
        }
        frame.u64PhyAddr[i] = physical + offset;
        frame.u32Length[i] = length;
        frame.u32Stride[i] = i == 0 ? layout.u32MainStride : layout.u32CStride;
        end = frame.u64PhyAddr[i] + length;
    }
    void *mapping = CVI_SYS_MmapCache(physical, layout.u32VBSize);
    if (!mapping || mapping == MAP_FAILED) { release(&owned->info); return nullptr; }
    owned->mapping = mapping;
    owned->mapping_length = layout.u32VBSize;
    for (unsigned i = 0; i < layout.plane_num; ++i)
        frame.pu8VirAddr[i] = static_cast<CVI_U8 *>(mapping) + (frame.u64PhyAddr[i] - physical);
    // Do not expose old VB contents through row padding to the hardware.
    memset(mapping, 0, layout.u32VBSize);
    return &owned->info;
}
// The rows or columns the encoder reads for a picture of this height or width: H.264 codes 16 at a time, H.265 8.
// What is in those after the picture is coded and then cropped by the decoder, but a browser that scales the chroma up
// in hardware blends their colour into the last visible row and column. So they repeat it.
inline uint32_t coded_size(bool h264, uint32_t size) {
    const uint32_t block = h264 ? 16 : 8;
    return (size + block - 1) / block * block;
}
// Uncached mappings of the capture blocks, kept from frame to frame: making one costs several milliseconds for a whole
// picture. It is a view of physical memory, so it stays right for as long as it is kept; forget() before a pool goes.
class BlockMappings {
    struct Mapping { CVI_U64 physical; CVI_U32 bytes; void *data; };
    std::array<Mapping, 16> kept{};  // more than the blocks two outputs and the VI have between them
    size_t oldest = 0;
public:
    std::mutex guard;  // held while a mapping is used
    uint8_t *map(CVI_U64 physical, CVI_U32 bytes) {
        for (const auto &one : kept)
            if (one.data && one.physical == physical && one.bytes == bytes) return static_cast<uint8_t *>(one.data);
        auto &slot = kept[oldest];
        if (slot.data) CVI_SYS_Munmap(slot.data, slot.bytes);
        slot = {physical, bytes, CVI_SYS_Mmap(physical, bytes)};
        if (slot.data) oldest = (oldest + 1) % kept.size();
        return static_cast<uint8_t *>(slot.data);
    }
    void forget() {
        const std::lock_guard<std::mutex> held(guard);
        for (auto &one : kept) {
            if (one.data) CVI_SYS_Munmap(one.data, one.bytes);
            one = {};
        }
        oldest = 0;
    }
};
// A word from each of eight rows. None is used before the last is asked for, so the reads overlap where /dev/mem maps
// RAM weakly ordered; on its own to leave the compiler registers for that.
[[gnu::noinline]] inline void read_eight(const volatile uint64_t *at, size_t step, std::array<uint64_t, 8> &out) {
    const uint64_t a = at[0], b = at[step], c = at[2 * step], d = at[3 * step];
    const uint64_t e = at[4 * step], f = at[5 * step], g = at[6 * step], h = at[7 * step];
    out = {a, b, c, d, e, f, g, h};
}
// Repeats the last column of a leased capture frame up to coded columns, in the padding of its rows. Luma only when
// the picture ends inside an 8x8 transform block, whose visible part the step would disturb. The mapping is uncached
// (every access is slow, so whole words): cache maintenance would go over the whole plane.
inline CVI_S32 repeat_last_column(BlockMappings &mappings, const VIDEO_FRAME_S &frame, uint32_t coded,
                                  uint64_t block_bytes) {
    if (coded <= frame.u32Width) return CVI_SUCCESS;
    const bool packed = frame.enPixelFormat == PIXEL_FORMAT_UYVY;
    if ((!packed && frame.enPixelFormat != PIXEL_FORMAT_NV21) || !frame.u32Width || frame.u32Width % 2)
        return CVI_FAILURE;
    const uint32_t from = frame.u32Width << packed, to = coded << packed; // bytes in a row
    const unsigned last_plane = packed ? 0 : 1;
    const uint64_t start = frame.u64PhyAddr[0];
    const uint64_t span = frame.u64PhyAddr[last_plane] - start
        + static_cast<uint64_t>(frame.u32Stride[last_plane]) * (frame.u32Height >> last_plane);
    if (!span || frame.u64PhyAddr[last_plane] < start || span > block_bytes || span > UINT32_MAX) return CVI_FAILURE;
    const std::lock_guard<std::mutex> held(mappings.guard);
    uint8_t *block = nullptr;
    for (unsigned plane = packed || frame.u32Width % 8 ? 0 : 1; plane <= last_plane; ++plane) {
        const uint32_t stride = frame.u32Stride[plane], rows = plane ? frame.u32Height / 2 : frame.u32Height;
        const uint64_t offset = frame.u64PhyAddr[plane] - start;
        if (stride % 8 || to % 8 || to > stride || (start + offset) % 8
            || offset + static_cast<uint64_t>(stride) * rows > span) return CVI_FAILURE;
        if (!block) block = mappings.map(start, static_cast<uint32_t>(span));
        if (!block) return CVI_FAILURE;
        // What repeats: a UYVY pair, a VU pair or a luma pixel, spread over a word.
        const uint32_t unit = packed ? 4 : plane ? 2 : 1;
        const uint64_t mask = (uint64_t{1} << unit * 8) - 1, spread = ~uint64_t{0} / mask;
        const uint32_t step = stride / 8;
        auto *line = reinterpret_cast<volatile uint64_t *>(block + offset);
        std::array<uint64_t, 8> edges;
        for (uint32_t row = 0; row < rows; ++row, line += step) {
            if (row % 8 == 0 && rows - row >= 8) read_eight(line + (from - 1) / 8, step, edges);
            const uint64_t last = rows - row / 8 * 8 >= 8 ? edges[row % 8] : line[(from - 1) / 8];
            const uint64_t fill = (last >> (from - unit) % 8 * 8 & mask) * spread;
            if (from % 8) {
                const uint64_t shown = (uint64_t{1} << from % 8 * 8) - 1;
                line[from / 8] = (last & shown) | (fill & ~shown);
            }
            for (uint32_t at = (from + 7) / 8; at < to / 8; ++at) line[at] = fill;
        }
    }
    __sync_synchronize();
    return CVI_SUCCESS;
}
// Repeats the last row of a leased capture frame up to coded rows, inside its block of block_bytes. NV21 has its
// chroma plane right after the luma rows, so only the chroma can go on, and it is the chroma that shows; for luma the
// encoder reads the first chroma rows there.
inline CVI_S32 repeat_last_row(const VIDEO_FRAME_S &frame, uint32_t coded, uint64_t block_bytes) {
    if (coded <= frame.u32Height) return CVI_SUCCESS;
    const bool packed = frame.enPixelFormat == PIXEL_FORMAT_UYVY;
    if ((!packed && frame.enPixelFormat != PIXEL_FORMAT_NV21) || frame.u32Height < 2) return CVI_FAILURE;
    const unsigned plane = packed ? 0 : 1, shift = packed ? 0 : 1;
    const uint32_t stride = frame.u32Stride[plane], rows = frame.u32Height >> shift, wanted = coded >> shift;
    const uint64_t last = frame.u64PhyAddr[plane] + static_cast<uint64_t>(stride) * (rows - 1);
    const uint32_t bytes = stride * (wanted - rows + 1);
    if (!stride || frame.u64PhyAddr[plane] < frame.u64PhyAddr[0]
        || last + bytes - frame.u64PhyAddr[0] > block_bytes) return CVI_FAILURE;
    // CVI_SYS_MmapCache invalidates the newly mapped range.
    auto *mapping = static_cast<uint8_t *>(CVI_SYS_MmapCache(last, bytes));
    if (!mapping) return CVI_FAILURE;
    for (uint32_t row = 1; row <= wanted - rows; ++row) memcpy(mapping + row * stride, mapping, stride);
    const CVI_S32 flushed = CVI_SYS_IonFlushCache(last, mapping, bytes);
    const CVI_S32 unmapped = CVI_SYS_Munmap(mapping, bytes);
    return flushed != CVI_SUCCESS ? flushed : unmapped;
}
struct Plane {
    const uint8_t *data;
    size_t length;
    uint32_t stride;
};
struct View {
    uint32_t width, height;
    PIXEL_FORMAT_E format;
    Plane planes[2];
};
inline bool valid_plane(const Plane &plane, size_t row_bytes, size_t rows) {
    return plane.data && rows && plane.stride >= row_bytes
        && (rows - 1) <= SIZE_MAX / plane.stride
        && (rows - 1) * plane.stride <= plane.length
        && row_bytes <= plane.length - (rows - 1) * plane.stride;
}
inline CVI_S32 copy_and_flush(VIDEO_FRAME_INFO_S *destination, const View &source) {
    if (!destination || !source.width || !source.height) return CVI_FAILURE;
    auto &frame = destination->stVFrame;
    if (frame.u32Width != source.width || frame.u32Height != source.height) return CVI_FAILURE;
    if (source.format != PIXEL_FORMAT_NV21 || frame.enPixelFormat != PIXEL_FORMAT_NV21
        || source.width % 2 || source.height % 2) return CVI_FAILURE;
    const unsigned planes = 2;
    const size_t row_bytes = source.width, coded_bytes = std::min<size_t>((row_bytes + 15) / 16 * 16, frame.u32Stride[0]);
    // Validate all planes before writing any destination data or flushing.
    for (unsigned i = 0; i < planes; ++i) {
        const size_t rows = i == 0 ? source.height : source.height / 2;
        const Plane dst{frame.pu8VirAddr[i], frame.u32Length[i], frame.u32Stride[i]};
        if (!frame.u64PhyAddr[i] || !valid_plane(dst, row_bytes, rows)
            || !valid_plane(source.planes[i], row_bytes, rows)) return CVI_FAILURE;
    }
    for (unsigned i = 0; i < planes; ++i) {
        const size_t rows = i == 0 ? source.height : source.height / 2;
        for (size_t row = 0; row < rows; ++row) {
            auto *line = frame.pu8VirAddr[i] + row * frame.u32Stride[i];
            memcpy(line, source.planes[i].data + row * source.planes[i].stride, row_bytes);
            // The columns and rows the encoder reads after the picture (coded_size) repeat its last.
            for (size_t at = row_bytes; at < coded_bytes; ++at) line[at] = line[at - 1 - i];
        }
        for (size_t row = rows; (row + 1) * frame.u32Stride[i] <= frame.u32Length[i]; ++row)
            memcpy(frame.pu8VirAddr[i] + row * frame.u32Stride[i],
                   frame.pu8VirAddr[i] + (rows - 1) * frame.u32Stride[i], coded_bytes);
    }
    // Every CPU-written plane must reach memory before VENC/VPSS can read it.
    for (unsigned i = 0; i < planes; ++i) {
        const CVI_S32 result = CVI_SYS_IonFlushCache(frame.u64PhyAddr[i], frame.pu8VirAddr[i], frame.u32Length[i]);
        if (result != CVI_SUCCESS) return result;
    }
    return CVI_SUCCESS;
}
inline CVI_S32 copy_packed_and_flush(VIDEO_FRAME_INFO_S *destination, const uint8_t *data,
                                    int width, int height, PIXEL_FORMAT_E format) {
    if (!data || width <= 0 || height <= 0 || width > UINT16_MAX || height > UINT16_MAX) return CVI_FAILURE;
    // Packed NV21: the VU plane follows the Y plane, both one width per row.
    const uint32_t stride = static_cast<uint32_t>(width);
    const size_t y_length = static_cast<size_t>(stride) * height;
    const View source{stride, static_cast<uint32_t>(height), format,
                      {{data, y_length, stride}, {data + y_length, y_length / 2, stride}}};
    return copy_and_flush(destination, source);
}
inline CVI_S32 copy_mapped_nv21_and_flush(VIDEO_FRAME_INFO_S *destination,
                                          const VIDEO_FRAME_INFO_S *input, const uint8_t *mapping) {
    if (!input || !mapping) return CVI_FAILURE;
    const auto &frame = input->stVFrame;
    if (frame.enPixelFormat != PIXEL_FORMAT_NV21 || frame.u32Length[2]
        || frame.u64PhyAddr[1] < frame.u64PhyAddr[0]) return CVI_FAILURE;
    // Existing MMF VI mappings span the sum of the plane lengths. A physical
    // gap outside that mapping cannot be safely copied by this interface.
    const uint64_t offset = frame.u64PhyAddr[1] - frame.u64PhyAddr[0];
    const uint64_t mapped_size = static_cast<uint64_t>(frame.u32Length[0]) + frame.u32Length[1];
    if (offset < frame.u32Length[0] || offset > mapped_size || frame.u32Length[1] > mapped_size - offset)
        return CVI_FAILURE;
    View source{frame.u32Width, frame.u32Height, frame.enPixelFormat,
                {{mapping, frame.u32Length[0], frame.u32Stride[0]},
                 {mapping + offset, frame.u32Length[1], frame.u32Stride[1]}}};
    return copy_and_flush(destination, source);
}
} // namespace nanokvm::media
