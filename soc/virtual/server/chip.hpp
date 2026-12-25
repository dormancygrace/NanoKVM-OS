#pragma once

// The answers of a chip without hardware: the server's tests on a computer are built with it, and a port to a new
// chip starts as a copy of this directory (server-cpp/src/device/soc.hpp).

#include "device/soc.hpp"

namespace nkos::soc {

inline constexpr RateTier rate_tiers[] = {{0, 0, 60}};

inline constexpr Chip chip{
	.usb = {.endpoints = {.in = 7, .out = 7, .total = 14}, .max_in = 30},
	.video = {
		.mjpeg_max_long_side = 1920,
		.h264_max_long_side = 1920,
		.h264_max_height = 1080,
		.mjpeg_blocked = "MJPEG supports up to 1920x1080.",
		.h264_blocked = "H.264 supports up to 1920x1080.",
		.rate_tiers = rate_tiers,
		.rate_follows_input = false,
		.avc_macroblocks = 0,
		.shared_codec_pixels = 0,
		.mjpeg_422 = false,
		.watermark_region_driver = false,
		.receiver_stock_edid = true,
		.hdmi_audio = false,
		.mjpeg_changes = false,
	},
	.vision = {
		.bundled = false,
		.root = "/usr/lib/nanokvm-vision",
		.detector = "",
		.screen_model = "",
		.max_width = 1920,
		.max_height = 1920,
		.max_pixels = 1920 * 1080,
		.limit_message = "text recognition works up to 1920x1080",
	},
	.cpu = {
		.frequencies = std::span<const int>{},
		.fallback_frequencies = std::span<const int>{},
		.default_frequency = 0,
		.ceiling = false,
		.restored_without_boot_flag = 0,
		.drivers = std::span<const std::string_view>{},
		.thermal_zones = std::span<const std::string_view>{},
		.hwmon = std::span<const std::string_view>{},
	},
	.system = {
		.services = std::span<const std::string_view>{},
		.boot_image = "",
		.package_directory = "virtual",
		.packages = std::span<const std::string_view>{},
		.ssh_state_service = "",
		.unique_id_file = "/etc/machine-id",
		.root_carrier = "",
		.shutdown_action = "",
		.unidentified_board = "",
	},
};

} // namespace nkos::soc
