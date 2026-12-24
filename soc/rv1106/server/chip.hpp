#pragma once

// The RV1106's answers to server-cpp/src/device/soc.hpp.

#include "device/soc.hpp"

namespace nkos::soc {

// The TC358743 takes up to 1920x1200 at 60 Hz.
inline constexpr RateTier rate_tiers[] = {{0, 0, 60}};
// The operating points of the kernel's device tree (rv1106.dtsi).
inline constexpr int frequencies[] = {408, 600, 816, 1104};
inline constexpr std::string_view cpufreq_drivers[] = {"cpufreq-dt"};
inline constexpr std::string_view thermal_zones[] = {"soc-thermal"};

inline constexpr Chip chip{
	.usb = {.endpoints = {.in = 7, .out = 7, .total = 14}, .max_in = 30},
	// The VEPU540C takes larger pictures than the receiver gives.
	.video = {
		.mjpeg_max_long_side = 1920,
		.h264_max_long_side = 1920,
		.h264_max_height = 1920,
		.mjpeg_blocked = "MJPEG supports an HDMI input up to 1920x1200.",
		.h264_blocked = "H.264 supports an HDMI input up to 1920x1200.",
		.rate_tiers = rate_tiers,
		.rate_follows_input = false,
		.avc_macroblocks = 0,
		// The USB port is a device port only: there is no camera.
		.shared_codec_pixels = 0,
		.mjpeg_422 = false,
		// The encoder draws the watermark.
		.watermark_region_driver = false,
		// The image's default profile until a monitor is chosen (nkos-video).
		.receiver_stock_edid = true,
		.hdmi_audio = true,
		.hdmi_sound_card = "TC358743",
	},
	// No recognizer uses the NPU yet.
	.vision = {
		.bundled = false,
		.root = "/usr/lib/nanokvm-vision",
		.detector = "",
		.screen_model = "",
		.max_width = 1920,
		.max_height = 1920,
		.max_pixels = 1920 * 1200,
		.limit_message = "text recognition works up to 1920x1200",
	},
	.cpu = {
		.frequencies = frequencies,
		.fallback_frequencies = std::span<const int>{},
		.default_frequency = 1104,
		.ceiling = true,
		.restored_without_boot_flag = 0,
		.drivers = cpufreq_drivers,
		.thermal_zones = thermal_zones,
		.hwmon = std::span<const std::string_view>{},
	},
	.system = {
		.service = "nkos-server",
		.package_directory = "rv1106",
		.packages = std::span<const std::string_view>{},
		.ssh_state_service = "",
		.unique_id_file = "/sys/class/net/eth0/address",
		.root_carrier = "",
		.shutdown_action = "",
		// The lines of an ATX board are never guessed.
		.unidentified_board = "",
	},
};

} // namespace nkos::soc
