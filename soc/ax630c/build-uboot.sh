#!/bin/bash
# Build U-Boot for the NanoKVM Pro (AX630C) and its uboot partition image.
#
#   soc/ax630c/build-uboot.sh -o OUT [-k KEY]
#
#   -o OUT      output directory: new, empty, or one this script made before
#               (it holds .ax630c-uboot); the U-Boot tree and build go below it
#   -k KEY      RSA-2048 key for the image header (the SDK's
#               imgsign/private.pem); without it only the unsigned GZIPD
#               payload is written
#
# Requires nanokvm-llvm and binutils-aarch64-linux-gnu on PATH. Outputs in OUT:
#   u-boot.bin, uboot.gz (GZIPD payload), uboot.img (signed, with -k),
#   SHA256SUMS (this run's outputs only).
set -eo pipefail

usage() { sed -n 2,15p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out= key=
while getopts o:k: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        k) key=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] || usage

# Nothing is deleted below until these hold: OUT is ours, and no input lies
# inside it (or contains it)
marker=.ax630c-uboot
inside() { [ "$1" = "$2" ] || [[ "$1" == "$2"/* ]]; }
if [ -e "$out" ] && [ ! -e "$out/$marker" ]; then
    [ -d "$out" ] || { echo "$out is not a directory" >&2; exit 1; }
    found=$(find "$out" -mindepth 1 -maxdepth 1 -printf x -quit) ||
        { echo "cannot list $out" >&2; exit 1; }
    [ -z "$found" ] || { echo "$out is not empty and was not made by this script" >&2; exit 1; }
fi
for input in ${key:+"$key"} "$repo"; do
    if inside "$input" "$out" || inside "$out" "$input"; then
        echo "$input and the output directory $out overlap" >&2; exit 1
    fi
done
mkdir -p "$out"; touch "$out/$marker"
rm -f "$out"/{u-boot.bin,uboot.gz,uboot.img,SHA256SUMS}

# U-Boot, pinned in platform/sources.lock
read -r _ url sha < <(grep -E '^u-boot[[:space:]]' "$repo/platform/sources.lock")
tarball=$out/u-boot-${url##*/}
# Only a complete, verified download is reusable after an interrupted build.
if ! echo "$sha  $tarball" | sha256sum -c --status 2>/dev/null; then
    curl -fL --retry 3 -o "$tarball.part" "$url"
    echo "$sha  $tarball.part" | sha256sum -c --quiet
    mv -f "$tarball.part" "$tarball"
fi

src=$out/u-boot
rm -rf "$src"; mkdir -p "$src"
tar -xzf "$tarball" -C "$src" --strip-components=1
for patch in "$here"/uboot/*.patch; do
    GIT_CEILING_DIRECTORIES=$out git -C "$src" apply --whitespace=nowarn "$patch"
done

od -An -v -tu1 "$here/display/boot-logo.rgb565" | tr -s " " | sed "s/^ //;s/ /,/g;s/$/,/" > "$src/board/axera/ax630c/boot-logo.h"

# The build time in the version string, as for the SG2002.
eval "$(bash "$repo/platform/build.sh" -o "$out" component-functions | grep '^declare -- uboot_epoch=')"
export SOURCE_DATE_EPOCH=${uboot_epoch:?}
build=$out/build
rm -rf "$build"; mkdir -p "$build"
# U-Boot passes -no-integrated-as to clang and locates the assembler via
# aarch64-linux-gnu-elfedit, so both tools must be on PATH.
make="make -C $src O=$build ARCH=arm CROSS_COMPILE=aarch64-linux-gnu- CC=clang
      LD=ld.lld AR=llvm-ar NM=llvm-nm OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump
      STRIP=llvm-strip HOSTCC=clang KCFLAGS=-mtune=ax630c -j$(nproc)"
$make ax630c_nanokvm_pro_defconfig >/dev/null
$make
cp "$build/u-boot.bin" "$out/u-boot.bin"

axpack=$here/tools/axpack.py
outputs=(u-boot.bin uboot.gz)
python3 "$axpack" pack "$out/u-boot.bin" "$out/uboot.gz"
if [ -n "$key" ]; then
    python3 "$axpack" sign "$out/uboot.gz" "$out/uboot.img" --key "$key"
    outputs+=(uboot.img)
fi
(cd "$out" && sha256sum "${outputs[@]}" | tee SHA256SUMS)
