// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace nkos {

// The Alpine architecture the server is built for: the dashboard shows it and the package repositories are per
// architecture.
#if defined(NKOS_TEST_RISCV64) || (defined(__riscv) && __riscv_xlen == 64)
inline constexpr const char *alpine_arch = "riscv64";
#elif defined(__aarch64__)
inline constexpr const char *alpine_arch = "aarch64";
#else
#error "NanoKVM-Server is built for riscv64 (SG2002) or aarch64 (AX630C)"
#endif

} // namespace nkos
