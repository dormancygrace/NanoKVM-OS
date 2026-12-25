// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace nkos {

// The Alpine architecture the server is built for: the dashboard shows it and the package repositories are per
// architecture.
#if defined(__riscv) && __riscv_xlen == 64
inline constexpr const char *alpine_arch = "riscv64";
#elif defined(__aarch64__)
inline constexpr const char *alpine_arch = "aarch64";
#elif defined(__arm__) && defined(__ARM_ARCH_7A__)
inline constexpr const char *alpine_arch = "armv7";
#elif defined(__x86_64__)
inline constexpr const char *alpine_arch = "x86_64";
#else
#error "add the Alpine name of this architecture"
#endif

} // namespace nkos
