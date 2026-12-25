#!/bin/bash
# Make the file system of the root partition of a Pro without a stock system
# (build-image.sh, build-migration.sh): the root file system image, the marker
# that this partition carries no stock system (the bring-up /init boots the
# image on every boot) and the boot marker the running system renews.
# It grows on the first boot, and nkos-data puts /data behind it; data-state
# lets it format that partition.
#
#   carrier.sh ROOTFS.img OUT.img [MIB]
#
# MIB is the size of the partition where the eMMC's (nkos-data) is too large.
set -euo pipefail
[[ $# == 2 || $# == 3 ]] || { sed -n 2,11p "$0" >&2; exit 2; }
c=$(mktemp -d "$2.XXXXXX")
trap 'rm -rf "$c"' EXIT
mkdir "$c/nkos"
cp --sparse=always "$1" "$c/nkos/rootfs.img"
: > "$c/nkos/carrier"
: > "$c/nkos/boot-once"
echo new > "$c/nkos/data-state"
chmod 0755 "$c" "$c/nkos"
kib=$(( ($(stat -c %s "$1") / 1024 + 262144 + 1023) / 1024 * 1024 ))
files=(/nkos /nkos/rootfs.img /nkos/carrier /nkos/boot-once /nkos/data-state)
if [[ -n ${3:-} ]]; then
    echo "$3" > "$c/nkos/system-mib"
    files+=(/nkos/system-mib)
    kib=$((($3 - 4) * 1024)) # nkos-data rounds the partition down to 4 MiB
fi
# mke2fs -d keeps the builder's owner; every file of the carrier is root's.
rm -f "$2"
mke2fs -q -t ext4 -L nkos-data -d "$c" -E root_owner=0:0 "$2" "${kib}K"
for f in "${files[@]}"; do
    printf 'sif %s uid 0\nsif %s gid 0\n' "$f" "$f"
done | debugfs -w -f - "$2" > /dev/null
e2fsck -fn "$2" > /dev/null
