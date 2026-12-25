#!/bin/bash
# Build the NanoKVM Pro (AX630C) boot chain below U-Boot: the first-stage
# loader the boot ROM runs, its DDR-init partition, TF-A and OP-TEE.
#
#   soc/ax630c/build-boot.sh -o OUT
#
#   -o OUT      output directory: new, empty, or one this script made before
#               (it holds .ax630c-boot); downloads, trees and builds go below it
#
# Use LLVM from PATH. soc/ax630c/sources.lock pins upstream TF-A,
# OP-TEE and selected paths of Sipeed's AX620E SDK, whose development key signs the images
# (the boot ROM of the board checks no key). Needs curl, git, make, python3 and
# openssl. Outputs in OUT:
#   spl.img (256 KiB, both copies the ROM reads), spl-sd.img (the same for a
#   card), ddrinit.img, atf.img, optee.img, SHA256SUMS (this run's outputs only).
set -eo pipefail

usage() { sed -n 2,17p "$0"; exit 2; }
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
outputs=(spl.img spl-sd.img ddrinit.img atf.img optee.img)
rm -f "${outputs[@]/#/$out/}" "$out/SHA256SUMS"

chip=ax630c
source "$here/../../platform/chip/functions.sh"
# OP-TEE writes its build time into the version string.
export SOURCE_DATE_EPOCH=${uboot_epoch:?}
fetch ax620e-sdk tf-a optee-os

# The same compiler as the system.
source "$repo/platform/llvm/release"
for tool in clang ld.lld llvm-objcopy llvm-objdump llvm-nm llvm-ar llvm-readelf; do
    version=$("$tool" --version)
    [[ -n "$LLVM_VERSION" && " ${version//$'\n'/ } " == *" $LLVM_VERSION "* ]] ||
        { echo "expected NanoKVM LLVM $LLVM_VERSION for $tool" >&2; exit 1; }
done

sdk=$out/sdk
rm -rf "$sdk"; mkdir -p "$sdk"
tar -xf "$dl/ax620e-sdk.tar" -C "$sdk"
sdk_version=$(sed -n 's/^# SDK_VERSION=//p' "$here/sources.lock")
check_present 'AX620E SDK version differs from sources.lock' -Fx "SDK_VERSION=${sdk_version:?}" "$sdk/build/version.mak"
key=$sdk/tools/imgsign/private.pem
project=AX630C_emmc_arm64_k419_sipeed_nanokvm
jobs=$(nproc)

# The project's memory map and the stock layout's partition bases, as the
# SDK's own build reads them (the layout with the OP-TEE partitions)
eval "$(make -s -f - p=$project HOME_PATH="$sdk" BUILD_PATH="$sdk/build" <<'EOF'
include $(BUILD_PATH)/config.mak
all:
	@echo atf_addr=$(ATF_IMG_ADDR) atf_size=$(ATF_IMG_PKG_SIZE)
	@echo tee=$(OPTEE_IMAGE_ADDR) reserved=$(OPTEE_RESERVED_SIZE) shm=$(OPTEE_SHMEM_SIZE)
EOF
)"
(( tee == 0x44200000 && reserved == 0x2000000 && shm == 0x200000 )) ||
    { echo "unexpected SDK OP-TEE memory layout" >&2; exit 1; }
for v in atf_addr atf_size tee reserved shm; do
    [[ ${!v} =~ ^0x[0-9a-fA-F]+$ ]] || { echo "the SDK's project gives no $v" >&2; exit 1; }
done

