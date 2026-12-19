#!/bin/bash
# Build the NanoKVM Pro (AX630C) boot chain below U-Boot: the first-stage
# loader the boot ROM runs, its DDR-init partition and TF-A.
#
#   soc/ax630c/build-boot.sh -o OUT
#
#   -o OUT      output directory: new, empty, or one this script made before
#               (it holds .ax630c-boot); downloads, trees and builds go below it
#
# Everything comes from soc/ax630c/sources.lock: the Arm GNU toolchain and the
# pinned paths of Sipeed's AX620E SDK, whose development key signs the images
# (the boot ROM of the board checks no key). Needs curl, git, make, python3 and
# openssl. Outputs in OUT:
#   spl.img (256 KiB, both copies the ROM reads), ddrinit.img, atf.img,
#   SHA256SUMS (this run's outputs only).
set -eo pipefail

usage() { sed -n 2,16p "$0"; exit 2; }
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

# Nothing is deleted below until these hold: OUT is ours, and the repository
# does not lie inside it (or contain it)
marker=.ax630c-boot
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
outputs=(spl.img ddrinit.img atf.img)
rm -f "${outputs[@]/#/$out/}" "$out/SHA256SUMS"

# The fetch and unpack functions of platform/build.sh, on this SoC's lock file
eval "$(bash "$repo/platform/build.sh" -o "$out" component-functions)"
dl=$out/downloads
lock_files() { locks=("$repo/soc/ax630c/sources.lock"); }
lock_files
fetch arm-gnu-aarch64-elf ax620e-sdk tf-a

read -r _ url _ < <(grep -E '^arm-gnu-aarch64-elf[[:space:]]' "$repo/soc/ax630c/sources.lock")
gnu=$out/arm-gnu
rm -rf "$gnu"; mkdir -p "$gnu"
tar -xJf "$dl/${url##*/}" -C "$gnu" --strip-components=1
cross=$gnu/bin/aarch64-none-elf-

sdk=$out/sdk
rm -rf "$sdk"; mkdir -p "$sdk"
tar -xf "$dl/ax620e-sdk.tar" -C "$sdk"
key=$sdk/tools/imgsign/private.pem
project=AX630C_emmc_arm64_k419_sipeed_nanokvm
jobs=$(nproc)

# The project's memory map and the stock layout's partition bases, as the
# SDK's own build reads them (the layout with the OP-TEE partitions)
eval "$(make -s -f - p=$project HOME_PATH="$sdk" BUILD_PATH="$sdk/build" <<'EOF'
include $(BUILD_PATH)/config.mak
all:
	@echo atf_addr=$(ATF_IMG_ADDR) atf_size=$(ATF_IMG_PKG_SIZE)
	@echo dtb_a=$(DTB_A_HEADER_FLASH_BASE) dtb_b=$(DTB_B_HEADER_FLASH_BASE)
	@echo kernel_a=$(KERNEL_A_HEADER_FLASH_BASE) kernel_b=$(KERNEL_B_HEADER_FLASH_BASE)
EOF
)"
for v in atf_addr atf_size dtb_a dtb_b kernel_a kernel_b; do
    [[ ${!v} =~ ^0x[0-9a-fA-F]+$ ]] || { echo "the SDK's project gives no $v" >&2; exit 1; }
done

# First stage, without OP-TEE: it loads TF-A and U-Boot only. Leaving OP-TEE
# out of the SDK's project also drops its partitions from the SDK's layout, so
# the partitions behind them keep their stock bases here. GCC 15 defaults to
# C23, where the loader's own bool clashes, and warns on its fixed-address
# register pointers, which -Werror turns into errors. The boot ROM loads the
# security engine firmware from the loader's image into the engine.
make -C "$sdk/boot/bl1/spl" -j"$jobs" p=$project CONFIG_PROJECT=AX620E_CFG CROSS="$cross" \
    CC="${cross}gcc -std=gnu11 --param=min-pagesize=0" SUPPORT_OPTEE=FALSE \
    DTB_A_HEADER_FLASH_BASE="$dtb_a" DTB_B_HEADER_FLASH_BASE="$dtb_b" \
    KERNEL_A_HEADER_FLASH_BASE="$kernel_a" KERNEL_B_HEADER_FLASH_BASE="$kernel_b" >/dev/null
spl=$sdk/boot/bl1/spl/spl_$project.bin
python3 "$here/tools/axpack.py" spl "$spl" "$out/spl.img" --key "$key" \
    --fw "$sdk/build/tools/imgsign/eip_ax620e.bin"
python3 "$here/tools/axpack.py" ddrinit "$out/ddrinit.img" --key "$key"

# TF-A BL31 from upstream with the platform in boot/tf-a/: no secure payload
# dispatcher, since no trusted OS runs. The memory map is the SDK's; the
# platform states it, and the build checks it against the SDK's project.
read -r _ url _ < <(grep -E '^tf-a[[:space:]]' "$repo/soc/ax630c/sources.lock")
atf=$out/tf-a
rm -rf "$atf" "$out/build/atf"; mkdir -p "$atf"
tar -xzf "$dl/${url##*/}" -C "$atf" --strip-components=1
for patch in "$here"/boot/tf-a/*.patch; do
    GIT_CEILING_DIRECTORIES=$out git -C "$atf" apply --whitespace=nowarn "$patch"
done
def=$atf/plat/axera/ax630c/include/platform_def.h
for v in "BL31_BASE:$atf_addr" "BL31_SIZE:$atf_size"; do
    got=$(sed -nE "s/^#define ${v%%:*}[[:space:]]+UL\((0x[0-9a-fA-F]+)\)$/\1/p" "$def")
    [ -n "$got" ] && (( got == ${v#*:} )) ||
        { echo "${v%%:*} is ${got:-missing} in $def, the SDK's project says ${v#*:}" >&2; exit 1; }
done
# The empty timestamp keeps the build time out of the image.
make -C "$atf" -j"$jobs" ARCH=aarch64 PLAT=ax630c DEBUG=0 LOG_LEVEL=10 CROSS_COMPILE="$cross" \
    BUILD_MESSAGE_TIMESTAMP='""' BUILD_BASE="$out/build/atf" bl31 >/dev/null
python3 "$here/tools/axpack.py" pack "$out/build/atf/ax630c/release/bl31.bin" "$out/atf.gz" >/dev/null
python3 "$here/tools/axpack.py" sign "$out/atf.gz" "$out/atf.img" --key "$key" >/dev/null
rm -f "$out/atf.gz"

# The partition it goes to: atf, 256 KiB (the stock layout)
size=$(stat -c %s "$out/atf.img")
[ "$size" -le 262144 ] || { echo "atf.img: $size bytes, its partition holds 262144" >&2; exit 1; }
(cd "$out" && sha256sum "${outputs[@]}" | tee SHA256SUMS)
