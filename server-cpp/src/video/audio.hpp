#pragma once

// USB audio, as the Go server's service/stream/audio: the computer's sound through the gadget's UAC1 function,
// captured and Opus-encoded (20 ms stereo packets at 48 kHz) by /kvmapp/system/bin/usb-audio-capture, shared by
// every listener (WebRTC peers' audio tracks and GET /api/stream/audio, a WebRTC connection of its own); and the same
// for a USB camera's microphone (GET /api/camera/audio). Loop thread.

#include "http/router.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace nkos::video::audio {

inline constexpr int sample_rate = 48000;
inline constexpr int channels = 2;
inline constexpr std::chrono::milliseconds frame_duration{20};
inline constexpr const char *opus_fmtp = "minptime=10;useinbandfec=1;stereo=1;sprop-stereo=1;maxaveragebitrate=192000";

struct Packet {
	std::shared_ptr<const std::string> data;
	std::uint64_t index = 0;
	std::chrono::steady_clock::time_point at;
};

// What is heard: the computer's sound through the gadget, or the microphone of a USB camera in the host role (the
// helper's --mic mode, the camera's own volume controls). Each has its own shared capture.
enum class Input { gadget, camera, hdmi };

// The gadget has the audio function (it is never added here).
bool enabled();
// HDMI audio: the receiver's capture card exists (the Pro), and the setting allows listening to it.
bool hdmi_present();
bool hdmi_allowed();
bool hdmi_enabled();
// The sample rate of the audio the HDMI source sends, as the receiver reports it; nullopt while it sends none.
std::optional<int> hdmi_source_rate();
// Saves the setting; turning it off ends the capture and its listeners. An error text when it could not be saved.
std::string set_hdmi(bool on);

// A listener of a shared capture; packets come on the loop thread. ended runs when the capture stops for good (a
// USB rebind, audio disabled, the camera unplugged). Destroying the listener leaves.
class Listener {
public:
	explicit Listener(Input from = Input::gadget) : input(from) {}
	virtual ~Listener();
	std::function<void(const Packet &)> packet;
	std::function<void()> ended;
	const Input input;
};
// nullptr with error set: audio disabled, no camera microphone, too many listeners, a capture restarting.
std::unique_ptr<Listener> listen(std::string &error, Input input = Input::gadget);

// The browser listener slots (8), shared by peers' audio tracks and the standalone connection.
bool acquire_session();
void release_session();

// The RTP clock skip for a pause: elapsed since the previous packet, minus the frames it covers (dropped + 1);
// shorter gaps are capture jitter.
std::chrono::nanoseconds pause_gap(std::chrono::nanoseconds elapsed, std::uint64_t dropped);

// Releases ALSA before a USB rebind (any change of the gadget's functions) or a role change: both captures end.
void stop();

// Releases the gadget's ALSA for a rebind that keeps the audio function (a new drive type): the listeners stay and
// get the capture again after resume(); no helper starts in between.
void pause();
void resume();

// GET /api/stream/audio (the gadget), /api/stream/hdmi-audio and /api/camera/audio (the camera's microphone);
// POST /api/vm/hdmi-audio/{enable,disable}.
void add_routes(http::Router &router);

} // namespace nkos::video::audio