# DIR IMAGE: build the first-stage loader from a tree of the SDK's boot/bl1.
build_spl() {
    local bl1=$1 spl symbols sym value size _start _bss_start _bss_end stack_bottom stack_top
    # The SDK declares .stack without ELF flags. LLD then places it at zero.
    # Reserve writable NOBITS memory and check the result before packing it.
    sed -i 's/\.section \.stack$/.section .stack,"aw",%nobits/' "$bl1/board/arch/arm64/stack.S"
    # A 32-bit physical address must be zero-extended for the branch.
    sed -i 's/"mov x0,%0/"mov w0,%w0/' "$bl1/spl/spl_main.c"
    # Only the SD configuration reads this variable.
    sed -i 's/static char \*boot_image_file;/static char *boot_image_file __attribute__((unused));/' "$bl1/core/boot/boot.c"
    # Drop the compile-time strip option and the unused GCC runtime.
    sed -i 's/ -s / /g; s/ -L $(shell dirname .* -lgcc$//' "$bl1/spl/Makefile"
    make -C "$bl1/spl" -j"$jobs" p=$project CONFIG_PROJECT=AX620E_CFG SUPPORT_OPTEE=TRUE \
        CC="clang --target=aarch64-none-elf -mtune=ax630c -std=gnu11" LD=ld.lld OBJCOPY=llvm-objcopy \
        OBJDUMP=llvm-objdump >/dev/null
    spl=$bl1/spl/spl_$project.bin
    symbols=$(llvm-nm "${spl%.bin}.axf")
    for sym in _start _bss_start _bss_end stack_bottom stack_top; do
        value=$(awk -v sym="$sym" '$3 == sym {print $1}' <<< "$symbols")
        [[ $value =~ ^[0-9a-fA-F]+$ ]] || { echo "missing SPL symbol $sym" >&2; exit 1; }
        printf -v "$sym" '%d' "0x$value"
    done
    size=$(stat -c %s "$spl")
    (( _start == 0x03000400 && _start + size <= _bss_start &&
       _bss_start <= _bss_end && _bss_end <= stack_bottom &&
       stack_top == stack_bottom + 4096 && stack_top % 16 == 0 && stack_top <= 0x03010000 )) ||
        { echo "invalid SPL load, BSS or stack address" >&2; exit 1; }
    python3 "$here/tools/axpack.py" spl "$spl" "$2" --key "$key" \
        --fw "$sdk/build/tools/imgsign/eip_ax620e.bin"
}
# The one for a card is a second tree, so the eMMC's stays as it is.
cp -r "$sdk/boot/bl1" "$sdk/boot/bl1-sd"
GIT_CEILING_DIRECTORIES=$out git -C "$sdk/boot/bl1-sd" apply --whitespace=nowarn "$here/boot/spl/sd.patch"
build_spl "$sdk/boot/bl1" "$out/spl.img"
build_spl "$sdk/boot/bl1-sd" "$out/spl-sd.img"
python3 "$here/tools/axpack.py" ddrinit "$out/ddrinit.img" --key "$key"

# BL31 dispatches secure calls to BL32.
atf=$out/tf-a
rm -rf "$atf" "$out/build/atf"; mkdir -p "$atf"
tar -xzf "$(archive tf-a)" -C "$atf" --strip-components=1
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
CFLAGS=-mtune=ax630c make -C "$atf" -j"$jobs" ARCH=aarch64 PLAT=ax630c SPD=opteed DEBUG=0 LOG_LEVEL=10 \
    CC=clang LD=ld.lld AR=llvm-ar OC=llvm-objcopy OD=llvm-objdump NM=llvm-nm \
    BUILD_MESSAGE_TIMESTAMP='""' BUILD_BASE="$out/build/atf" bl31 >/dev/null
python3 "$here/tools/axpack.py" pack "$out/build/atf/ax630c/release/bl31.bin" "$out/atf.gz" >/dev/null
python3 "$here/tools/axpack.py" sign "$out/atf.gz" "$out/atf.img" --key "$key" >/dev/null
rm -f "$out/atf.gz"

# Unpaged BL32 at the SDK's fixed load address.
release=$(basename "$(archive optee-os)")
os=$out/optee
rm -rf "$os" "$out/build/optee"; mkdir -p "$os"
tar -xzf "$(archive optee-os)" -C "$os" --strip-components=1
plat=$os/core/arch/arm/plat-ax630c
mkdir "$plat"
cp "$here"/boot/optee/* "$sdk/build/tools/imgsign/eip_ax620e.bin" "$plat/"
make -C "$os" -j"$jobs" PLATFORM=ax630c COMPILER=clang CROSS_COMPILE=aarch64-none-elf- CROSS_COMPILE64=aarch64-none-elf- \
    O="$out/build/optee" TEE_IMPL_VERSION="${release%.tar.gz}" CFG_TEE_CORE_LOG_LEVEL=1 >/dev/null
core=$out/build/optee/core
entry=$(llvm-readelf -h "$core/tee.elf" | awk '/Entry point address/ {print $NF}')
(( entry == tee )) && [ ! -s "$core/tee-pageable_v2.bin" ] ||
    { echo "unexpected BL32 entry or pageable payload" >&2; exit 1; }
python3 "$here/tools/axpack.py" pack "$core/tee-pager_v2.bin" "$out/optee.gz" >/dev/null
python3 "$here/tools/axpack.py" sign "$out/optee.gz" "$out/optee.img" --key "$key" >/dev/null
rm -f "$out/optee.gz"
for spec in atf:262144 optee:1048576; do
    img=$out/${spec%:*}.img
    [ "$(stat -c %s "$img")" -le "${spec#*:}" ] ||
        { echo "$img exceeds its partition" >&2; exit 1; }
done
(cd "$out" && sha256sum "${outputs[@]}" | tee SHA256SUMS)
