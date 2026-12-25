# shellcheck shell=bash
# Sourced after platform/chip/functions.sh, with the kernel tree in ksrc and its build in kout: kmake, for the kernel and other modules.
export KBUILD_BUILD_USER=nanokvm KBUILD_BUILD_HOST=builder KBUILD_BUILD_VERSION=1 KBUILD_BUILD_TIMESTAMP=$kernel_timestamp
# Match the SG2002 build. Host Rust and BTF tools would change olddefconfig
# even though this kernel uses neither Rust nor BTF.
# KCFLAGS: the kernel sets the instruction set, nanokvm-llvm the schedule.
kmake=(make -C "$ksrc" O="$kout" ARCH=arm64 LLVM=1 -j"$(nproc)" KCFLAGS=-mtune=ax630c
       PAHOLE=nkos-no-pahole RUSTC=nkos-no-rustc BINDGEN=nkos-no-bindgen)
