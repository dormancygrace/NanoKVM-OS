#pragma once

#include <cstddef>
#include <cstdint>

namespace nanokvm {
enum class CaptureOutput { Video, Jpeg420, Jpeg422 };
int pixel_format(CaptureOutput output);
int nv21_format();
int nv16_format();
void sleep_ms(unsigned milliseconds);

// Contiguous encoded bytes owned by the caller, independent of the VENC lease.
class JpegBuffer {
public:
    JpegBuffer(uint8_t *bytes, size_t length) : bytes_(bytes), length_(length) {}
    ~JpegBuffer();
    JpegBuffer(const JpegBuffer &) = delete;
    JpegBuffer &operator=(const JpegBuffer &) = delete;
    uint8_t *data() const { return bytes_; }
    size_t data_size() const { return length_; }
private:
    uint8_t *bytes_;
    size_t length_;
};

// The mapped VI lease stays live until encoding finishes or the frame is dropped.
class Nv21Frame {
public:
    Nv21Frame(uint8_t *bytes, size_t length, int width, int height, int lease)
        : bytes_(bytes), length_(length), width_(width), height_(height), lease_(lease) {}
    ~Nv21Frame();
    Nv21Frame(const Nv21Frame &) = delete;
    Nv21Frame &operator=(const Nv21Frame &) = delete;
    uint8_t *data() const { return bytes_; }
    size_t data_size() const { return length_; }
    int width() const { return width_; }
    int height() const { return height_; }
    int format() const { return nv21_format(); }
    JpegBuffer *to_jpeg(int quality);
private:
    uint8_t *bytes_;
    size_t length_;
    int width_, height_, lease_;
};

// NanoKVM owns the MMF process. Construction does not initialize any hardware.
// Callers serialize these operations and frame lifetimes with vi_mutex.
class Capture {
public:
    constexpr Capture(int width, int height) : width_(width), height_(height) {}
    Capture(const Capture &) = delete;
    Capture &operator=(const Capture &) = delete;
    int restart(int width, int height);
    int set_resolution(int width, int height, CaptureOutput output);
    CaptureOutput selected() const { return selected_; }
    int get_format() const;
    bool has_output(bool jpeg) const;
    bool jpeg_422_open() const { return has_output(true) && outputs_[1].kind == CaptureOutput::Jpeg422; }
    int output_width(bool jpeg) const;
    bool matches_output(CaptureOutput kind, int width, int height) const;
    int close_output(bool jpeg);
    // keep_jpeg: leave MJPEG's own output alone, its reader is active.
    int discard_other_pending(bool keep_jpeg = false);
    // Disabled outputs keep their channels, pools and leases.
    int set_enabled(bool enable);
    // Preserve ownership and report errors until MMF confirms teardown.
    int shutdown();
    int hmirror(int enable);
    int vflip(int enable);
    int get_channel() const;
    Nv21Frame *read(CaptureOutput kind, int width, int height);
private:
    struct Output { int channel = -1, width = 0, height = 0; CaptureOutput kind = CaptureOutput::Video; };
    Output outputs_[2]{}; // Video and colour-corrected JPEG share one MMF owner.
    int open_channel();
    int open_output(CaptureOutput kind, int width, int height);
    int width_, height_;
    int channel_ = -1;
    CaptureOutput selected_ = CaptureOutput::Video;
    int cleanup_error_ = 0;
    bool initialized_ = false, mirror_ = false, flip_ = false;
};
} // namespace nanokvm
