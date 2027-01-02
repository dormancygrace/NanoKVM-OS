#pragma once

// What the server asks about the chip it runs on. soc/<chip>/server answers: chip.hpp holds the facts, chip.cpp the
// functions below. The rest of the server never asks which chip or CPU it is on: a new difference becomes a question here.
//
// A new question has a default, what the server did before it: a chip that does the same needs no change, so a new
// chip or device leaves the files of the others alone. The questions without a default need an answer from every
// chip, "none" included; one that leaves such an answer out does not compile or link.
//
// A chip starts as a copy of soc/virtual/server.

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace nkos::video {
struct VideoPool;
}

namespace nkos::soc {

// No default constructor: leaving out an answer is a compile error.
template <class T>
struct Answer {
	T value;
	template <class V>
		requires(std::is_convertible_v<V, T> && !std::is_same_v<std::remove_cvref_t<V>, Answer>)
	constexpr Answer(V &&v) : value(std::forward<V>(v)) {}
	constexpr operator T() const { return value; }
	constexpr const T *operator->() const { return &value; }
	constexpr const T &operator*() const { return value; }
};
template <class T>
using List = Answer<std::span<const T>>;
struct Text : std::string_view {
	constexpr Text(const char *s) : std::string_view(s) {}
	constexpr const char *c_str() const { return data(); }
};

struct RateTier {
	int longSide, shortSide, fps;
};

struct Endpoints {
	Answer<int> in, out, total;
};

struct Usb {
	Endpoints endpoints;      // when the kernel does not tell
	Answer<int> max_in;       // the IN endpoints the server uses at most, whatever the kernel tells
};

struct Video {
	Answer<int> mjpeg_max_long_side, h264_max_long_side, h264_max_height;
	Text mjpeg_blocked, h264_blocked;    // what the user reads when a picture exceeds them
	List<RateTier> rate_tiers;           // the frame rate by input size; the last one, {0, 0, fps}, takes the rest
	Answer<bool> rate_follows_input;     // capture runs at the input's rate instead of rate_tiers'
	Answer<int> avc_macroblocks;         // H.264 macroblocks a second; 0: the tiers are the limit
	Answer<long long> shared_codec_pixels;  // pixels a second of one codec block for HDMI and the camera; 0: separate
	Answer<bool> mjpeg_422;              // MJPEG with 4:2:2 chroma
	Answer<bool> watermark_region_driver;  // the watermark needs the region driver loaded
	Answer<bool> receiver_stock_edid;    // the receiver keeps the stock system's EDID until a monitor is chosen
	Answer<bool> hdmi_audio;             // the receiver has a sound card
	Text hdmi_sound_card = "Lt6911UXC";  // its name in ALSA
	Answer<bool> mjpeg_changes = true;   // the IVE driver finds the changed parts of a picture, for tiled MJPEG
	Answer<bool> mjpeg_catch_up = false;  // an MJPEG read that outlasts its frame is followed by the next at once; not with mjpeg_changes
	Answer<int> idle_timeout = 0;        // minutes without viewers until the capture stops, unless set; 0: never
	// Switches the receiver's supply, for a board where the computer keeps its monitor without it; it is cut while the
	// capture is off or stopped. Device thread; false: not switched. nullptr: the receiver stays on.
	bool (*receiver_power)(bool on) = nullptr;
	// Without the receiver's supply the computer keeps its monitor only while it sends a picture. Whether it sends one
	// (asked with the supply on), and whether it still has the monitor (with the supply off).
	bool (*receiver_signal)() = nullptr;
	bool (*monitor_present)() = nullptr;
	// Switches the HDMI output, for a board that repeats its input on one and where the modes of a display there reach the
	// computer. Powers the receiver; unless the output is so already, the computer then loses the monitor for some seconds
	// and reads the modes anew. Device thread, takes those seconds; false: not switched.
	// nullptr: no such output.
	bool (*hdmi_output)(bool on) = nullptr;
};

// The recognizer of screen text and pictures.
struct Vision {
	Answer<bool> bundled;                // the models are in the image; otherwise packages bring them
	Text root, detector, screen_model;   // its directory, and models below root/models
	Answer<int> max_width, max_height, max_pixels;
	Text limit_message;
};

struct Cpu {
	List<int> frequencies;               // MHz, those the user can choose
	List<int> fallback_frequencies;      // when the kernel does not list them
	Answer<int> default_frequency;
	Answer<bool> ceiling;                // the choice is the governor's maximum
	Answer<int> restored_without_boot_flag;  // a saved choice up to this returns at boot without "apply at boot"
	List<std::string_view> drivers, thermal_zones, hwmon;
};

struct System {
	List<std::string_view> services;     // the OpenRC services that prepare the device for the server (diagnostics)
	Text boot_image;                     // the installed kernel image, with kernel.release beside it; "": none
	Text package_directory;              // where our repository has its packages: chips of one architecture differ
	List<std::string_view> packages;     // the OS packages only this chip has
	Text ssh_state_service;              // the service that must have mounted the SSH state; "": it is on the root
	Text unique_id_file;                 // differs on every device: the name of its Wi-Fi network
	Text root_carrier;                   // where the file system with the root's image is mounted; "": a partition
	Text shutdown_action;                // the inittab line standby leaves out, next to OpenRC's; "": none
	Text unidentified_board;             // whose wiring to use when board_id() cannot tell; "": none
	Answer<bool> smb_ccm = true;         // encrypted shares: offer AES-CCM alone, for an engine that does not do all of GCM
	// Why the chip came on: "power", "restart", "watchdog" or "overheat"; "" when it cannot tell.
	std::string (*boot_reason)() = [] { return std::string(); };
};

// The crypto engine behind /dev/nanokvm-hwcrypto.
struct Crypto {
	// Video and audio packets sent at once go to it from this size in all: with AES-CTR and HMAC-SHA1, with AES-GCM.
	Answer<std::size_t> srtp_bytes = std::size_t(0), srtp_gcm_bytes = std::size_t(0);
	Answer<bool> srtp_gcm = false;       // browsers are offered AES-GCM first: only where the engine makes it the cheaper
};

struct Chip {
	Usb usb;
	Video video;
	Vision vision;
	Cpu cpu;
	System system;
	Crypto crypto = {};
};

// Which board this is: its name in devices/<model>/device.yaml. "" while unknown: it is asked again.
std::string board_id();
// Whether this is the standard root file system, the only one standby can release.
bool standard_root(const std::string &source, const std::string &type);
// The video memory of this boot; none while it cannot be read.
std::optional<video::VideoPool> video_pool();
// The HDMI receiver as video/edid_profiles.hpp names it; "" when unknown.
std::string hdmi_receiver();

} // namespace nkos::soc

#include "chip.hpp"
