#!/bin/bash
# Make the file system of the root partition of a Pro without a stock system
# (build-image.sh, build-migration.sh): the root file system image, the marker
# that this partition carries no stock system (the bring-up /init boots the
# image on every boot), the boot marker the running system renews, and /data.
# It grows to the end of the eMMC on the first boot.
#
#   carrier.sh ROOTFS.img OUT.img
set -euo pipefail
[[ $# == 2 ]] || { sed -n 2,9p "$0" >&2; exit 2; }
c=$(mktemp -d "$2.XXXXXX")
trap 'rm -rf "$c"' EXIT
mkdir "$c/nkos" "$c/data"
cp --sparse=always "$1" "$c/nkos/rootfs.img"
: > "$c/nkos/carrier"
: > "$c/nkos/boot-once"
chmod 0755 "$c" "$c/nkos" "$c/data"
kib=$(( ($(stat -c %s "$1") / 1024 + 262144 + 1023) / 1024 * 1024 ))
# mke2fs -d keeps the builder's owner; every file of the carrier is root's.
rm -f "$2"
mke2fs -q -t ext4 -L nkos-data -d "$c" -E root_owner=0:0 "$2" "${kib}K"
for f in /nkos /nkos/rootfs.img /nkos/carrier /nkos/boot-once /data; do
    printf 'sif %s uid 0\nsif %s gid 0\n' "$f" "$f"
done | debugfs -w -f - "$2" > /dev/null
e2fsck -fn "$2" > /dev/null
