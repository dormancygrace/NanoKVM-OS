#pragma once

// A USB camera (UVC) on the port in the host role: its MJPEG pictures passed through to the viewers of
// GET /api/camera/mjpeg (one capture shared by every viewer, stopped with the last), its picture sizes and controls,
// and its microphone (an ALSA card of the same USB device, heard through video/audio). Loop thread.

#include "http/router.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace nkos::video::camera {

// The attached camera's microphone, if it has one: its ALSA card and capture PCM device numbers (sysfs only).
struct Microphone {
	std::string card, device;
};
std::optional<Microphone> microphone();

// Ends the capture and its viewers (shutdown).
void stop();

// A reader of the camera's H.264 other than the page (RTSP): the access units the page's viewers get, the camera's own
// or the watermark chain's (never the camera's picture without the watermark while one is on). Loop thread.
struct Sink {
	virtual ~Sink() = default;
	// The running capture's SPS and PPS (Annex B): when the reader joins a capture that has shown them, when it
	// resumes (resume_sink), or as soon as a waiting reader gets its first complete pair.
	virtual void parameter_sets(std::shared_ptr<const std::string> sets) = 0;
	// An access unit (Annex B) and its capture time, from a key frame on; that first one carries the SPS and PPS. After a
	// lost unit or a capture restart the next one is a key frame again.
	virtual void unit(std::shared_ptr<const std::string> unit, std::int64_t us, bool key) = 0;
	// The reader is no longer fed: the stream took another SPS or PPS (another size or profile) or the capture
	// stopped for good (no camera, MJPEG chosen, a failure). It may be added again.
	virtual void ended() = 0;
};
// Whether a reader gets H.264 now. unavailable: why not (no camera; an MJPEG capture runs with the watermark off).
// Else, with node set, no capture runs that answers: h264_refused asks the camera. key names what the stream is made
// from (the camera, the watermark chain or not, the chosen format): a session description holds for one key. Loop
// thread.
struct H264Check {
	std::string unavailable, node;
	bool chain = false;
	std::string key;
};
H264Check h264_check();
// Why the capture that would open at node (chain: through the watermark chain) gives no H.264; empty when it does. The
// choice is the capture's own: the saved codec if the camera sends it, else its first. Opens the camera: not on the
// loop thread.
std::string h264_refused(const std::string &node, bool chain);
// Adds a reader and starts the capture if none runs; the reason when it gets no H.264.
std::optional<std::string> add_sink(Sink *sink);
void remove_sink(Sink *sink);
// A key frame for a reader that waits for one: at once from the watermark chain; the camera's own H.264 cannot be
// asked for one and sends one every GOP.
void request_key();
// The reader starts again (another of its clients takes the stream): it gets the running capture's SPS and PPS once
// more, then units from the next key frame, which carries them as the first one did.
void resume_sink(Sink *sink);

// One picture of the camera, as its viewers see it: the camera's own JPEG, or with the watermark on a JPEG of the
// chain's picture (mirrored, watermarked) at quality 20..99. Opens the capture if none runs (waiting about a second
// for the exposure) and stops it a little after. done gets the picture, or why there is none: no camera, the camera
// sending its own H.264 with the watermark off, no picture by deadline. given_up: set by a caller that left; a
// request that reaches this thread after that, or after deadline, starts no camera (done is not called for one that
// left). Returns the request's number for cancel_snapshot, 0 when there is nothing to cancel. A cancelled request
// never calls done, and a camera that was started for it alone stops without taking a picture. Loop thread.
struct Picture {
	std::string jpeg;
	int width = 0, height = 0;
	bool mirrored = false;
};
std::uint64_t snapshot(int quality, std::chrono::steady_clock::time_point deadline,
                       std::shared_ptr<const std::atomic<bool>> given_up, std::function<void(Picture, std::string)> done);
void cancel_snapshot(std::uint64_t id);

// Holds the camera closed for a USB gadget or role change: returns once no capture is open, opening or closing,
// and none opens until the returned function is called. Not on the loop thread.
std::function<void()> hold();

// GET /api/camera, /api/camera/details, /api/camera/mjpeg; PUT /api/camera/format, /control, /mic.
void add_routes(http::Router &router);

} // namespace nkos::video::camera
