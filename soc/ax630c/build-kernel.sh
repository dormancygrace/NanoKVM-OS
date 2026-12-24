#!/bin/bash
# Build the NanoKVM Pro (AX630C) kernel and its boot partition images.
#
#   soc/ax630c/build-kernel.sh -o OUT -s SYSROOT [-k KEY]
#
#   -o OUT      output directory: new, empty, or one this script made before
#               (it holds .ax630c-build); the kernel tree and build go below it
#   -s SYSROOT  Alpine 3.25 aarch64 root with busybox-static, dropbear,
#               musl-dev, compiler-rt and linux-headers, for the bring-up
#               initramfs (README.md shows how to make one); outside OUT
#   -k KEY      RSA-2048 key for the image headers (the SDK's
#               imgsign/private.pem); without it only the unsigned GZIPD
#               payloads are written
#
# clang, ld.lld, llvm-* (nanokvm-llvm) and dtc come from PATH, with the
# platform/build.sh prerequisites. Outputs in OUT:
#   Image, ax630c-nanokvm-pro-stock.dtb (dtc -p 4096 -a 8),
#   kernel.gz, dtb.gz (GZIPD payloads), kernel.img, dtb.img (signed, with -k),
#   modules/ (lib for the root file system: the kernel's modules, the Wi-Fi
#   driver, its firmware and regulatory.db), kernel.release,
#   SHA256SUMS (this run's outputs only).
# Check new payloads on the device's GZIPD block before writing them (README).
set -eo pipefail

usage() { sed -n 2,22p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out= sysroot= key=
while getopts o:s:k: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        s) sysroot=$(realpath -e "$OPTARG") ;;
        k) key=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] && [ -n "$sysroot" ] || usage

