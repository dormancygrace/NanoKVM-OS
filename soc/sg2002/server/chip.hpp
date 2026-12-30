#pragma once

// The SG2002's answers to server-cpp/src/device/soc.hpp.

#include "device/soc.hpp"

namespace nkos::soc {

std::string boot_reason();

inline constexpr RateTier rate_tiers[] = {{1280, 720, 120}, {1920, 1088, 100}, {2560, 1440, 60},
                                          {2560, 1600, 50}, {3440, 1440, 40}, {0, 0, 30}};
inline constexpr int frequencies[] = {850, 1000, 1050, 1075, 1100, 1125, 1150};
inline constexpr int fallback_frequencies[] = {850, 1000};
inline constexpr std::string_view cpufreq_drivers[] = {"nanokvm-cpufreq", "sg2002-cpufreq"};
inline constexpr std::string_view thermal_zones[] = {"nanokvm-cpu", "sg2002-cpu"};
inline constexpr std::string_view hwmon[] = {"nanokvm", "sg2002"};
inline constexpr std::string_view packages[] = {"nanokvm-kmod", "nanokvm-bootloader", "nanokvm-musl",
                                                "nanokvm-exfatprogs1", "nanokvm-tpu"};
inline constexpr std::string_view services[] = {"nanokvm-storage", "nanokvm-modules", "nanokvm-board"};

inline constexpr Chip chip{
	// The TX FIFO allocation qualifies only six IN endpoints.
	.usb = {.endpoints = {.in = 6, .out = 7, .total = 13}, .max_in = 6},
	.video = {
		.mjpeg_max_long_side = 2560,
		.h264_max_long_side = 2560,
		.h264_max_height = 1920,
		.mjpeg_blocked = "MJPEG takes an HDMI input of at most 2560 pixels on its long side: use H.264 or H.265",
		.h264_blocked = "H.264 takes at most 2560x1440 (1080x1920 in portrait): use H.265 or a stream resolution of "
		                "1440 or lower (1080 or lower in portrait)",
		// The native capture_rate.hpp table: with the video overclock the encoder sustains about 250 Mpix/s.
		.rate_tiers = rate_tiers,
		.rate_follows_input = false,
		.avc_macroblocks = 0,
		// Past it the block stops: the H.264 core stays busy in a picture, the JPEG decoder and the H.265 core stop
		// answering.
		.shared_codec_pixels = 250'000'000,
		.mjpeg_422 = true,
		// The VPSS draws the watermark with the region engine.
		.watermark_region_driver = true,
		.receiver_stock_edid = false,
		.hdmi_audio = false,
	},
	// The TPU reads screens up to Full HD: larger inputs take video buffers the models need, and VPSS channel 2 takes
	// at most 1920 on either side.
	.vision = {
		.bundled = false,
		.root = "/usr/lib/nanokvm-tpu",
		.detector = "ocr-det.cvimodel",
		.screen_model = "screen.cvimodel",
		.max_width = 1920,
		.max_height = 1920,
		.max_pixels = 1920 * 1080,
		.limit_message = "text recognition works up to 1920x1080",
	},
	.cpu = {
		.frequencies = frequencies,
		.fallback_frequencies = fallback_frequencies,
		.default_frequency = 1000,
		.ceiling = false,
		.restored_without_boot_flag = 1000,
		.drivers = cpufreq_drivers,
		.thermal_zones = thermal_zones,
		.hwmon = hwmon,
	},
	.system = {
		.services = services,
		.boot_image = "/boot/boot.sd",
		.package_directory = "riscv64",
		.packages = packages,
		.ssh_state_service = "",
		.unique_id_file = "/sys/class/cvi-base/base_uid",
		.root_carrier = "",
		.shutdown_action = "",
		// ATX pins are never guessed.
		.unidentified_board = "",
		.boot_reason = boot_reason,
	},
};

} // namespace nkos::soc
