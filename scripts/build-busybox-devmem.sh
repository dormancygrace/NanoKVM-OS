#!/bin/sh
# Build the BusyBox devmem applet used by Sophgo libsys.so, without replacing
# Alpine's BusyBox or installing any other applets.
set -eu

ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
OUTPUT=${1:-"$ROOT/work/devmem"}
if [ -n "${NANOKVM_LLVM_SDK:-}" ]; then
    sdk=$NANOKVM_LLVM_SDK
    CPU_FLAGS=-O2
    busybox_make() {
        make -s ARCH=riscv HOSTCC="$sdk/bb-hostcc" CC="$sdk/bb-clang" LD=ld.lld AS="$sdk/bb-clang -c" \
            AR=llvm-ar NM=llvm-nm STRIP=llvm-strip OBJDUMP=llvm-objdump OBJCOPY=llvm-objcopy RANLIB=llvm-ranlib "$@"
    }
else
    BUILDROOT_OUTPUT=${NANOKVM_BUILDROOT_OUTPUT:?Set NANOKVM_BUILDROOT_OUTPUT to the Buildroot output}
    BUILDROOT_OUTPUT=$(CDPATH='' cd -- "$BUILDROOT_OUTPUT" && pwd)
    CROSS="$BUILDROOT_OUTPUT/host/bin/riscv64-buildroot-linux-musl-"
    CPU_FLAGS=$(python3 "$ROOT/scripts/nanokvm_cpu_profile.py" userspace)
    test -x "${CROSS}gcc"
    busybox_make() { make -s CROSS_COMPILE="$CROSS" "$@"; }
fi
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

WORK=$(mktemp -d "$OUTPUT/.busybox-devmem.XXXXXX")
trap 'rm -rf "$WORK"' EXIT HUP INT TERM
tar -xjf "$SOURCE" -C "$WORK"
SRC="$WORK/busybox-$VERSION"
patch -s --fuzz=0 -p1 -d "$SRC" < "$ROOT/soc/sg2002/llvm/busybox.patch"
BUILD="$WORK/build"
mkdir "$BUILD"
busybox_make -C "$SRC" O="$BUILD" allnoconfig
sed -i \
    -e 's/^# CONFIG_DEVMEM is not set$/CONFIG_DEVMEM=y/' \
    -e 's/^# CONFIG_SHOW_USAGE is not set$/CONFIG_SHOW_USAGE=y/' \
    -e 's/^# CONFIG_FEATURE_VERBOSE_USAGE is not set$/CONFIG_FEATURE_VERBOSE_USAGE=y/' \
    -e "s/^CONFIG_EXTRA_CFLAGS=\"\"$/CONFIG_EXTRA_CFLAGS=\"$CPU_FLAGS\"/" \
    -e 's/^CONFIG_SH_IS_ASH=y$/# CONFIG_SH_IS_ASH is not set/' \
    -e 's/^# CONFIG_SH_IS_NONE is not set$/CONFIG_SH_IS_NONE=y/' \
    "$BUILD/.config"
busybox_make -C "$SRC" O="$BUILD" oldconfig </dev/null >/dev/null
grep -qx 'CONFIG_DEVMEM=y' "$BUILD/.config"
grep -qx 'CONFIG_SHOW_USAGE=y' "$BUILD/.config"
grep -qx 'CONFIG_FEATURE_VERBOSE_USAGE=y' "$BUILD/.config"
grep -qxF "CONFIG_EXTRA_CFLAGS=\"$CPU_FLAGS\"" "$BUILD/.config"
# HOSTCFLAGS on the command line replaces BusyBox's own: keep them and silence
# the unchecked write() in its host-only usage generator, applets/usage.c.
busybox_make -C "$SRC" O="$BUILD" -j "${JOBS:-4}" \
    HOSTCFLAGS="-Wall -Wstrict-prototypes -O2 -fomit-frame-pointer -Wno-unused-result" busybox
grep -q '"devmem"' "$BUILD/include/applet_tables.h"
grep -qx '#define NUM_APPLETS 1' "$BUILD/include/NUM_APPLETS.h"
readelf -h "$BUILD/busybox" | grep -q 'Machine:.*RISC-V'
readelf -A "$BUILD/busybox" | grep -q 'Tag_RISCV_arch:.*rv64i'
[ -n "${NANOKVM_LLVM_SDK:-}" ] || python3 "$ROOT/scripts/nanokvm_cpu_profile.py" userspace --record "$OUTPUT/cpu-profile.json" --compiler "${CROSS}gcc"
install -m 0755 "$BUILD/busybox" "$OUTPUT/devmem"
install -m 0644 "$SRC/LICENSE" "$OUTPUT/busybox-LICENSE"
sha256sum "$OUTPUT/devmem"
