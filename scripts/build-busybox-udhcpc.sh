#!/bin/sh
# Build a BusyBox udhcpc for the running system, from the pinned source with the
# udhcpc fix (CVE-2026-88833), without replacing Alpine's BusyBox or installing
# any other applet. Installed as /usr/libexec/nanokvm/udhcpc; the DHCP clients
# (init.d/ethernet, init.d/wifi) run it through NANOKVM_UDHCPC.
set -eu

ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
OUTPUT=${1:-"$ROOT/work/udhcpc"}
: "${NANOKVM_LLVM_SDK:?Set NANOKVM_LLVM_SDK to the LLVM build output}"
sdk=$NANOKVM_LLVM_SDK
CPU_FLAGS=-O2
busybox_make() {
    make -s ARCH=riscv HOSTCC="$sdk/bb-hostcc" CC="$sdk/bb-clang" LD=ld.lld AS="$sdk/bb-clang -c" \
        AR=llvm-ar NM=llvm-nm STRIP=llvm-strip OBJDUMP=llvm-objdump OBJCOPY=llvm-objcopy RANLIB=llvm-ranlib "$@"
}
VERSION=1.38.0
SHA256=34f9ea6ff8636f2c9241153b9114eefa9e65674a45318ae1ef95bb5f31c53bb2
export SOURCE_DATE_EPOCH=1672704000

command -v make >/dev/null
command -v curl >/dev/null
command -v sha256sum >/dev/null
command -v readelf >/dev/null
mkdir -p "$OUTPUT"
OUTPUT=$(CDPATH='' cd -- "$OUTPUT" && pwd)
SOURCE=${BUSYBOX_SOURCE_ARCHIVE:-"$OUTPUT/busybox-$VERSION.tar.bz2"}
if [ ! -f "$SOURCE" ]; then
    curl -fL --retry 2 "https://busybox.net/downloads/busybox-$VERSION.tar.bz2" -o "$SOURCE"
fi
printf '%s  %s\n' "$SHA256" "$SOURCE" | sha256sum -c -

WORK=$(mktemp -d "$OUTPUT/.busybox-udhcpc.XXXXXX")
trap 'rm -rf "$WORK"' EXIT HUP INT TERM
tar -xjf "$SOURCE" -C "$WORK"
SRC="$WORK/busybox-$VERSION"
patch -s --fuzz=0 -p1 -d "$SRC" < "$ROOT/soc/sg2002/llvm/busybox.patch"
# Keep the DHCP log lines Alpine's client wrote: FEATURE_SYSLOG is a hidden,
# auto-selected symbol, so allnoconfig leaves it off and udhcpc's -S then only
# calls openlog(). Select it from udhcpc (FEATURE_SYSLOG_INFO, enabled below,
# is what carries the info-level "obtained lease" lines).
CS="$SRC/networking/udhcp/Config.src"
awk '{print} /^\tbool "udhcpc \(24 kb\)"$/{print "\tselect FEATURE_SYSLOG"}' "$CS" > "$CS.new"
mv "$CS.new" "$CS"
BUILD="$WORK/build"
mkdir "$BUILD"
busybox_make -C "$SRC" O="$BUILD" allnoconfig
sed -i \
    -e 's/^# CONFIG_UDHCPC is not set$/CONFIG_UDHCPC=y/' \
    -e 's|^CONFIG_UDHCPC_DEFAULT_SCRIPT=""$|CONFIG_UDHCPC_DEFAULT_SCRIPT="/usr/share/udhcpc/default.script"|' \
    -e 's/^# CONFIG_FEATURE_UDHCPC_SANITIZEOPT is not set$/CONFIG_FEATURE_UDHCPC_SANITIZEOPT=y/' \
    -e 's/^# CONFIG_FEATURE_UDHCP_RFC3397 is not set$/CONFIG_FEATURE_UDHCP_RFC3397=y/' \
    -e 's/^# CONFIG_FEATURE_SYSLOG_INFO is not set$/CONFIG_FEATURE_SYSLOG_INFO=y/' \
    -e "s/^CONFIG_EXTRA_CFLAGS=\"\"$/CONFIG_EXTRA_CFLAGS=\"$CPU_FLAGS\"/" \
    -e 's/^CONFIG_SH_IS_ASH=y$/# CONFIG_SH_IS_ASH is not set/' \
    -e 's/^# CONFIG_SH_IS_NONE is not set$/CONFIG_SH_IS_NONE=y/' \
    "$BUILD/.config"
busybox_make -C "$SRC" O="$BUILD" oldconfig </dev/null >/dev/null
grep -qx 'CONFIG_UDHCPC=y' "$BUILD/.config"
# The running services rely on the Alpine lease hook without passing -s.
grep -qxF 'CONFIG_UDHCPC_DEFAULT_SCRIPT="/usr/share/udhcpc/default.script"' "$BUILD/.config"
# udhcpc must log to syslog, like Alpine's client did (info level included).
grep -qx 'CONFIG_FEATURE_SYSLOG=y' "$BUILD/.config"
grep -qx 'CONFIG_FEATURE_SYSLOG_INFO=y' "$BUILD/.config"
grep -qxF "CONFIG_EXTRA_CFLAGS=\"$CPU_FLAGS\"" "$BUILD/.config"
# HOSTCFLAGS on the command line replaces BusyBox's own: keep them and silence
# the unchecked write() in its host-only usage generator, applets/usage.c.
busybox_make -C "$SRC" O="$BUILD" -j "${JOBS:-4}" \
    HOSTCFLAGS="-Wall -Wstrict-prototypes -O2 -fomit-frame-pointer -Wno-unused-result" busybox
grep -q '"udhcpc"' "$BUILD/include/applet_tables.h"
grep -qx '#define NUM_APPLETS 1' "$BUILD/include/NUM_APPLETS.h"
readelf -h "$BUILD/busybox" | grep -q 'Machine:.*RISC-V'
readelf -A "$BUILD/busybox" | grep -q 'Tag_RISCV_arch:.*rv64i'
install -m 0755 "$BUILD/busybox" "$OUTPUT/udhcpc"
install -m 0644 "$SRC/LICENSE" "$OUTPUT/busybox-LICENSE"
sha256sum "$OUTPUT/udhcpc"
