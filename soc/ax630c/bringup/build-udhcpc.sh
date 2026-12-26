#!/bin/bash
# Build our own BusyBox udhcpc for the bring-up initramfs, from the pinned
# BusyBox source with the same fix as the SG2002 initramfs (CVE-2026-88833),
# instead of Alpine's busybox-static udhcpc.
#
#   build-udhcpc.sh SYSROOT OUT
#
# SYSROOT is the Alpine 3.25 aarch64 root (it carries musl-dev and compiler-rt,
# so the binary links statically). OUT is the udhcpc binary to write. Only the
# udhcpc applet is enabled; the rest of the initramfs keeps busybox-static.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
R=$(realpath -e "${1:?sysroot}")
OUT=$(realpath -m "${2:?output binary}")
chip=ax630c
out=${NK_OUT:-$(dirname "$R")}
source "$here/../userspace-target.sh"
source "$here/../../../platform/chip/functions.sh"

export SOURCE_DATE_EPOCH=1672704000
fetch busybox
SRC_TAR=$(archive busybox)
VERSION=1.38.0

work=$(mktemp -d "${TMPDIR:-/tmp}/ax630c-udhcpc.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
tar -xjf "$SRC_TAR" -C "$work"
src=$work/busybox-$VERSION
# The same source fix the SG2002 initramfs uses (CVE-2026-88833); it also
# carries two build-tool/libbb hunks that are harmless here.
patch -s --fuzz=0 -p1 -d "$src" < "$here/../../sg2002/llvm/busybox.patch"

bld=$work/build
mkdir "$bld"
# The static-userspace recipe of init.c (initramfs.sh), as BusyBox's CC.
cc="clang ${userspace_target[*]} --sysroot=$R -fuse-ld=lld \
-rtlib=compiler-rt --unwindlib=none \
-resource-dir=$R/usr/lib/llvm23/lib/clang/23"
bb_make() {
    make -s ARCH=arm64 HOSTCC=clang CC="$cc" LD=ld.lld AR=llvm-ar NM=llvm-nm \
        STRIP=llvm-strip OBJDUMP=llvm-objdump OBJCOPY=llvm-objcopy \
        RANLIB=llvm-ranlib "$@"
}
bb_make -C "$src" O="$bld" allnoconfig
sed -i \
    -e 's/^# CONFIG_UDHCPC is not set$/CONFIG_UDHCPC=y/' \
    -e 's/^# CONFIG_STATIC is not set$/CONFIG_STATIC=y/' \
    -e 's/^CONFIG_SH_IS_ASH=y$/# CONFIG_SH_IS_ASH is not set/' \
    -e 's/^# CONFIG_SH_IS_NONE is not set$/CONFIG_SH_IS_NONE=y/' \
    "$bld/.config"
bb_make -C "$src" O="$bld" oldconfig </dev/null >/dev/null
grep -qx 'CONFIG_UDHCPC=y' "$bld/.config"
grep -qx 'CONFIG_STATIC=y' "$bld/.config"
bb_make -C "$src" O="$bld" -j "$(nproc)" \
    HOSTCFLAGS="-Wall -Wstrict-prototypes -O2 -fomit-frame-pointer -Wno-unused-result" \
    busybox
grep -q '"udhcpc"' "$bld/include/applet_tables.h"
llvm-readelf -h "$bld/busybox" | grep -q 'Machine:.*AArch64'
llvm-strip "$bld/busybox"
install -D -m 0755 "$bld/busybox" "$OUT"
sha256sum "$OUT"
