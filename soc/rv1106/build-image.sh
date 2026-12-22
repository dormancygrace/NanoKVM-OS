#!/bin/bash
# Assemble the microSD card image of the Luckfox PicoKVM Lite (RV1106).
#
#   soc/rv1106/build-image.sh -o OUT -u UBOOT -r ROOTFS
#
#   -o OUT     output directory
#   -u UBOOT   output of build-uboot.sh (idbloader.img, u-boot.img)
#   -r ROOTFS  output of build-rootfs.sh (rootfs.img)
#
# The card, in sectors of 512 bytes:
#       0  the partition table (MBR, disk identifier 6e6b6f73, by which the
#          kernel finds its root: boot/extlinux/extlinux.conf)
#      64  idbloader.img: Rockchip's DDR binary and the SPL, where the boot
#          ROM looks for them
#   16384  u-boot.img, where the SPL looks for it
#   32768  the one partition, bootable: the root file system, with the
#          kernel U-Boot starts. It grows to the end of the card on the
#          first boot (nkos-root).
# Needs sfdisk and xz. Outputs in OUT: nanokvm-picokvm-lite-sd.img.xz and
# SHA256SUMS. Write the unpacked image to a card of 1 GB or more.
set -eo pipefail

usage() { sed -n 2,20p "$0"; exit 2; }
out= uboot= rootfs=
while getopts o:u:r: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        u) uboot=$(realpath -e "$OPTARG") ;;
        r) rootfs=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] && [ -n "$uboot" ] && [ -n "$rootfs" ] || usage

loader=64 uboot_at=16384 part=32768
name=nanokvm-picokvm-lite-sd.img
mkdir -p "$out"
img=$out/$name
rm -f "$img" "$img.xz"

size() { stat -c %s "$1"; }
# Each piece ends before the next begins.
[ "$(( ($(size "$uboot/idbloader.img") + 511) / 512 ))" -le $((uboot_at - loader)) ] ||
    { echo "idbloader.img reaches u-boot.img" >&2; exit 1; }
[ "$(( ($(size "$uboot/u-boot.img") + 511) / 512 ))" -le $((part - uboot_at)) ] ||
    { echo "u-boot.img reaches the partition" >&2; exit 1; }
sectors=$(( ($(size "$rootfs/rootfs.img") + 511) / 512 ))

truncate -s $(( (part + sectors) * 512 )) "$img"
printf 'label: dos\nlabel-id: 0x6e6b6f73\nunit: sectors\nstart=%s, size=%s, type=83, bootable\n' \
    "$part" "$sectors" | sfdisk -q "$img"
dd if="$uboot/idbloader.img" of="$img" bs=512 seek=$loader conv=notrunc status=none
dd if="$uboot/u-boot.img" of="$img" bs=512 seek=$uboot_at conv=notrunc status=none
dd if="$rootfs/rootfs.img" of="$img" bs=1M seek=$((part / 2048)) conv=notrunc,sparse status=none

xz -T0 -6 "$img"
(cd "$out" && sha256sum "$name.xz" | tee SHA256SUMS)
