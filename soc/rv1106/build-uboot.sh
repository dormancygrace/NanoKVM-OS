#!/bin/bash
# Build U-Boot for the Luckfox PicoKVM Lite (RV1106G3) and its boot loader
# image for the microSD card.
#
#   soc/rv1106/build-uboot.sh -o OUT [-u UBOOT] [-d DDR]
#
#   -o OUT    output directory: new, empty, or one this script made before
#             (it holds .rv1106-uboot); the U-Boot tree and build go below it
#   -u UBOOT  the pinned U-Boot release as a tarball that is already here,
#             in place of the download (its SHA-256 is checked all the same)
#   -d DDR    Rockchip's DDR initialisation binary that is already here, in
#             place of the download (its SHA-256 is checked all the same)
#
# clang, ld.lld, llvm-* (nanokvm-llvm), binutils-arm-linux-gnueabihf and dtc
# come from PATH, with the platform/build.sh prerequisites. Outputs in OUT:
#   idbloader.img (the DDR binary and the SPL, for sector 64),
#   u-boot.img (U-Boot and its device tree, for sector 16384),
#   u-boot-rockchip.bin (both, for sector 64),
#   SHA256SUMS (this run's outputs only).
set -eo pipefail

usage() { sed -n 2,19p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out= uboot= ddr=
while getopts o:u:d: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        u) uboot=$(realpath -e "$OPTARG") ;;
        d) ddr=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] || usage

# Nothing is deleted below until these hold: OUT is ours, and no input lies
# inside it (or contains it)
marker=.rv1106-uboot
inside() { [ "$1" = "$2" ] || [[ "$1" == "$2"/* ]]; }
if [ -e "$out" ] && [ ! -e "$out/$marker" ]; then
    [ -d "$out" ] || { echo "$out is not a directory" >&2; exit 1; }
    found=$(find "$out" -mindepth 1 -maxdepth 1 -printf x -quit) ||
        { echo "cannot list $out" >&2; exit 1; }
    [ -z "$found" ] || { echo "$out is not empty and was not made by this script" >&2; exit 1; }
fi
for input in ${uboot:+"$uboot"} ${ddr:+"$ddr"} "$repo"; do
    if inside "$input" "$out" || inside "$out" "$input"; then
        echo "$input and the output directory $out overlap" >&2; exit 1
    fi
done
mkdir -p "$out"; touch "$out/$marker"
outputs=(idbloader.img u-boot.img u-boot-rockchip.bin)
(cd "$out" && rm -f "${outputs[@]}" SHA256SUMS)

# fetch NAME LOCK GIVEN: the path of a pinned input, downloaded unless given.
# Only a complete, verified download is reusable after an interrupted build.
fetch() {
    local url sha file
    read -r _ url sha < <(grep -E "^$1[[:space:]]" "$2")
    [ -n "$sha" ] || { echo "$1 is not in $2" >&2; return 1; }
    file=${3:-$out/$1-${url##*/}}
    if [ -z "$3" ] && ! echo "$sha  $file" | sha256sum -c --status >/dev/null 2>&1; then
        curl -fL --retry 3 -o "$file.part" "$url" >&2
        mv -f "$file.part" "$file"
    fi
    echo "$sha  $file" | sha256sum -c --quiet >&2
    echo "$file"
}
tarball=$(fetch u-boot "$repo/platform/sources.lock" "$uboot")
# The one part of the boot chain that is not built here: it sets up the
# memory controller and returns to the boot ROM, which then loads the SPL.
tpl=$(fetch rv1106-ddr "$here/sources.lock" "$ddr")

src=$out/u-boot
rm -rf "$src"; mkdir -p "$src"
tar -xzf "$tarball" -C "$src" --strip-components=1
for patch in "$here"/uboot/*.patch; do
    GIT_CEILING_DIRECTORIES=$out git -C "$src" apply --whitespace=nowarn "$patch"
done
# The device tree is Linux's: take it from the kernel patches, so that there
# is one copy of it. uboot/ adds the -u-boot.dtsi files.
dts=arch/arm/boot/dts/rockchip
for patch in "$here"/kernel/*.patch; do
    grep -q "^+++ b/$dts/rv1106" "$patch" || continue
    GIT_CEILING_DIRECTORIES=$out git -C "$src" apply --whitespace=nowarn -p6 \
        --directory=arch/arm/dts --include='arch/arm/dts/rv1106*' "$patch"
done

build=$out/build
rm -rf "$build"; mkdir -p "$build"
# U-Boot passes -no-integrated-as to clang, so the assembler is binutils'.
# The time stamps in the banner and in u-boot.img follow SOURCE_DATE_EPOCH.
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-0}
umake=(make -C "$src" O="$build" ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- CC=clang
       LD=ld.lld AR=llvm-ar NM=llvm-nm OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump
       STRIP=llvm-strip HOSTCC=clang KCFLAGS=-mtune=cortex-a7 -j"$(nproc)")
"${umake[@]}" picokvm-lite-rv1106_defconfig >/dev/null
"${umake[@]}" ROCKCHIP_TPL="$tpl"

# The boot ROM reads at most this much SPL; mkimage pads to 2 KiB blocks.
spl=$(stat -c %s "$build/spl/u-boot-spl.bin")
if [ "$spl" -gt $((0x28000)) ]; then
    echo "the SPL is $spl bytes, over the 160 KiB the boot ROM loads" >&2; exit 1
fi
# U-Boot is at 8 MiB on the card and partitions start at 16 MiB.
if [ "$(stat -c %s "$build/u-boot-rockchip.bin")" -gt $(((16 << 20) - (64 << 9))) ]; then
    echo "the boot loader image reaches the first partition" >&2; exit 1
fi
(cd "$build" && cp "${outputs[@]}" "$out/")
(cd "$out" && sha256sum "${outputs[@]}" | tee SHA256SUMS)
