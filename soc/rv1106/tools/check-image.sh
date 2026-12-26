#!/bin/bash
# Check the card image of build-packages.sh against what it was made from.
#
#   soc/rv1106/tools/check-image.sh RELEASE UBOOT
#
# RELEASE is the release directory of the packages, UBOOT the output of
# build-uboot.sh. The boot loader is where the boot ROM and the SPL look for
# it, the two partitions are where nanokvm-firstboot-storage knows them, the
# boot image names the root partition and the root file system has what the
# first boot needs. Needs sfdisk, mtools and fdtget.
set -euo pipefail
release=$(realpath -e "$1") uboot=$(realpath -e "$2")
image=$(realpath -e "$release"/image/SD-NanoKVM-OS-PicoKVM-Lite-*.img)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
fail() { echo "card image: $*" >&2; exit 1; }

piece() { # FILE SECTOR: the image holds FILE at SECTOR
    cmp -s -n "$(stat -c %s "$1")" -i "0:$(($2 * 512))" "$1" "$image" || fail "${1##*/} is not at sector $2"
}
piece "$uboot/idbloader.img" 64
piece "$uboot/u-boot.img" 16384
[ "$(sfdisk -d "$image" | sed -n 's/.*start= *\([0-9]*\), size= *\([0-9]*\), type=\([0-9a-f]*\).*/\1 \2 \3/p')" = \
    $'32768 131072 c\n163840 1572864 83' ] || fail "the partition table is not that of nanokvm-firstboot-storage"

# The boot image that U-Boot starts, and in it the root of the kernel.
mcopy -n -i "$image@@$((32768 * 512))" ::/boot.sd "$work/boot.sd" || fail "no boot.sd on the boot partition"
fdtget -t s "$work/boot.sd" /images/kernel-1 compression | grep -qx lz4 || fail "boot.sd has no lz4 kernel"
fdtget -t bx "$work/boot.sd" /images/fdt-1 data |
    python3 -c 'import sys; sys.stdout.buffer.write(bytes(int(value, 16) for value in sys.stdin.read().split()))' > "$work/board.dtb"
fdtget -t s "$work/board.dtb" /chosen bootargs | grep -q '^root=/dev/mmcblk0p2 rootfstype=f2fs ' ||
    fail "the kernel does not start the F2FS root partition"
[ "$(fdtget -t s "$work/board.dtb" /aliases mmc0)" = /mmc@ffaa0000 ] || fail "the card is not mmcblk0"

tar -tzf "$release/alpine-rootfs.tar.gz" | sed 's#^\./##' > "$work/files"
has() { grep -qxF "$1" "$work/files" || fail "the root file system has no $1"; }
for f in sbin/init sbin/openrc kvmapp/server/NanoKVM-Server kvmapp/server/dl_lib/libkvm.so \
    kvmapp/system/bin/usb-audio-capture kvmapp/server/web/index.html usr/sbin/nanokvm_update_edid \
    usr/share/nanokvm/edid/default.bin usr/sbin/sshd usr/sbin/nkos-safe-update usr/sbin/mkfs.exfat \
    etc/runlevels/default/nanokvm-{storage,modules,board,network,usb,app,boot-ok,watchdog}; do
    has "$f"
done
tar -xzf "$release/alpine-rootfs.tar.gz" -C "$work" ./etc/inittab ./usr/lib/nanokvm/boot
grep -q '^ttyS2::respawn:' "$work/etc/inittab" && ! grep -q '^ttyS0:' "$work/etc/inittab" ||
    fail "the serial console is not ttyS2"
linux=$(cat "$work/usr/lib/nanokvm/boot/kernel.release")
for m in drivers/media/i2c/tc358743.ko drivers/media/platform/rockchip/rkcif/rockchip-cif.ko \
    drivers/media/platform/rockchip/vepu540c/rockchip-vepu540c.ko \
    drivers/media/platform/synopsys/dw-mipi-csi2rx.ko drivers/phy/rockchip/phy-rockchip-inno-csidphy.ko \
    drivers/accel/rocket/rocket.ko; do
    has "lib/modules/$linux/kernel/$m"
done
echo "card image: boot loader, partitions, boot image and root file system are in place (Linux $linux)"
