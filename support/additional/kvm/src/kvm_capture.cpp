#include "kvm_capture.hpp"
#include "kvm_mmf.hpp"
#include "internal/capture_rate.hpp"
#include "linux/cvi_comm_video.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <time.h>

namespace nanokvm {
int nv21_format() { return PIXEL_FORMAT_NV21; }
int nv16_format() { return PIXEL_FORMAT_NV16; }
int pixel_format(CaptureOutput kind) { return kind == CaptureOutput::Jpeg422 ? nv16_format() : nv21_format(); }
int Capture::get_format() const { return pixel_format(selected_); }
void sleep_ms(unsigned milliseconds) {
    timespec remaining{static_cast<time_t>(milliseconds / 1000),
                       static_cast<long>(milliseconds % 1000) * 1000000L};
    while (nanosleep(&remaining, &remaining) != 0 && errno == EINTR) {}
}
JpegBuffer::~JpegBuffer() { free(bytes_); }
Nv21Frame::~Nv21Frame() {
    if (lease_ >= 0) mmf_vi_frame_release(lease_);
    else free(bytes_);
}
JpegBuffer *Nv21Frame::to_jpeg(int quality) {
    int result = lease_ >= 0
        ? mmf_enc_jpg_push_vi_with_quality(0, lease_, quality)
        : mmf_enc_jpg_push_with_quality(0, bytes_, width_, height_, nv21_format(), quality);
    if (result != 0) {
        mmf_enc_jpg_deinit(0);
        return nullptr;
    }
    uint8_t *encoded = nullptr;
    int length = 0;
    if (mmf_enc_jpg_pop(0, &encoded, &length) != 0 || !encoded || length <= 0) {
        mmf_enc_jpg_deinit(0);
        return nullptr;
    }
    auto *copy = static_cast<uint8_t *>(malloc(static_cast<size_t>(length)));
    if (copy) memcpy(copy, encoded, static_cast<size_t>(length));
    if (mmf_enc_jpg_free(0) != 0) {
        free(copy);
        mmf_enc_jpg_deinit(0);
        return nullptr;
    }
    if (!copy) return nullptr;
    auto *jpeg = new (std::nothrow) JpegBuffer(copy, static_cast<size_t>(length));
    if (!jpeg) free(copy);
    return jpeg;
}
static bool valid_size(int width, int height) {
    // NV21 requires complete chroma pairs. Keep the application/driver bounds
    // separate; this is the storage representation bound, not a hardware limit.
    return width > 0 && height > 0 && width <= UINT16_MAX && height <= UINT16_MAX
        && width % 2 == 0 && height % 2 == 0;
}
int Capture::get_channel() const {
    return channel_ >= 0 && mmf_vi_chn_is_open(channel_) ? channel_ : -1;
}
int Capture::set_enabled(bool enable) {
    int result = 0;
    for (const auto &output : outputs_) {
        if (output.channel < 0 || !mmf_vi_chn_is_open(output.channel)) continue;
        const int status = mmf_vi_chn_set_enabled(output.channel, enable ? 1 : 0);
        if (status != 0 && result == 0) result = status;
    }
    return result;
}
bool Capture::has_output(bool jpeg) const {
    const auto &output = outputs_[jpeg];
    return output.channel >= 0 && mmf_vi_chn_is_open(output.channel);
}
int Capture::output_width(bool jpeg) const {
    return has_output(jpeg) ? outputs_[jpeg].width : 0;
}
bool Capture::matches_output(CaptureOutput kind, int width, int height) const {
    const bool jpeg = kind != CaptureOutput::Video;
    const auto &output = outputs_[jpeg];
    return has_output(jpeg) && output.kind == kind && output.width == width && output.height == height;
}
int Capture::close_output(bool jpeg) {
    auto &output = outputs_[jpeg];
    if (output.channel < 0) return 0;
    const int result = mmf_del_vi_channel(output.channel);
    if (result) { cleanup_error_ = result; return result; }
    if (channel_ == output.channel) channel_ = -1;
    output = Output{};
    return 0;
}
int Capture::discard_other_pending(bool keep_jpeg) {
    for (const auto &output : outputs_) {
        // An active MJPEG reader takes its next frame soon; dropping it on
        // every video read made each JPEG read wait for a new one.
        if (keep_jpeg && &output == &outputs_[1]) continue;
        if (output.channel >= 0 && output.channel != channel_) {
            const int result = mmf_vi_drop_pending(output.channel);
            // A leased output has a consumer mid-frame: wide video pre-submits
            // its next frame to the encoder between reads
            // (submit_next_video_frame). Skip it instead of failing the read;
            // that failure made every MJPEG read return IMG_VENC_ERROR while a
            // 2560x1440 video stream ran. The skip alone is not enough: the
            // leased output may have only two buffers (see open_output: three
            // only when fast and the output is up to 1920x1088 or the video
            // pool is 96 MiB or more), and VPSS fails the whole group when one
            // output has no free buffer. kvmv_read_img therefore also stops
            // pre-submitting while a JPEG reader is active.
            if (result == MMF_VI_OUTPUT_LEASED) continue;
            if (result) return result;
        }
    }
    return 0;
}
static unsigned video_pool_mib() {
    static int mib = -1;
    if (mib < 0) {
        uint8_t size[4] = {};
        FILE *file = fopen("/proc/device-tree/reserved-memory/ion/size", "rb");
        const size_t count = file ? fread(size, 1, sizeof(size), file) : 0;
        if (file) fclose(file);
        mib = count == sizeof(size)
            ? (int)((((uint32_t)size[0] << 24) | ((uint32_t)size[1] << 16)
                | ((uint32_t)size[2] << 8) | size[3]) >> 20) : 0;
    }
    return (unsigned)mib;
}

int Capture::open_output(CaptureOutput kind, int width, int height) {
    const int index = kind != CaptureOutput::Video;
    // Only physical channel 1 produces real pixels beyond 1920 on this SoC.
    // Rehome a narrow peer if it occupies the wide-capable scaler.
    if (width > 1920 && mmf_vi_chn_is_open(1)) {
        const int peer = 1 - index;
        auto previous = outputs_[peer];
        if (previous.channel != 1 || previous.width > 1920) return -1;
        const int closed = close_output(peer);
        if (closed) return closed;
        const int moved = open_output(previous.kind, previous.width, previous.height);
        if (moved) return moved;
    }
    const int ch = width > 1920 ? 1 : mmf_get_vi_unused_channel();
    if (ch < 0 || mmf_vi_chn_is_open(ch)) return -1;
    mmf_set_vi_hmirror(ch, mirror_);
    mmf_set_vi_vflip(ch, flip_);
    // When the encoder holds one buffer for about a whole frame period, VPSS
    // needs a third one or it drops input frames (3840x2160: 25 of 30 fps).
    // QHD keeps two buffers in its 54 MiB pool, where a third does not fit.
    const bool fast = (long)width * height * capture_rate_limit(width, height) > fast_pixel_rate;
    const bool room = width * height <= 1920 * 1088 || video_pool_mib() >= 96;
    const int buffers = fast && room ? 3 : 2;
    const auto open = index ? mmf_add_jpeg_channel_configured : mmf_add_vi_channel_configured;
    if (open(ch, width, height, pixel_format(kind), buffers, 1)) return -1;
    outputs_[index] = {ch, width, height, kind};
    return 0;
}
int Capture::open_channel() {
    const int index = selected_ != CaptureOutput::Video;
    const int result = open_output(selected_, width_, height_);
    channel_ = result ? -1 : outputs_[index].channel;
    return result;
}
int Capture::shutdown() {
    if (initialized_) {
        // Close encoders before their producer, including extra JPEG MMF refs.
        const int result = mmf_try_deinit(true);
        if (result != 0) {
            cleanup_error_ = result;
            return result;
        }
        initialized_ = false;
    }
    channel_ = -1;
    for (auto &output : outputs_) output = Output{};
    cleanup_error_ = 0;
    return 0;
}
int Capture::restart(int width, int height) {
    if (!valid_size(width, height)) return -1;
    const int stopped = shutdown();
    if (stopped != 0) return stopped;
    width_ = width;
    height_ = height;
    // Even a failed initialization can leave MMF resources to clean up.
    // Keep that ownership if teardown fails, so restart must finish it first.
    initialized_ = true;
    const int initialized = mmf_init();
    if (initialized != 0) {
        shutdown();
        return initialized;
    }
    if (mmf_vi_init() != 0 || open_channel() != 0) {
        shutdown();
        return -1;
    }
    return 0;
}
int Capture::set_resolution(int width, int height, CaptureOutput selected) {
    if (!valid_size(width, height)) return -1;
    if (!initialized_ || cleanup_error_ != 0) {
        // Complete failed teardown before changing the producer's format.
        const int stopped = shutdown();
        if (stopped != 0) return stopped;
        selected_ = selected;
        return restart(width, height);
    }
    const int index = selected != CaptureOutput::Video;
    auto &output = outputs_[index];
    if (output.channel >= 0 && (output.kind != selected || output.width != width || output.height != height)) {
        const int result = close_output(index);
        if (result) return result;
    }
    width_ = width;
    height_ = height;
    selected_ = selected;
    if (output.channel < 0 && open_channel() != 0) return -1;
    channel_ = output.channel;
    return 0;
}
int Capture::hmirror(int enable) {
    if (enable < 0) return mirror_;
    if (cleanup_error_ != 0) return cleanup_error_;
    if (mirror_ == (enable != 0)) return 0;
    mirror_ = enable != 0;
    for (const auto &output : outputs_) {
        if (output.channel < 0) continue;
        mmf_set_vi_hmirror(output.channel, mirror_);
        const int result = mmf_reset_vi_channel(output.channel, output.width, output.height,
                                               pixel_format(output.kind));
        if (result) { cleanup_error_ = result; return result; }
    }
    return 0;
}
int Capture::vflip(int enable) {
    if (enable < 0) return flip_;
    if (cleanup_error_ != 0) return cleanup_error_;
    if (flip_ == (enable != 0)) return 0;
    flip_ = enable != 0;
    for (const auto &output : outputs_) {
        if (output.channel < 0) continue;
        mmf_set_vi_vflip(output.channel, flip_);
        const int result = mmf_reset_vi_channel(output.channel, output.width, output.height,
                                               pixel_format(output.kind));
        if (result) { cleanup_error_ = result; return result; }
    }
    return 0;
}
Nv21Frame *Capture::read(CaptureOutput kind, int width, int height) {
    // A video read can select its channel while the JPEG reader waits for a frame.
    if (cleanup_error_ != 0 || pixel_format(kind) != nv21_format() || !matches_output(kind, width, height)) return nullptr;
    const int channel = outputs_[kind != CaptureOutput::Video].channel;
    mmf_nv21_view_t view{};
    if (mmf_vi_frame_pop_nv21(channel, &view) != 0) return nullptr;
    const size_t rows = static_cast<size_t>(height) * 3 / 2;
    if (!view.data || view.width < static_cast<unsigned>(width)
        || view.height != static_cast<unsigned>(height)
        || view.y_stride < static_cast<unsigned>(width) || view.vu_stride < static_cast<unsigned>(width)
        || static_cast<uint64_t>(view.y_stride) * height > view.vu_offset
        || static_cast<uint64_t>(view.vu_offset) + static_cast<uint64_t>(view.vu_stride) * (height / 2) > view.length) {
        mmf_vi_frame_release(channel);
        return nullptr;
    }
    const size_t packed_size = static_cast<size_t>(width) * rows;
    if (view.width == static_cast<unsigned>(width) && view.y_stride == view.width
        && view.vu_stride == view.width && view.vu_offset == view.width * view.height) {
        auto *frame = new (std::nothrow) Nv21Frame(view.data, packed_size,
                                                width, height, channel);
        if (!frame) mmf_vi_frame_release(channel);
        else mmf_vi_frame_free(channel); // Make the lease available to VENC.
        return frame;
    }
    // VB rows may have padding independently of active image width. Pack
    // visible pixels for the copied fallback, including every chroma row.
    auto *copy = static_cast<uint8_t *>(malloc(packed_size));
    if (copy) {
        for (int row = 0; row < height; ++row)
            memcpy(copy + static_cast<size_t>(row) * width, view.data + static_cast<size_t>(row) * view.y_stride, width);
        for (int row = 0; row < height / 2; ++row)
            memcpy(copy + static_cast<size_t>(height + row) * width,
                   view.data + view.vu_offset + static_cast<size_t>(row) * view.vu_stride, width);
    }
    mmf_vi_frame_release(channel);
    if (!copy) return nullptr;
    auto *frame = new (std::nothrow) Nv21Frame(copy, packed_size, width, height, -1);
    if (!frame) free(copy);
    return frame;
}
} // namespace nanokvm
