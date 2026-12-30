#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// The crop of an H.264 stream whose channel is opened with the size of whole macroblocks: the vendor driver writes an
// SPS without it, so the SPS is rewritten with the size of the picture.
namespace nanokvm::media::h264 {
using Bytes = std::vector<uint8_t>;

struct Bits {
    Bytes data;
    size_t pos = 0;  // next bit to read
    size_t size = 0; // bits written
    bool failed = false;
    uint32_t get(unsigned count = 1) {
        uint32_t value = 0;
        for (; count; --count, ++pos) {
            if (pos >= data.size() * 8) { failed = true; return 0; }
            value = value << 1 | (data[pos / 8] >> (7 - pos % 8) & 1);
        }
        return value;
    }
    uint32_t ue() {
        unsigned zeros = 0;
        while (!get()) if (failed || ++zeros > 16) { failed = true; return 0; }
        return (1u << zeros) - 1 + get(zeros);
    }
    void put(uint32_t value, unsigned count = 1) {
        while (count--) {
            if (size % 8 == 0) data.push_back(0);
            data[size / 8] |= (value >> count & 1) << (7 - size % 8);
            ++size;
        }
    }
    void put_ue(uint32_t value) {
        unsigned length = 1;
        while ((value + 1) >> length) ++length;
        put(0, length - 1);
        put(value + 1, length);
    }
};

struct Sps {
    size_t crop_at = 0, crop_end = 0; // bit positions of the cropping flag and of what follows the crop
    uint32_t coded_width = 0, coded_height = 0;
    uint32_t left = 0, right = 0, top = 0, bottom = 0; // in units of two pixels
};

// The SPS the encoder writes: Baseline, Main or High, 4:2:0, progressive, no scaling matrix.
inline bool read_sps(Bits &r, Sps &sps) {
    const uint32_t profile = r.get(8);
    r.get(16); // constraint flags, level
    r.ue();    // seq_parameter_set_id
    if (profile == 100) {
        if (r.ue() != 1) return false; // chroma_format_idc
        r.ue();
        r.ue();                         // bit depths
        if (r.get(2) != 0) return false; // transform bypass, scaling matrix
    } else if (profile != 66 && profile != 77) {
        return false;
    }
    r.ue(); // log2_max_frame_num_minus4
    const uint32_t order = r.ue();
    if (order == 0) r.ue(); // log2_max_pic_order_cnt_lsb_minus4
    else if (order != 2) return false;
    r.ue();                               // max_num_ref_frames
    r.get();                              // gaps_in_frame_num_value_allowed_flag
    sps.coded_width = (r.ue() + 1) * 16;  // pic_width_in_mbs_minus1
    sps.coded_height = (r.ue() + 1) * 16; // pic_height_in_map_units_minus1
    if (!r.get()) return false;           // frame_mbs_only_flag
    r.get();                              // direct_8x8_inference_flag
    sps.crop_at = r.pos;
    if (r.get()) {
        sps.left = r.ue();
        sps.right = r.ue();
        sps.top = r.ue();
        sps.bottom = r.ue();
    }
    sps.crop_end = r.pos;
    return !r.failed;
}

inline Bytes unescape(const uint8_t *data, size_t size) {
    Bytes out;
    unsigned zeros = 0;
    for (size_t i = 0; i < size; ++i) {
        if (zeros >= 2 && data[i] == 3) { zeros = 0; continue; }
        out.push_back(data[i]);
        zeros = data[i] ? 0 : zeros + 1;
    }
    return out;
}

enum class Crop { none, written, failed };

// Annex B data of an encoder pack. With an SPS before its first slice, out gets the pack with that SPS showing
// width x height (written); failed when the SPS is not one this can give that size, which ends in its last macroblocks.
inline Crop crop_picture(const uint8_t *data, size_t size, uint32_t width, uint32_t height, Bytes &out) {
    // What to crop at the end, in units of two pixels; false when the picture does not end in the last macroblock.
    auto rest = [](uint32_t coded, uint32_t start, uint32_t shown, uint32_t &crop) {
        if (shown % 2 || start * 2 + shown > coded || start * 2 + shown + 16 <= coded) return false;
        crop = coded / 2 - start - shown / 2;
        return true;
    };
    auto start_code = [&](size_t at) {
        while (at + 3 <= size && (data[at] || data[at + 1] || data[at + 2] != 1)) ++at;
        return at + 3 <= size ? at : size;
    };
    for (size_t at = start_code(0); at + 3 < size;) {
        const size_t nal = at + 3;
        const uint8_t type = data[nal] & 31;
        if (type >= 1 && type <= 5) break; // never searches the picture's data
        const size_t next = start_code(nal);
        if (type != 7) { at = next; continue; }
        size_t end = next;
        while (end > nal && data[end - 1] == 0) --end; // the rest of a four-byte start code
        Bits in{unescape(data + nal + 1, end - nal - 1)};
        Sps sps;
        if (!read_sps(in, sps) || !rest(sps.coded_width, sps.left, width, sps.right)
            || !rest(sps.coded_height, sps.top, height, sps.bottom) || in.data.empty()
            || !in.data.back()) return Crop::failed;
        size_t stop = in.data.size() * 8 - 1; // rbsp_stop_one_bit
        while (!(in.data[stop / 8] >> (7 - stop % 8) & 1)) --stop;
        if (stop <= sps.crop_end) return Crop::failed;
        Bits w;
        in.pos = 0;
        while (in.pos < sps.crop_at) w.put(in.get());
        const bool cropped = sps.left || sps.right || sps.top || sps.bottom;
        w.put(cropped);
        if (cropped) for (uint32_t side : {sps.left, sps.right, sps.top, sps.bottom}) w.put_ue(side);
        in.pos = sps.crop_end;
        while (in.pos <= stop) w.put(in.get());
        out.assign(data, data + nal + 1);
        unsigned zeros = 0;
        for (uint8_t byte : w.data) {
            if (zeros >= 2 && byte <= 3) { out.push_back(3); zeros = 0; }
            out.push_back(byte);
            zeros = byte ? 0 : zeros + 1;
        }
        out.insert(out.end(), data + end, data + size);
        return Crop::written;
    }
    return Crop::none;
}
} // namespace nanokvm::media::h264
