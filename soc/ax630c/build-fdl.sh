#!/bin/bash
# Build the two download agents of the NanoKVM Pro (AX630C) for the boot ROM's
# USB download mode (AXDL): FDL1, which the ROM runs from on-chip memory and
# which sets up DDR, and FDL2, the SDK's U-Boot 2020.04, which takes the
# partition table and writes the eMMC.
#
#   soc/ax630c/build-fdl.sh -o OUT
#
#   -o OUT      output directory: new, empty, or one this script made before
#               (it holds .ax630c-fdl); downloads, trees and builds go below it
#
# Use LLVM from PATH, with binutils-aarch64-linux-gnu, bison and flex for
# U-Boot. soc/ax630c/sources.lock pins the paths of Sipeed's AX620E SDK, whose
# development key signs both agents (the boot ROM of the board checks no key).
# Needs curl, git, make, python3 and openssl. Outputs in OUT:
#   fdl1.img, fdl2.img, eip.bin (the security engine firmware, which the host
#   tool sends before FDL1), SHA256SUMS (this run's outputs only).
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
marker=.ax630c-fdl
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
outputs=(fdl1.img fdl2.img eip.bin)
rm -f "${outputs[@]/#/$out/}" "$out/SHA256SUMS"

# The fetch and unpack functions of platform/build.sh, on this SoC's lock file
eval "$(bash "$repo/platform/build.sh" -o "$out" component-functions)"
dl=$out/downloads
lock_files() { locks=("$repo/soc/ax630c/sources.lock"); }
lock_files
# The agents come from the SDK revision of the first-stage loader.
read -r _ _ sdk_pin _ <<< "$(lock ax620e-sdk)"
read -r _ _ fdl_pin _ <<< "$(lock ax620e-fdl)"
[ -n "$sdk_pin" ] && [ "$sdk_pin" = "$fdl_pin" ] ||
    { echo "ax620e-sdk and ax620e-fdl pin different SDK revisions" >&2; exit 1; }
fetch ax620e-sdk ax620e-fdl

source "$repo/soc/sg2002/llvm/release"
if [[ -n ${LLVM_ROOT:-} ]]; then
    export PATH="$LLVM_ROOT/bin:$PATH"
fi
for tool in clang ld.lld llvm-objcopy llvm-objdump llvm-nm llvm-readelf; do
    version=$("$tool" --version)
    [[ -n "$LLVM_VERSION" && " ${version//$'\n'/ } " == *" $LLVM_VERSION "* ]] ||
        { echo "expected NanoKVM LLVM $LLVM_VERSION for $tool" >&2; exit 1; }
done

sdk=$out/sdk
rm -rf "$sdk"; mkdir -p "$sdk"
tar -xf "$dl/ax620e-sdk.tar" -C "$sdk"
tar -xf "$dl/ax620e-fdl.tar" -C "$sdk"
sdk_version=$(sed -n 's/^# SDK_VERSION=//p' "$here/sources.lock")
[[ -n "$sdk_version" ]] && grep -Fxq "SDK_VERSION=$sdk_version" "$sdk/build/version.mak" ||
    { echo "AX620E SDK version differs from sources.lock" >&2; exit 1; }
key=$sdk/tools/imgsign/private.pem
eip=$sdk/build/tools/imgsign/eip_ax620e.bin
project=AX630C_emmc_arm64_k419_sipeed_nanokvm
jobs=$(nproc)
axpack=$here/tools/axpack.py

# Where FDL1 puts FDL2, as the SDK's own build reads it
eval "$(make -s -f - p=$project HOME_PATH="$sdk" BUILD_PATH="$sdk/build" <<'EOF'
include $(BUILD_PATH)/config.mak
all:
	@echo fdl2_base=$(UBOOT_IMG_HEADER_BASE)
EOF
)"
[[ $fdl2_base =~ ^0x[0-9a-fA-F]+$ ]] && (( fdl2_base == 0x5C000000 )) ||
    { echo "the SDK loads FDL2 at ${fdl2_base:-no address}, tools/axp.py names 0x5C000000" >&2; exit 1; }

# FDL1 is the first-stage loader's tree with the download protocol in place of
# the boot code: the changes for LLD and Clang are those of build-boot.sh.
bl1=$sdk/boot/bl1
sed -i 's/\.section \.stack$/.section .stack,"aw",%nobits/' "$bl1/board/arch/arm64/stack.S"
# A 32-bit physical address must be zero-extended for the branch.
sed -i 's/"mov x0,%0/"mov w0,%w0/' "$bl1/core/fdl/fdl_engine.c"
# For an unknown transfer mode the SPI slave driver writes a variable it
# never set; Clang refuses that. Start from the register's value.
sed -i 's/^\tu32 cr0;$/\tu32 cr0 = dw_slv_read(DW_SPI_CTRL0);/' "$bl1/driver/spi/dw_spi_slv.c"
grep -q 'cr0 = dw_slv_read(DW_SPI_CTRL0);$' "$bl1/driver/spi/dw_spi_slv.c" &&
    grep -q '"mov w0,%w0' "$bl1/core/fdl/fdl_engine.c" ||
    { echo "the SDK's FDL1 sources differ from the ones these edits were written for" >&2; exit 1; }
# Drop the unused GCC runtime.
sed -i 's/ -L $(shell dirname .* -lgcc$//' "$bl1/fdl/Makefile"
# The linker script takes every section of start.o into .text, its debug
# strings with the build directory among them: map the directory away.
make -C "$bl1/fdl" -j"$jobs" p=$project CONFIG_PROJECT=AX620E_CFG SUPPORT_OPTEE=TRUE \
    CC="clang --target=aarch64-none-elf -std=gnu11 -ffile-prefix-map=$sdk=sdk" LD=ld.lld \
    OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump >/dev/null
