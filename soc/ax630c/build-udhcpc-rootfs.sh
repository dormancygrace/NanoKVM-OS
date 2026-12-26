#!/bin/bash
# build-udhcpc-rootfs.sh CHIP OUT: our own BusyBox udhcpc for the running
# system, as OUT/native/nanokvm-udhcpc, from the pinned source with the udhcpc
# fix (CVE-2026-88833). Only the udhcpc applet; Alpine's BusyBox is untouched.
# The DHCP clients (init.d/ethernet, init.d/wifi) run it through NANOKVM_UDHCPC.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
chip=$1 out=$(realpath "${2:?server output directory}")
sdk=$out/sdk
source "$here/../../platform/chip/functions.sh"

export SOURCE_DATE_EPOCH=1672704000
fetch busybox
VERSION=1.38.0
mkdir -p "$out/native"

work=$(mktemp -d "$out/.udhcpc.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
tar -xjf "$(archive busybox)" -C "$work"
src=$work/busybox-$VERSION
# The same dhcpc.c fix the bring-up initramfs carries.
patch -s --fuzz=0 -p1 -d "$src" < "$here/bringup/udhcpc.patch"
# Keep the DHCP log lines Alpine's client wrote: FEATURE_SYSLOG is a hidden,
# auto-selected symbol, so allnoconfig leaves it off and udhcpc's -S then only
# calls openlog(). Select it from udhcpc (FEATURE_SYSLOG_INFO, enabled below,
# is what carries the info-level "obtained lease" lines).
cs=$src/networking/udhcp/Config.src
awk '{print} /^\tbool "udhcpc \(24 kb\)"$/{print "\tselect FEATURE_SYSLOG"}' "$cs" > "$cs.new"
mv "$cs.new" "$cs"

bld=$work/build
mkdir "$bld"
bb_make() {
    make -s ARCH=arm64 HOSTCC=clang CC="$sdk/bb-clang" LD=ld.lld AR=llvm-ar NM=llvm-nm \
        STRIP=llvm-strip OBJDUMP=llvm-objdump OBJCOPY=llvm-objcopy RANLIB=llvm-ranlib "$@"
}
bb_make -C "$src" O="$bld" allnoconfig
# Dynamic, like the SG2002 udhcpc and the devmem applet: the running system
# and the standby RAM root both provide musl, and standby stages it cleanly.
sed -i \
    -e 's/^# CONFIG_UDHCPC is not set$/CONFIG_UDHCPC=y/' \
    -e 's|^CONFIG_UDHCPC_DEFAULT_SCRIPT=""$|CONFIG_UDHCPC_DEFAULT_SCRIPT="/usr/share/udhcpc/default.script"|' \
    -e 's/^# CONFIG_FEATURE_UDHCPC_SANITIZEOPT is not set$/CONFIG_FEATURE_UDHCPC_SANITIZEOPT=y/' \
    -e 's/^# CONFIG_FEATURE_UDHCP_RFC3397 is not set$/CONFIG_FEATURE_UDHCP_RFC3397=y/' \
    -e 's/^# CONFIG_FEATURE_SYSLOG_INFO is not set$/CONFIG_FEATURE_SYSLOG_INFO=y/' \
    -e 's/^CONFIG_SH_IS_ASH=y$/# CONFIG_SH_IS_ASH is not set/' \
    -e 's/^# CONFIG_SH_IS_NONE is not set$/CONFIG_SH_IS_NONE=y/' \
    "$bld/.config"
bb_make -C "$src" O="$bld" oldconfig </dev/null >/dev/null
grep -qx 'CONFIG_UDHCPC=y' "$bld/.config"
# The running services rely on the Alpine lease hook without passing -s.
grep -qxF 'CONFIG_UDHCPC_DEFAULT_SCRIPT="/usr/share/udhcpc/default.script"' "$bld/.config"
# udhcpc must log to syslog, like Alpine's client did (info level included).
grep -qx 'CONFIG_FEATURE_SYSLOG=y' "$bld/.config"
grep -qx 'CONFIG_FEATURE_SYSLOG_INFO=y' "$bld/.config"
bb_make -C "$src" O="$bld" -j "$(nproc)" \
    HOSTCFLAGS="-Wall -Wstrict-prototypes -O2 -fomit-frame-pointer -Wno-unused-result" \
    busybox
grep -q '"udhcpc"' "$bld/include/applet_tables.h"
llvm-readelf -h "$bld/busybox" | grep -q 'Machine:.*AArch64'
llvm-strip "$bld/busybox"
install -D -m 0755 "$bld/busybox" "$out/native/nanokvm-udhcpc"
sha256sum "$out/native/nanokvm-udhcpc"
