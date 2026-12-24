#pragma once

// The device's H.264/H.265 stream, shared by every viewer (Direct, WebRTC, RustDesk): one encoder session runs
// while anyone subscribes, at the device codec. A subscriber gets every frame from its first key frame on; when the
// session ends under it (the codec was changed, H.264 can no longer encode the picture) it is told and must
// subscribe again. As the Go server's service/stream/video_source.go; everything runs on the loop thread, so a
// frame goes from the capture slot to the viewers' queues without a hand-over.

#include "video/encoder.hpp"
#include "video/frame.hpp"

#include <chrono>
#include <optional>
#include <string>

namespace nkos::video {

struct Subscriber {
	virtual ~Subscriber() = default;
	virtual void frame(const Frame &frame) = 0;
	// The session ended; the subscription is gone.
	virtual void ended() = 0;
	// Whether it reports its viewers' lag (report_lag): Direct, RTSP and WebRTC. While any subscriber does not
	// (RustDesk), its viewers count as keeping up and the bit rate does not step down.
	virtual bool reports_lag() const { return false; }
	// Whether nobody watches it (the incident recorder). It keeps the encoder running but not its codec: a viewer that
	// needs another one gets it, and the background subscribers are told that the session ended.
	virtual bool background() const { return false; }
	// The highest H.264 profile all of its viewers decode. The stream has the lowest one among the subscribers:
	// Constrained Baseline while a viewer agreed on Baseline alone (Firefox over WebRTC offers nothing else), High
	// while every viewer agreed on High without Main, else Main. A change starts a new stream with a key frame.
	virtual StreamProfile max_h264_profile() const { return StreamProfile::main; }
	// Whether it takes the frames of an H.264 stream of this profile. A stream above max_h264_profile() is still
	// coming while the encoder changes over for a viewer that just joined: a subscriber that says no gets nothing
	// until the key frame of a stream it takes; the others go on with the stream they have.
	virtual bool takes_h264(StreamProfile stream) const { return stream <= max_h264_profile(); }
};

// The profile of the H.264 stream as its last key frame has it (the SPS), which is the encoder's old one for a
// moment after the subscribers' profile changed.
StreamProfile h264_stream_profile();

struct SubscribeError {
	std::string message;
};

// Joins the stream at codec (nullopt: the device codec, else the running one or the default). An error when the
// codec conflicts with the selected or running one ("video encoder is already in use ...") or H.264 cannot encode
// the picture.
std::optional<SubscribeError> subscribe(Subscriber *subscriber, std::optional<Codec> codec);
void unsubscribe(Subscriber *subscriber);

// The default codec of a viewer that names none.
inline constexpr Codec default_codec = Codec::h265;

// The device codec as streams use it: a selected H.264 that cannot encode the current input reads as H.265.
std::optional<Codec> effective_selected_codec();
// The codec of a running session with subscribers that watch it (not only Subscriber::background ones).
std::optional<Codec> active_codec();
// The codec the encoder runs at, whoever takes the stream.
std::optional<Codec> running_codec();
// An explicit selection (saved by the caller); a running session at another codec ends.
void select_codec(Codec codec);

// The stream over the last second: how long its pictures took in the device on average, and how many there were.
struct StreamTiming {
	std::optional<double> capture_ms;  // from the capture of a picture until the encoder has it
	std::optional<double> encode_ms;   // in the encoder
	int fps = 0, kbps = 0;
};
// nullopt while nobody watches. Loop thread.
std::optional<StreamTiming> stream_timing();
// Microseconds on the clock of Frame::timestamp; nullopt without a stream. Loop thread.
std::optional<std::int64_t> stream_clock();

// Coalesced key frame request of any viewer.
void request_keyframe();

// A viewer lost pictures because its connection (or its decoder) is slower than the stream: Direct and RTSP call
// this for each picture they drop until an IDR resumes them, WebRTC for the share of the pictures
// that matches the packets its page asked to be sent again. With the Auto bit rate, while no viewer of the H.264/H.265 stream takes it cleanly
// and one loses a good share of the pictures, the bit rate steps down (see Subscriber::reports_lag); after a calm
// while it steps back up. A bit rate chosen as a number never steps. viewer identifies one viewer. Loop thread.
void report_lag(const void *viewer, int pictures = 1);
// The bit rate the stream is held to below the setting, kbit/s; 0 when it uses the setting.
int bitrate_cap();
// When the Auto bit rate last stepped down for its viewers; the clock's epoch if it never did or the bit rate is a
// chosen number now. Loop thread.
std::chrono::steady_clock::time_point rate_lowered_at();
// One MJPEG picture went to a viewer (/run/nanokvm/mjpeg_fps). Loop thread.
void count_mjpeg_frame();

} // namespace nkos::video
