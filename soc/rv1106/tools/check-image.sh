#!/bin/bash
# Check a card image of build-image.sh against the pieces it was made from.
#
#   soc/rv1106/tools/check-image.sh IMAGE.xz UBOOT ROOTFS
#
# The boot loader is where the boot ROM and the SPL look for it, the one
# partition is bootable, starts where the kernel's root= says and holds the
# root file system, and that has what U-Boot and the first boot need.
# Needs xz, sfdisk and debugfs (e2fsprogs).
set -euo pipefail
image=$(realpath -e "$1") uboot=$(realpath -e "$2") rootfs=$(realpath -e "$3")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
xz -dc "$image" > "$work/card.img"
fail() { echo "card image: $*" >&2; exit 1; }

piece() { # FILE SECTOR: the image holds FILE at SECTOR
    cmp -s "$1" <(dd if="$work/card.img" bs=512 skip="$2" count=$(( ($(stat -c %s "$1") + 511) / 512 )) status=none |
        head -c "$(stat -c %s "$1")") || fail "${1##*/} is not at sector $2"
}
piece "$uboot/idbloader.img" 64
piece "$uboot/u-boot.img" 16384
piece "$rootfs/rootfs.img" 32768

table=$(sfdisk -d "$work/card.img")
grep -qx 'label-id: 0x6e6b6f73' <<< "$table" || fail "the disk identifier is not 6e6b6f73"
[ "$(grep -c 'start=' <<< "$table")" = 1 ] || fail "more than one partition"
grep -q 'start= *32768, .*type=83, bootable' <<< "$table" || fail "no bootable Linux partition at sector 32768"

fs=$rootfs/rootfs.img
has() { debugfs -R "stat $1" "$fs" 2>/dev/null | grep -q '^Inode:' || fail "the root file system has no $1"; }
for f in /boot/zImage /boot/uImage /boot/rv1106g3-luckfox-picokvm-lite.dtb /boot/extlinux/extlinux.conf \
    /sbin/init /sbin/openrc /kvmapp/server/NanoKVM-Server /kvmapp/server/dl_lib/libkvm.so \
    /kvmapp/system/bin/usb-audio-capture \
    /kvmapp/server/web/index.html /usr/sbin/nanokvm_update_edid /usr/share/nanokvm/edid/default.bin \
    /usr/sbin/sshd /usr/sbin/resize2fs /sbin/sfdisk /usr/sbin/partx /etc/init.d/nkos-root \
    /etc/runlevels/default/nkos-server /etc/runlevels/boot/nkos-root; do
    has "$f"
done
debugfs -R "cat /boot/extlinux/extlinux.conf" "$fs" 2>/dev/null |
    grep -q 'root=PARTUUID=6e6b6f73-01 ' || fail "extlinux.conf does not name the partition"
release=$(debugfs -R "ls -p /lib/modules" "$fs" 2>/dev/null | awk -F/ '$6 != "." && $6 != ".." && $6 != "" { print $6 }')
for m in drivers/media/i2c/tc358743.ko drivers/media/platform/rockchip/rkcif/rockchip-cif.ko \
    drivers/media/platform/rockchip/vepu540c/rockchip-vepu540c.ko \
    drivers/media/platform/synopsys/dw-mipi-csi2rx.ko drivers/phy/rockchip/phy-rockchip-inno-csidphy.ko \
    drivers/accel/rocket/rocket.ko; do
    has "/lib/modules/$release/kernel/$m"
done
echo "card image: boot loader, partition table and root file system are in place (Linux $release)"
