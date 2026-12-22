#pragma once

// The stream settings (resolution limit, frame rate, MJPEG quality, H.26x bit rate, MJPEG chroma) from
// /kvmapp/kvm, and the rules that depend on the capture: the video memory of this boot, the rate tiers of the
// encoder, which pictures H.264 can encode. As the Go server's common/screen.go, video_status.go, video_pool.go
// and h264_policy.go. Loop thread only.

#include "common/arch.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace nkos::video {

struct Screen {
	std::uint16_t width = 0, height = 0;  // the stream limit; 0x0 is the input size
	int fps = 60;
	std::uint16_t quality = 80;           // MJPEG quality 1..100
	std::uint16_t bitrate = 20000;        // H.26x kbit/s
	// Auto: the bit rate is default_bitrate and steps down while the viewers do not keep up (source.cpp). Otherwise
	// bitrate is a number someone chose, and the stream has it whoever watches.
	bool bitrate_auto = true;
	std::uint16_t mjpeg_chroma = 422;
	bool operator==(const Screen &) const = default;
};

inline constexpr int max_quality_value = 20000;
inline constexpr int default_bitrate = 20000;

const Screen &screen();
// key: "resolution", "quality" (MJPEG, 1..100), "bitrate" (kbit/s, 0 is Auto), "mjpeg_chroma" or "fps"; invalid
// values are ignored.
void set_screen(std::string_view key, int value);
// Repairs invalid values (CheckScreen).
void check_screen();

// The settings as a stream uses them: the frame rate capped by the input's and the output's rate tier. Tells
// native capture a changed rate (kvmv_set_capture_fps).
Screen capture_screen(bool avc = false);
int capture_rate_limit(int width, int height);
int hdmi_rate_limit(int fps);
int avc_rate_limit(const Screen &s, int width, int height);
// The frame rate one viewer asked for (a RustDesk client, common.ViewerRateLimit): the capture runs at no more than
// the lowest of them (10..120). fps 0 removes the viewer's limit. Loop thread.
void set_viewer_rate(const void *viewer, int fps);
// What the camera's watermark chain encodes (width x height x fps, 0 while it is closed): the capture runs at what
// the codec block has left. Loop thread.
void set_camera_pixel_rate(std::uint64_t pixels_per_second);

// The HDMI capture size, 0x0 without a signal (/run/nanokvm/width, height; read on every call).
std::pair<int, int> capture_input_size();
int read_video_value(const std::string &path);

// The ION video memory of this boot (Device Tree), and the stream sizes it lets the codecs take.
struct VideoPool {
	int mib = 0;
	bool reusable = false;
	// AX630C uses dedicated DMA pools. Only advertise Direct and WebRTC
	// after the video encoder has registered its V4L2 device.
	bool ax630c = false;
	bool mjpeg_only = false;
	bool qhd() const { return ax630c || mib >= 54; }
	bool uhd() const { return ax630c ? !mjpeg_only : mib >= 104 && (!reusable || mib >= 144); }
};
VideoPool booted_video_pool();

// Pro has separate JENC and VENC cores. Limit AVC to the UHD picture
// advertised by our Level 5.1 encoder, including its macroblock budget.
inline constexpr bool axera_codecs = std::string_view(alpine_arch) == "aarch64";
inline constexpr int mjpeg_max_long_side = axera_codecs ? 4096 : 2560;
inline constexpr int h264_max_long_side = axera_codecs ? 3840 : 2560;
inline constexpr int h264_max_height = axera_codecs ? 2160 : 1920;
inline constexpr const char *mjpeg_blocked_message = axera_codecs ?
	"MJPEG on Pro supports an HDMI input up to 4096 pixels on its long side." :
	"MJPEG is unavailable while the HDMI input is 3840x2160: use H.264 or H.265";
inline constexpr const char *h264_blocked_message = axera_codecs ?
	"H.264 on Pro supports up to 3840x2160. Choose a smaller stream resolution." :
	"H.264 takes at most 2560x1440 (1080x1920 in portrait): use H.265 or a stream resolution of 1440 or lower "
	"(1080 or lower in portrait)";
bool h264_allowed_for(int input_width, int input_height, std::uint16_t stream_height);
// Whether native capture streams an input at another size under a stream limit (0 is the input size).
bool stream_scaled(int input_width, int input_height, std::uint16_t stream_height);
// The width of a resolution limit (ResolutionMap); 0 when unknown.
std::uint16_t resolution_width(std::uint16_t height);

} // namespace nkos::video
