#!/bin/bash
# Build the Luckfox PicoKVM Lite (RV1106G3) kernel.
#
#   soc/rv1106/build-kernel.sh -o OUT
#
#   -o OUT    output directory: new, empty, or one this script made before
#             (it holds .rv1106-build); the kernel tree and build go below it
#
# clang, ld.lld, llvm-* (nanokvm-llvm), dtc, fdtput and lz4 come from PATH, with the
# platform/build.sh prerequisites. Outputs in OUT:
#   zImage, Image, rv1106g3-luckfox-picokvm-lite.dtb,
#   boot/ (the boot image of nanokvm-kernel, as the SG2002's: boot.sd as a
#   template, the device tree and their hashes, platform/boot),
#   boot.img (Image and the dtb as a FIT for the boot partition of Luckfox's
#   U-Boot, see tools/mkfit.py; for bringing up a board, no package has it),
#   modules/ (lib/modules for nanokvm-kmod),
#   kernel.release and SHA256SUMS (this run's outputs only).
set -eo pipefail

usage() { sed -n 2,18p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out=
while getopts o: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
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
if inside "$repo" "$out" || inside "$out" "$repo"; then
    echo "$repo and the output directory $out overlap" >&2; exit 1
fi
mkdir -p "$out"; touch "$out/$marker"
board=rv1106g3-luckfox-picokvm-lite
rm -f "$out"/{zImage,Image,"$board.dtb",boot.img,kernel.release,SHA256SUMS}
rm -rf "$out/modules" "$out/boot"

chip=rv1106
source "$repo/platform/chip/functions.sh"
fetch linux

ksrc=$out/linux
rm -rf "$ksrc"; mkdir -p "$ksrc"
tar -xf "$(archive linux)" -C "$ksrc" --strip-components=1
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

# The boot image of the package. Our U-Boot unpacks at most CONFIG_SYS_BOOTM_LEN.
if [ "$(stat -c %s "$out/Image")" -gt $((32 << 20)) ]; then
    echo "the kernel is larger than what U-Boot unpacks" >&2; exit 1
fi
fit=$out/fit profile=picokvm-lite
rm -rf "$fit"; mkdir -p "$fit"/{dtb,sd}
dtb=$fit/dtb/$profile.dtb
cp "$out/$board.dtb" "$dtb"
# The card is mmcblk0, as on the other boards: all their tools name it so. In
# the kernel's own tree it is the second controller, which the boot loader of
# Luckfox's system names on its command line.
emmc=$(fdtget -t s "$dtb" /aliases mmc0) card=$(fdtget -t s "$dtb" /aliases mmc1)
fdtput -t s "$dtb" /aliases mmc0 "$card"
fdtput -t s "$dtb" /aliases mmc1 "$emmc"
# The command line is in the device tree, not in U-Boot, which no update of the packages touches.
fdtput -t s "$dtb" /chosen bootargs "root=/dev/mmcblk0p2 rootfstype=f2fs rootwait rw console=ttyS2,115200"
# One size, so that the next kernel's device tree has the same place in the
# image, and room for what U-Boot adds.
dtc -q -I dtb -O dtb -S 65536 -o "$dtb.pad" "$dtb"
mv "$dtb.pad" "$dtb"
[ "$(stat -c %s "$dtb")" = 65536 ]
lz4 -q -f -12 "$out/Image" "$fit/Image.lz4"
python3 "$repo/platform/boot/boot-image.py" --arch arm --load 0x8000 "$fit/Image.lz4" "$dtb" "$fit/sd/$profile.sd"
# U-Boot loads it at 64 MiB and unpacks the kernel to the start of the memory.
[ "$(stat -c %s "$fit/sd/$profile.sd")" -lt $((16 << 20)) ]
python3 "$repo/platform/boot/fit-layout.py" "$fit/sd" "$fit/dtb" "$out/boot"
install -m 0644 "$repo/platform/boot/compose-fit" "$out/boot/compose-fit"
# Every U-Boot here tries boot.once a single time (nkos-safe-update, can_try_kernel).
: > "$out/boot/boot.once"
cp "$kout/include/config/kernel.release" "$out/boot/kernel.release"
cp "$out/boot/kernel.release" "$out/kernel.release"
(cd "$out" && sha256sum zImage Image "$board.dtb" boot.img kernel.release boot/* | tee SHA256SUMS)