fdl1=$bl1/fdl/fdl_$project.bin
symbols=$(llvm-nm "${fdl1%.bin}.axf")
for sym in _start _bss_start _bss_end stack_bottom stack_top; do
    value=$(awk -v sym="$sym" '$3 == sym {print $1}' <<< "$symbols")
    [[ $value =~ ^[0-9a-fA-F]+$ ]] || { echo "missing FDL1 symbol $sym" >&2; exit 1; }
    printf -v "$sym" '%d' "0x$value"
done
size=$(stat -c %s "$fdl1")
(( _start == 0x03000400 && _start + size <= _bss_start &&
   _bss_start <= _bss_end && _bss_end <= stack_bottom &&
   stack_top == stack_bottom + 4096 && stack_top % 16 == 0 && stack_top <= 0x03010000 )) ||
    { echo "invalid FDL1 load, BSS or stack address" >&2; exit 1; }
python3 "$axpack" fdl1 "$fdl1" "$out/fdl1.img" --key "$key" --fw "$eip"

# FDL2: the SDK's U-Boot with the project's settings merged in by the SDK's
# own script, as boot/uboot/Makefile does. Secure boot is not fused on the Pro,
# so the agent needs neither the signature check nor the engine's driver; the
# EFI loader does not build with Clang and is not used.
uboot=$sdk/boot/uboot/u-boot-2020.04
python3 "$sdk/build/tools/config2defconfig.py" $project "$sdk/build/projects/$project/project.mak" \
    "$uboot/configs/axera_config_maps.txt" "$uboot/configs/${project}_defconfig" \
    "$uboot/configs/nkos_fdl2_defconfig" >/dev/null
off=(CONFIG_AXERA_SECURE_BOOT CONFIG_CMD_AXERA_CIPHER CONFIG_EFI_LOADER)
for option in "${off[@]}"; do
    sed -i "/^$option=/d" "$uboot/configs/nkos_fdl2_defconfig"
    echo "# $option is not set" >> "$uboot/configs/nkos_fdl2_defconfig"
done
# Flags of 32-bit Arm that Clang refuses for AArch64.
sed -i -e 's/ -ffixed-r9//' -e '/^LLVM_RELFLAGS/,/^PLATFORM_RELFLAGS\t+= \$(LLVM_RELFLAGS)$/d' \
    -e 's/^PF_CPPFLAGS_ARM := \$(call cc-option,-marm,) \\$/PF_CPPFLAGS_ARM := \\/' "$uboot/arch/arm/config.mk"
build=$out/build/fdl2
rm -rf "$build"; mkdir -p "$build"
# The SDK's version stamp is the build date U-Boot prints, so the same inputs
# give the same agent.
stamp=${sdk_version##*_}
[[ $stamp =~ ^[0-9]{14}$ ]] || { echo "no date in the SDK version $sdk_version" >&2; exit 1; }
SOURCE_DATE_EPOCH=$(date -u -d "${stamp:0:4}-${stamp:4:2}-${stamp:6:2} ${stamp:8:2}:${stamp:10:2}:${stamp:12:2}" +%s)
export SOURCE_DATE_EPOCH
# This U-Boot links with GNU ld: LLD rejects its absolute relocations. Its
# standalone examples are the only users of the GCC runtime. The vendor code
# relies on implicit declarations, which Clang reports as errors.
make="make -C $uboot O=$build HOME_PATH=$sdk PROJECT=$project CROSS_COMPILE=aarch64-linux-gnu-
      HOSTCC=clang PLATFORM_LIBGCC= -j$jobs"
kcflags="-DUBOOT_IMG_HEADER_BASE=$fdl2_base -Wno-error=implicit-function-declaration"
kcflags+=" -Wno-error=int-conversion -Wno-asm-operand-widths"
$make CC="clang --target=aarch64-linux-gnu -no-integrated-as" nkos_fdl2_defconfig >/dev/null
for option in "${off[@]}"; do
    grep -Fxq "# $option is not set" "$build/.config" ||
        { echo "$option is still set in the FDL2 configuration" >&2; exit 1; }
done
# FDL2 keeps the partition table it is given in its environment, which must
# be the env partition of the stock layout (build-image.sh).
grep -Fxqi 'CONFIG_ENV_OFFSET=0x4c0000' "$build/.config" && grep -Fxqi 'CONFIG_ENV_SIZE=0x100000' "$build/.config" ||
    { echo "the FDL2 environment is not the env partition" >&2; exit 1; }
$make CC="clang --target=aarch64-linux-gnu -no-integrated-as" KCFLAGS="$kcflags" >"$build.log" 2>&1 ||
    { tail -n 40 "$build.log" >&2; exit 1; }
# FDL1 enters FDL2 behind the 1 KiB header; every relocation must be relative.
entry=$(llvm-nm "$build/u-boot" | awk '$3 == "_start" {print $1}')
(( 0x$entry == fdl2_base + 1024 )) || { echo "FDL2 is linked at 0x$entry" >&2; exit 1; }
relocations=$(llvm-readelf -r "$build/u-boot" | awk '$3 ~ /^R_/ && $3 != "R_AARCH64_RELATIVE"' | wc -l)
[ "$relocations" -eq 0 ] || { echo "FDL2 has $relocations relocations U-Boot cannot apply" >&2; exit 1; }
python3 "$axpack" fdl2 "$build/u-boot.bin" "$out/fdl2.img" --key "$key"

cp "$eip" "$out/eip.bin"
(cd "$out" && sha256sum "${outputs[@]}" | tee SHA256SUMS)
