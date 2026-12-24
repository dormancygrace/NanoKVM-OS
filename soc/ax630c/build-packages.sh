#!/bin/bash
# Build the APK packages of the NanoKVM Pro (AX630C), as platform/build.sh does
# for the SG2002: packages.list names the files, packages/ has the recipes that
# differ, and scripts/package-versions.py the versions.
#
#   soc/ax630c/build-packages.sh OUT BOOT UBOOT KERNEL SERVER TOOLS
#
# OUT/release/apk/recipes/aarch64 receives the packages, signed with a throwaway
# key (platform/build.sh -u). The others are the outputs of the components
# (components.toml). With NANOKVM_PREVIOUS, the address of the published
# directory, unchanged packages are taken from there.
set -euo pipefail
[ $# = 6 ] || { sed -n 2,12p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
mkdir -p "$1"
out=$(realpath "$1") boot=$(realpath -e "$2") uboot=$(realpath -e "$3") kernel=$(realpath -e "$4")
server=$(realpath -e "$5") tools=$(realpath -e "$6")
# What the packages of every chip have.
"$repo/platform/chip/stage-packages.sh" ax630c "$out" "$server" "$tools"
img=$out/images
mkdir -p "$img"/{boot/modules,system,native,edid,models}

# nanokvm-kernel
for dir in "$boot" "$uboot" "$kernel"; do (cd "$dir" && sha256sum -c --quiet SHA256SUMS); done
cp "$boot/atf.img" "$uboot/uboot.img" "$kernel"/{dtb.img,kernel.img,kernel.release} "$img/boot/"
python3 -B "$here/tools/slot-optee.py" --prepare "$boot/sdk/build/tools/imgsign/eip_ax620e.bin" \
    "$boot/optee.img" "$img/boot/optee.template"
cp -r "$kernel/modules/lib/modules/." "$img/boot/modules/"
[ "$(ls "$img/boot/modules")" = "$(cat "$img/boot/kernel.release")" ]

# nanokvm-firmware
cp -r "$kernel/modules/lib/firmware" "$img/firmware"
bash "$repo/platform/build-edid.sh" python3 "$img/edid" --pro
python3 "$here/tools/edid-audio.py" "$img"/edid/NanoKVM-monitor-*.bin \
    "$img"/edid/NanoKVM-portrait-*.bin "$img/edid/NanoKVM-final-video-profiles.bin"

# nanokvm and nanokvm-npu
cp "$server/kvm_system/kvm_system" "$img/system/"
cp "$server"/native/{libkvm.so,usb-audio-capture,libaxnpu.so,axrun,nanokvm-ocr,nanokvm-screen} "$img/native/"
cp "$server/ocr/models"/{cyr.axmodel,cyr.txt,sure.axmodel,screen.axmodel,latin.map,ocr-det.axmodel,ocr-rec.axmodel,ocr-dict.txt} \
    "$server/ocr/models"/{latin,cyr}-{160,640}.axmodel "$img/models/"
cp "$server/npu/LICENSE" "$img/axera-npu-LICENSE"

NKOS_SOC=ax630c "$repo/platform/build.sh" -o "$out" -u payloads packages
