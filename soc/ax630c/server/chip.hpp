#pragma once

// The AX630C's answers to server-cpp/src/device/soc.hpp.

#include "device/soc.hpp"

namespace nkos::soc {

std::string boot_reason();
bool receiver_power(bool on);
bool receiver_signal();
bool monitor_present();
bool hdmi_output(bool on);

inline constexpr RateTier rate_tiers[] = {{0, 0, 120}};
inline constexpr int frequencies[] = {208, 500, 800, 1200};
inline constexpr std::string_view cpufreq_drivers[] = {"cpufreq-dt"};
inline constexpr std::string_view thermal_zones[] = {"soc-thermal"};
inline constexpr std::string_view packages[] = {"nanokvm-musl", "nanokvm-npu", "nanokvm-rustdesk", "nanokvm-host-sensors"};
inline constexpr std::string_view services[] = {"nkos-state", "nkos-ssh-state", "nkos-data", "nkos-video"};

inline constexpr Chip chip{
	.usb = {.endpoints = {.in = 7, .out = 7, .total = 14}, .max_in = 30},
	// Separate JENC and VENC cores. AVC is limited to the UHD picture our Level 5.1 encoder advertises, including
	// its macroblock budget.
	.video = {
		.mjpeg_max_long_side = 4096,
		.h264_max_long_side = 3840,
		.h264_max_height = 3840,
		.mjpeg_blocked = "MJPEG on Pro supports an HDMI input up to 4096 pixels on its long side.",
		.h264_blocked = "H.264 on Pro supports up to 3840x2160, or 2160x3840 in portrait. Choose a smaller stream resolution.",
		.rate_tiers = rate_tiers,
		.rate_follows_input = true,
		.avc_macroblocks = 983040,
		.shared_codec_pixels = 0,
		.mjpeg_422 = false,
		// The watermark is blended before encoding.
		.watermark_region_driver = false,
		.receiver_stock_edid = true,
		.hdmi_audio = true,
		.mjpeg_changes = false,
		.mjpeg_catch_up = true,
		// The receiver is the largest source of heat at idle. The splitter before it stays on and holds the monitor for
		// the computer.
		.idle_timeout = 5,
		.receiver_power = receiver_power,
		.receiver_signal = receiver_signal,
		.monitor_present = monitor_present,
		.hdmi_output = hdmi_output,
	},
	.vision = {
		.bundled = true,
		.root = "/usr/lib/nanokvm-npu",
		.detector = "ocr-det.axmodel",
		.screen_model = "screen.axmodel",
		.max_width = 4096,
		.max_height = 4096,
		.max_pixels = 4096 * 2160,
		.limit_message = "text recognition works up to 4096x2160 or 2160x4096",
	},
	.cpu = {
		.frequencies = frequencies,
		.fallback_frequencies = std::span<const int>{},
		.default_frequency = 1200,
		.ceiling = true,
		.restored_without_boot_flag = 0,
		.drivers = cpufreq_drivers,
		.thermal_zones = thermal_zones,
		.hwmon = std::span<const std::string_view>{},
	},
	.system = {
		.services = services,
		.boot_image = "/usr/lib/nanokvm/boot/kernel.img",
		.package_directory = "ax630c",
		.packages = packages,
		// The policy and the keys are mounted from persistent state at boot.
		.ssh_state_service = "nkos-ssh-state",
		.unique_id_file = "/sys/class/net/eth0/address",
		.root_carrier = "/media/stock",
		// A normal shutdown freezes the carrier. RAM standby instead unmounts the loop and then the carrier, so it
		// must not run the freeze action.
		.shutdown_action = "::shutdown:/usr/sbin/nkos-shutdown",
		// Both models run with one device tree.
		.unidentified_board = "pro-desk",
		// AES-GCM takes two thirds of the time of AES-CCM here (docs/STORAGE-TRANSFER-SAFETY.md).
		.smb_ccm = false,
		.boot_reason = boot_reason,
	},
	// A lone audio packet is sooner done on the CPU. The engine does a whole AES-GCM packet; HMAC-SHA1 leaves a hash
	// to the CPU (docs/ACCELERATORS.md, EIP-130).
	.crypto = {.srtp_bytes = 960, .srtp_gcm_bytes = 320, .srtp_gcm = true},
};

} // namespace nkos::soc
