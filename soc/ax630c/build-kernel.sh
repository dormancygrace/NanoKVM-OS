#!/bin/bash
# Build Linux for the NanoKVM Pro (AX630C). build-modules.sh adds the Wi-Fi driver and build-fit.sh makes the images of
# the boot partitions.
#
#   soc/ax630c/build-kernel.sh -o OUT
#
#   -o OUT      output directory: new, empty, or one this script made before
#               (it holds .ax630c-build); the kernel tree and build go below it
#
# clang, ld.lld and llvm-* (nanokvm-llvm) come from PATH, with the
# platform/build.sh prerequisites. Outputs in OUT:
#   Image, ax630c-nanokvm-pro-stock.dtb, kernel.release,
#   modules/ (the kernel's modules), linux/ and build/ (the trees, for other modules),
#   SHA256SUMS (this run's outputs only).
set -eo pipefail

usage() { sed -n 2,15p "$0"; exit 2; }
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
marker=.ax630c-build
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
rm -f "$out"/{Image,ax630c-nanokvm-pro-stock.dtb,kernel.release,SHA256SUMS}
rm -rf "$out/modules"

chip=ax630c
source "$here/../../platform/chip/functions.sh"
fetch linux
ksrc=$out/linux kout=$out/build
rm -rf "$ksrc"; mkdir -p "$ksrc"
tar -xf "$(archive linux)" -C "$ksrc" --strip-components=1
for patch in "$repo"/platform/kernel/*.patch "$here"/kernel/*.patch; do
    GIT_CEILING_DIRECTORIES=$out git -C "$ksrc" apply --whitespace=nowarn "$patch"
done

# Build in-tree so export trimming keeps the symbols the module imports.
. "$here/npu-source.sh"
cp "$out/npu/kernel/ax620e-npu.c" "$ksrc/drivers/misc/"
cp "$here/rootfs/ax630c-transform.h" "$ksrc/drivers/media/platform/axera/"
cp "$repo/platform/hwcrypto.h" "$ksrc/drivers/crypto/axera/"

# Every build has a release name, and so a module directory, of its own: the
# modules of two kernels are installed side by side during an update. The same
# inputs give the same name and the same files, and the package stays as it is.
build_id=$({
    clang --version
    grep -hE '^(linux|axera-npu)[[:space:]]' "$repo/platform/sources.lock" "$here/sources.lock"
    cat "$0" "$here/kernel-make.sh" "$repo"/platform/kernel/*.patch "$here"/kernel/* "$here/rootfs/ax630c-transform.h" \
        "$repo/platform/hwcrypto.h"
} | sha256sum | cut -c1-8)

rm -rf "$kout"; mkdir -p "$kout"
cp "$here/kernel/config" "$kout/.config"
# Keep kernel exports used by the external AIC8801 modules.
cp "$here/kernel/ksyms-keep.txt" "$ksrc/nanokvm-ksyms-keep.txt"
. "$here/kernel-make.sh"
kmake+=(LOCALVERSION="-$build_id")
"${kmake[@]}" olddefconfig >/dev/null
# the committed config must already be complete
diff "$here/kernel/config" "$kout/.config"
"${kmake[@]}" Image modules axera/ax630c-nanokvm-pro-stock.dtb
# The modules for the root file system, without the links into this tree.
"${kmake[@]}" INSTALL_MOD_PATH="$out/modules" INSTALL_MOD_STRIP=1 modules_install >/dev/null
rm -f "$out"/modules/lib/modules/*/build "$out"/modules/lib/modules/*/source

cp "$kout/arch/arm64/boot/Image" "$out/Image"
cp "$kout/arch/arm64/boot/dts/axera/ax630c-nanokvm-pro-stock.dtb" "$out/"
cat "$kout/include/config/kernel.release" > "$out/kernel.release"
(cd "$out" && sha256sum Image ax630c-nanokvm-pro-stock.dtb kernel.release | tee SHA256SUMS)
