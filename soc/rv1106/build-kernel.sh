#!/bin/bash
# Build the Luckfox PicoKVM Lite (RV1106G3) kernel.
#
#   soc/rv1106/build-kernel.sh -o OUT [-l LINUX]
#
#   -o OUT    output directory: new, empty, or one this script made before
#             (it holds .rv1106-build); the kernel tree and build go below it
#   -l LINUX  the pinned Linux release as a tarball that is already here,
#             in place of the download (its SHA-256 is checked all the same)
#
# clang, ld.lld, llvm-* (nanokvm-llvm) and dtc come from PATH, with the
# platform/build.sh prerequisites. Outputs in OUT:
#   zImage, Image, rv1106g3-luckfox-picokvm-lite.dtb,
#   uImage (the Image packed with gzip for U-Boot to unpack, see
#   tools/mkuimage.py),
#   boot.img (Image and the dtb as a FIT for the boot partition of Luckfox's
#   U-Boot, see tools/mkfit.py),
#   modules/ (lib/modules for the root file system),
#   SHA256SUMS (this run's outputs only).
set -eo pipefail

usage() { sed -n 2,19p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out= linux=
while getopts o:l: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        l) linux=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] || usage

# Nothing is deleted below until these hold: OUT is ours, and no input lies
# inside it (or contains it)
marker=.rv1106-build
inside() { [ "$1" = "$2" ] || [[ "$1" == "$2"/* ]]; }
if [ -e "$out" ] && [ ! -e "$out/$marker" ]; then
    [ -d "$out" ] || { echo "$out is not a directory" >&2; exit 1; }
    found=$(find "$out" -mindepth 1 -maxdepth 1 -printf x -quit) ||
        { echo "cannot list $out" >&2; exit 1; }
    [ -z "$found" ] || { echo "$out is not empty and was not made by this script" >&2; exit 1; }
fi
for input in ${linux:+"$linux"} "$repo"; do
    if inside "$input" "$out" || inside "$out" "$input"; then
        echo "$input and the output directory $out overlap" >&2; exit 1
    fi
done
mkdir -p "$out"; touch "$out/$marker"
board=rv1106g3-luckfox-picokvm-lite
rm -f "$out"/{zImage,Image,uImage,"$board.dtb",boot.img,SHA256SUMS}
rm -rf "$out/modules"

# Linux, pinned in platform/sources.lock
read -r _ url sha < <(grep -E '^linux[[:space:]]' "$repo/platform/sources.lock")
tarball=${linux:-$out/${url##*/}}
[ -f "$tarball" ] || curl -fL --retry 3 -o "$tarball" "$url"
echo "$sha  $tarball" | sha256sum -c --quiet

ksrc=$out/linux
rm -rf "$ksrc"; mkdir -p "$ksrc"
tar -xf "$tarball" -C "$ksrc" --strip-components=1
for patch in "$repo"/platform/kernel/*.patch "$here"/kernel/*.patch; do
    GIT_CEILING_DIRECTORIES=$out git -C "$ksrc" apply --whitespace=nowarn "$patch"
done

kout=$out/build
rm -rf "$kout"; mkdir -p "$kout"
# Match the other builds: host Rust and BTF tools would change the resolved
# configuration even though this kernel uses neither.
# KCFLAGS: the kernel sets the instruction set, the compiler the schedule.
# nanokvm-llvm changes the RISC-V and AArch64 backends only: the ARM code
# generator is that of the LLVM release it is built on.
kmake=(make -C "$ksrc" O="$kout" ARCH=arm LLVM=1 -j"$(nproc)" KCFLAGS=-mtune=cortex-a7
       PAHOLE=nkos-no-pahole RUSTC=nkos-no-rustc BINDGEN=nkos-no-bindgen)
cp "$here/kernel/config" "$kout/.config"
"${kmake[@]}" olddefconfig >/dev/null
# The committed config must already be complete. It names the compiler's
# version, so this also fails under another release of Clang.
diff "$here/kernel/config" "$kout/.config"
"${kmake[@]}" zImage modules "rockchip/$board.dtb"
# The modules for the root file system, without the links into this tree.
"${kmake[@]}" INSTALL_MOD_PATH="$out/modules" INSTALL_MOD_STRIP=1 modules_install >/dev/null
rm -f "$out"/modules/lib/modules/*/build "$out"/modules/lib/modules/*/source

cp "$kout/arch/arm/boot/zImage" "$kout/arch/arm/boot/Image" "$out/"
cp "$kout/arch/arm/boot/dts/rockchip/$board.dtb" "$out/$board.dtb"
# Luckfox's U-Boot loads the kernel at 0x8000 and the device tree at 12 MiB:
# the kernel and its bss have to end below that.
end=$(llvm-nm "$kout/vmlinux" | awk '$3 == "_end" { print $1 }')
if [ $((0x$end - 0xc0000000)) -ge $((12 << 20)) ]; then
    echo "the kernel ends at 0x$end, over the device tree of the boot loader" >&2; exit 1
fi
python3 "$here/tools/mkfit.py" "$out/Image" "$out/$board.dtb" "$out/boot.img"
# The same kernel for U-Boot to unpack, which the second entry of the boot
# menu starts. bootm unpacks at most CONFIG_SYS_BOOTM_LEN of the U-Boot here.
if [ "$(stat -c %s "$out/Image")" -gt $((32 << 20)) ]; then
    echo "the kernel is larger than what U-Boot unpacks" >&2; exit 1
fi
python3 "$here/tools/mkuimage.py" "$out/Image" "$out/uImage"
(cd "$out" && sha256sum zImage Image uImage "$board.dtb" boot.img | tee SHA256SUMS)
