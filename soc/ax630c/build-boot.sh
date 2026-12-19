#!/bin/bash
# Build the NanoKVM Pro (AX630C) boot chain below U-Boot: the first-stage
# loader the boot ROM runs, its DDR-init partition, TF-A and OP-TEE.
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
#   optee.img, SHA256SUMS (this run's outputs only).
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
outputs=(spl.img ddrinit.img atf.img optee.img)
rm -f "${outputs[@]/#/$out/}" "$out/SHA256SUMS"

# The fetch and unpack functions of platform/build.sh, on this SoC's lock file
eval "$(bash "$repo/platform/build.sh" -o "$out" component-functions)"
dl=$out/downloads
lock_files() { locks=("$repo/soc/ax630c/sources.lock"); }
lock_files
fetch arm-gnu-aarch64-elf ax620e-sdk

read -r _ url _ < <(grep -E '^arm-gnu-aarch64-elf[[:space:]]' "$repo/soc/ax630c/sources.lock")
gnu=$out/arm-gnu
rm -rf "$gnu"; mkdir -p "$gnu"
tar -xJf "$dl/${url##*/}" -C "$gnu" --strip-components=1
cross=$gnu/bin/aarch64-none-elf-

sdk=$out/sdk
rm -rf "$sdk"; mkdir -p "$sdk"
tar -xf "$dl/ax620e-sdk.tar" -C "$sdk"
for patch in "$here"/boot/optee/*.patch; do
    GIT_CEILING_DIRECTORIES=$out git -C "$sdk/boot/optee/optee_os-3.21.0" apply --whitespace=nowarn "$patch"
done
key=$sdk/tools/imgsign/private.pem
project=AX630C_emmc_arm64_k419_sipeed_nanokvm
jobs=$(nproc)

# The project's memory map, as the SDK's own build reads it
eval "$(make -s -f - p=$project HOME_PATH="$sdk" BUILD_PATH="$sdk/build" <<'EOF'
include $(BUILD_PATH)/config.mak
all:
	@echo dram=$(SYS_DRAM_BASE) atf_addr=$(ATF_IMG_ADDR) atf_size=$(ATF_IMG_PKG_SIZE)
	@echo optee_addr=$(OPTEE_IMAGE_ADDR) optee_reserved=$(OPTEE_RESERVED_SIZE) optee_shmem=$(OPTEE_SHMEM_SIZE)
EOF
)"
for v in dram atf_addr atf_size optee_addr optee_reserved optee_shmem; do
    [[ ${!v} =~ ^0x[0-9a-fA-F]+$ ]] || { echo "the SDK's project gives no $v" >&2; exit 1; }
done

# First stage. GCC 15 defaults to C23, where the loader's own bool clashes, and
# warns on its fixed-address register pointers, which -Werror turns into errors.
make -C "$sdk/boot/bl1/spl" -j"$jobs" p=$project CONFIG_PROJECT=AX620E_CFG CROSS="$cross" \
    CC="${cross}gcc -std=gnu11 --param=min-pagesize=0" >/dev/null
spl=$sdk/boot/bl1/spl/spl_$project.bin
python3 "$here/tools/axpack.py" spl "$spl" "$out/spl.img" --key "$key"
python3 "$here/tools/axpack.py" ddrinit "$out/ddrinit.img" --key "$key"

# TF-A BL31 with the OP-TEE dispatcher and the firewall OP-TEE expects. Its
# one RWX segment is the platform's; the linker flag comes through the
# environment, which the Makefile adds to its own flags (on the command line
# it would replace them, --gc-sections included).
atf=$sdk/boot/atf/arm-trusted-firmware-2.7
TF_LDFLAGS=--no-warn-rwx-segments \
make -C "$atf" -j"$jobs" ARCH=aarch64 PLAT=ax620e SPD=opteed DEBUG=0 CROSS_COMPILE="$cross" \
    BUILD_BASE="$out/build/atf" \
    EXT_CFLAGS="-DFIREWALL_IS_ENABLED -DOPTEE_BOOT -DOPTEE_IMAGE_ADDR=$optee_addr \
        -DOPTEE_RESERVED_SIZE=$optee_reserved -DOPTEE_SHMEM_SIZE=$optee_shmem \
        -DDDR_START_ADDR=$dram -DATF_IMG_ADDR=$atf_addr -DATF_IMG_PKG_SIZE=$atf_size" \
    bl31 >/dev/null
python3 "$here/tools/axpack.py" pack "$out/build/atf/ax620e/release/bl31.bin" "$out/atf.gz" >/dev/null
python3 "$here/tools/axpack.py" sign "$out/atf.gz" "$out/atf.img" --key "$key" >/dev/null

# OP-TEE without the drivers under Axera's proprietary licence: the cipher
# engine and the eFuse (no hardware unique key, as on boards without one)
make -C "$sdk/boot/optee/optee_os-3.21.0" -j"$jobs" PLATFORM=axera-ax620e CFG_ARM64_core=y \
    CROSS_COMPILE="$cross" CROSS_COMPILE64="$cross" O="$out/build/optee" CFG_TEE_CORE_LOG_LEVEL=1 \
    CFG_AXERA_CIPHER=n CFG_AX_EFUSE=n PLAT_OPTEE_ADDR_START="$optee_addr" \
    PLAT_OPTEE_SHMEM_SIZE="$optee_shmem" PLAT_OPTEE_RESERVED_SIZE="$optee_reserved" >/dev/null
python3 "$here/tools/axpack.py" pack "$out/build/optee/core/tee-pager_v2.bin" "$out/optee.gz" >/dev/null
python3 "$here/tools/axpack.py" sign "$out/optee.gz" "$out/optee.img" --key "$key" >/dev/null
rm -f "$out/atf.gz" "$out/optee.gz"

# The partitions they go to: atf 256 KiB, optee 1 MiB (the stock layout)
for f in atf:262144 optee:1048576; do
    size=$(stat -c %s "$out/${f%:*}.img")
    [ "$size" -le "${f#*:}" ] || { echo "${f%:*}.img: $size bytes, its partition holds ${f#*:}" >&2; exit 1; }
done
(cd "$out" && sha256sum "${outputs[@]}" | tee SHA256SUMS)