# Nothing is deleted below until these hold: OUT is ours, and no input lies
# inside it (or contains it)
marker=.ax630c-build
inside() { [ "$1" = "$2" ] || [[ "$1" == "$2"/* ]]; }
if [ -e "$out" ] && [ ! -e "$out/$marker" ]; then
    [ -d "$out" ] || { echo "$out is not a directory" >&2; exit 1; }
    found=$(find "$out" -mindepth 1 -maxdepth 1 -printf x -quit) ||
        { echo "cannot list $out" >&2; exit 1; }
    [ -z "$found" ] || { echo "$out is not empty and was not made by this script" >&2; exit 1; }
fi
for input in "$sysroot" ${key:+"$key"} "$repo"; do
    if inside "$input" "$out" || inside "$out" "$input"; then
        echo "$input and the output directory $out overlap" >&2; exit 1
    fi
done
mkdir -p "$out"; touch "$out/$marker"
rm -f "$out"/{Image,ax630c-nanokvm-pro-stock.dtb,kernel.gz,dtb.gz,kernel.img,dtb.img,kernel.release,SHA256SUMS}
rm -rf "$out/modules"

# Linux, pinned in platform/sources.lock
read -r _ url sha < <(grep -E '^linux[[:space:]]' "$repo/platform/sources.lock")
tarball=$out/${url##*/}
[ -f "$tarball" ] || curl -fL --retry 3 -o "$tarball" "$url"
echo "$sha  $tarball" | sha256sum -c --quiet

ksrc=$out/linux
rm -rf "$ksrc"; mkdir -p "$ksrc"
tar -xf "$tarball" -C "$ksrc" --strip-components=1
for patch in "$repo"/platform/kernel/*.patch "$here"/kernel/*.patch; do
    GIT_CEILING_DIRECTORIES=$out git -C "$ksrc" apply --whitespace=nowarn "$patch"
done

# Build in-tree so export trimming keeps the symbols the module imports.
. "$here/npu-source.sh"
cp "$out/npu/kernel/ax620e-npu.c" "$ksrc/drivers/misc/"
cp "$here/rootfs/ax630c-transform.h" "$ksrc/drivers/media/platform/axera/"

# The fetch and unpack functions and the kernel timestamp of platform/build.sh.
eval "$(bash "$repo/platform/build.sh" -o "$out" component-functions)"

# Bring-up initramfs: a gen_init_cpio list, so the device nodes need no root
"$here/bringup/initramfs.sh" "$sysroot" "$out/initramfs"
find "$out/initramfs" -exec touch -d "$kernel_timestamp" {} +

# Every build has a release name, and so a module directory, of its own: the
# modules of two kernels are installed side by side during an update. The same
# inputs give the same name and the same files, and the package stays as it is.
build_id=$({
    clang --version
    grep -hE '^(linux|aic8800|regdb|axera-npu)[[:space:]]' "$repo/platform/sources.lock" "$here/sources.lock"
    cat "$0" "$repo"/platform/kernel/*.patch "$repo"/soc/sg2002/modules/aic8800/* "$here"/kernel/* \
        "$here/rootfs/ax630c-transform.h"
    (cd "$out/initramfs" && find . -type f ! -name list -exec sha256sum {} + | LC_ALL=C sort -k 2)
} | sha256sum | cut -c1-8)
export KBUILD_BUILD_USER=nanokvm KBUILD_BUILD_HOST=builder KBUILD_BUILD_VERSION=1 KBUILD_BUILD_TIMESTAMP=$kernel_timestamp

kout=$out/build
rm -rf "$kout"; mkdir -p "$kout"
cp "$here/kernel/config" "$kout/.config"
# Keep kernel exports used by the external AIC8801 modules.
cp "$here/kernel/ksyms-keep.txt" "$ksrc/nanokvm-ksyms-keep.txt"
"$ksrc/scripts/config" --file "$kout/.config" --set-str INITRAMFS_SOURCE "$out/initramfs/list"
# Match the SG2002 build. Host Rust and BTF tools would change olddefconfig
# even though this kernel uses neither Rust nor BTF.
# KCFLAGS: the kernel sets the instruction set, nanokvm-llvm the schedule.
kmake=(make -C "$ksrc" O="$kout" ARCH=arm64 LLVM=1 -j"$(nproc)" KCFLAGS=-mtune=ax630c LOCALVERSION="-$build_id"
       PAHOLE=nkos-no-pahole RUSTC=nkos-no-rustc BINDGEN=nkos-no-bindgen)
"${kmake[@]}" olddefconfig >/dev/null
# the committed config must already be complete: only the initramfs path may differ
diff <(grep -v '^CONFIG_INITRAMFS_SOURCE=' "$here/kernel/config") \
     <(grep -v '^CONFIG_INITRAMFS_SOURCE=' "$kout/.config")
"${kmake[@]}" Image modules axera/ax630c-nanokvm-pro-stock.dtb
# The modules for the root file system, without the links into this tree.
"${kmake[@]}" INSTALL_MOD_PATH="$out/modules" INSTALL_MOD_STRIP=1 modules_install >/dev/null
rm -f "$out"/modules/lib/modules/*/build "$out"/modules/lib/modules/*/source

# The SDIO Wi-Fi of the board, an AIC8801: the SG2002 system's driver with
# its patches, the chip's firmware and the regulatory database, from the
# sources the SG2002 build pins (platform/build.sh fetches and checks them).
dl=$out/downloads
# The functions find sources.lock through their own $here.
soc=$here
here=$repo/platform
lock_files
fetch aic8800 regdb
here=$soc
wifi=$out/wifi
rm -rf "$wifi" "$wifi.git"
unpack_git aic8800 src/SDIO/driver_fw/driver/aic8800 "$wifi"
apply_patches "$wifi" "$repo/soc/sg2002/modules/aic8800"
wmake=("${kmake[@]}" M="$wifi" CONFIG_PLATFORM_UBUNTU=n CONFIG_SDIO_BT=y CONFIG_AIC8800_BTLPM_SUPPORT=n
    CONFIG_USE_FW_REQUEST=y)
(cd "$wifi" && PWD=$wifi "${wmake[@]}" modules >/dev/null)
(cd "$wifi" && PWD=$wifi "${wmake[@]}" INSTALL_MOD_PATH="$out/modules" INSTALL_MOD_STRIP=1 \
    modules_install >/dev/null)
fw=$out/modules/lib/firmware
# The driver reads the AIC8801's files from this directory.
unpack_git aic8800 src/SDIO/driver_fw/fw/aic8800 "$fw/aic8800_sdio/aic8800_and_aic8800D80"
read -r _ url _ < <(grep -E '^regdb[[:space:]]' "$repo/platform/sources.lock")
tar -xJf "$dl/${url##*/}" -C "$fw" --strip-components=1 --wildcards '*/regulatory.db' '*/regulatory.db.p7s'

cp "$kout/arch/arm64/boot/Image" "$out/Image"
# U-Boot grows /chosen in place: the blob needs room for it. -a 8 keeps its
# size a multiple of 8, which GZIPD output always is, so the decoded payload
# compares equal to this file.
dtc -q -I dtb -O dtb -p 4096 -a 8 -o "$out/ax630c-nanokvm-pro-stock.dtb" \
    "$kout/arch/arm64/boot/dts/axera/ax630c-nanokvm-pro-stock.dtb"

axpack=$here/tools/axpack.py
outputs=(Image ax630c-nanokvm-pro-stock.dtb kernel.gz dtb.gz)
python3 "$axpack" pack "$out/Image" "$out/kernel.gz"
python3 "$axpack" pack "$out/ax630c-nanokvm-pro-stock.dtb" "$out/dtb.gz"
if [ -n "$key" ]; then
    python3 "$axpack" sign "$out/kernel.gz" "$out/kernel.img" --key "$key"
    python3 "$axpack" sign "$out/dtb.gz" "$out/dtb.img" --key "$key"
    outputs+=(kernel.img dtb.img)
fi
cat "$kout/include/config/kernel.release" > "$out/kernel.release"
outputs+=(kernel.release)
(cd "$out" && sha256sum "${outputs[@]}" | tee SHA256SUMS)
