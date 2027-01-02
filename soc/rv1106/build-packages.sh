#!/bin/bash
# Build the APK packages, the root file system and the card image of the PicoKVM
# Lite (RV1106), as platform/build.sh does for the SG2002: packages.list names
# the files, chip.toml the packages and image.sh what the image has besides.
#
#   soc/rv1106/build-packages.sh OUT UBOOT KERNEL SERVER TOOLS
#
# OUT/release receives the packages, signed with a throwaway key
# (platform/build.sh -u), the root file system and image/. The others are the
# outputs of the components (components.toml). With NANOKVM_PREVIOUS, the
# address of the published directory, unchanged packages are taken from there.
set -euo pipefail
[ $# = 5 ] || { sed -n 2,12p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
mkdir -p "$1"
out=$(realpath "$1") uboot=$(realpath -e "$2") kernel=$(realpath -e "$3")
server=$(realpath -e "$4") tools=$(realpath -e "$5")
# What the packages of every chip have.
"$repo/platform/chip/stage-packages.sh" rv1106 "$out" "$server" "$tools"
img=$out/images
mkdir -p "$img"/{lib,native}

# nanokvm-kernel and nanokvm-kmod, and the boot loader of the card, which no package has
for dir in "$uboot" "$kernel"; do (cd "$dir" && sha256sum -c --quiet SHA256SUMS); done
cp -r "$kernel/boot" "$img/boot"
cp -r "$kernel/modules/lib/modules" "$img/lib/modules"
[ "$(ls "$img/lib/modules")" = "$(cat "$img/boot/kernel.release")" ]
cp "$uboot"/{idbloader,u-boot}.img "$img/"

# nanokvm-firmware
bash "$repo/platform/build-edid.sh" python3 "$img/edid"

# nanokvm
cp "$server"/native/{libkvm.so,usb-audio-capture} "$img/native/"

NKOS_SOC=rv1106 "$repo/platform/build.sh" -o "$out" -u payloads packages rootfs image
