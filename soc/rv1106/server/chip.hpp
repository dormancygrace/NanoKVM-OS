#pragma once

// The RV1106's answers to server-cpp/src/device/soc.hpp.

#include "device/soc.hpp"

namespace nkos::soc {

// The encoder's limit for a Full HD picture; the CSI-2 lanes and the VICAP take no more either.
inline constexpr RateTier rate_tiers[] = {{0, 0, 60}};
inline constexpr int frequencies[] = {408, 600, 816, 1104};
inline constexpr std::string_view cpufreq_drivers[] = {"cpufreq-dt"};
inline constexpr std::string_view thermal_zones[] = {"soc-thermal"};
inline constexpr std::string_view packages[] = {"nanokvm-kmod", "nanokvm-rustdesk", "nanokvm-host-sensors"};
inline constexpr std::string_view services[] = {"nanokvm-storage", "nanokvm-modules", "nanokvm-board"};

inline constexpr Chip chip{
	.usb = {.endpoints = {.in = 7, .out = 7, .total = 14}, .max_in = 30},
	// The TC358743 delivers at most 1920x1200, which is also all that libkvm takes (rootfs/kvm_rv1106.c).
	.video = {
		.mjpeg_max_long_side = 1920,
		.h264_max_long_side = 1920,
		.h264_max_height = 1200,
		.mjpeg_blocked = "MJPEG supports up to 1920x1200.",
		.h264_blocked = "H.264 supports up to 1920x1200.",
		.rate_tiers = rate_tiers,
		.rate_follows_input = false,
		.avc_macroblocks = 0,
		.shared_codec_pixels = 0,
		.mjpeg_422 = false,
		// The encoder draws the watermark.
		.watermark_region_driver = false,
		// The receiver keeps the profile in RAM; nanokvm-modules installs it at every boot.
		.receiver_stock_edid = true,
		.hdmi_audio = true,
		.hdmi_sound_card = "TC358743",
		.mjpeg_changes = false,
	},
	// No models for its NPU yet.
	.vision = {
		.bundled = false,
		.root = "/usr/lib/nanokvm-npu",
		.detector = "",
		.screen_model = "",
		.max_width = 1920,
		.max_height = 1920,
		.max_pixels = 1920 * 1080,
		.limit_message = "text recognition works up to 1920x1080",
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
		.services = services,
		.boot_image = "/boot/boot.sd",
		.package_directory = "rv1106",
		.packages = packages,
		.ssh_state_service = "",
		.unique_id_file = "/sys/bus/nvmem/devices/rockchip-otp0/cells/id@a,0",
		.root_carrier = "",
		.shutdown_action = "",
		.unidentified_board = "",
		// The cipher engine does AES-GCM and not AES-CCM.
		.smb_ccm = false,
	},
};

} // namespace nkos::soc
