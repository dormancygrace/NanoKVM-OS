// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace nkos {

// The Alpine architecture the server is built for, which the dashboard shows. What our packages of the chip are: their
// directory (one per chip, because two chips of one architecture need different packages of the same names), the OS
// packages only this chip has, and the service that runs the server.
#if defined(NKOS_TEST_RISCV64) || (defined(__riscv) && __riscv_xlen == 64)
inline constexpr const char *alpine_arch = "riscv64", *package_directory = "riscv64", *app_service = "nanokvm-app";
inline constexpr const char *chip_packages[] = {"nanokvm-kmod", "nanokvm-bootloader", "nanokvm-musl",
                                                "nanokvm-exfatprogs1", "nanokvm-tpu"};
#elif defined(__aarch64__)
inline constexpr const char *alpine_arch = "aarch64", *package_directory = "ax630c", *app_service = "nkos-server";
inline constexpr const char *chip_packages[] = {"nanokvm-npu", "nanokvm-rustdesk", "nanokvm-host-sensors"};
#else
#error "NanoKVM-Server is built for riscv64 (SG2002) or aarch64 (AX630C)"
#endif

} // namespace nkos
