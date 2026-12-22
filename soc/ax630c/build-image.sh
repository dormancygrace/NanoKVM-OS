#!/bin/bash
# Assemble the NanoKVM Pro (AX630C) full eMMC image: every partition of the
# stock layout, for the recovery methods that write the whole eMMC (USB disk
# mode, Etcher, dd), and with -f the same partitions as an AXDL bundle for
# the boot ROM's USB download mode.
#
#   soc/ax630c/build-image.sh -o OUT -b BOOT -u UBOOT -k KERNEL -r ROOTFS [-f FDL]
#
#   -o OUT      output directory: new, empty, or one this script made before
#               (it holds .ax630c-image)
#   -b BOOT     output of build-boot.sh (spl.img, ddrinit.img, atf.img, optee.img)
#   -u UBOOT    output of build-uboot.sh -k (uboot.img)
#   -k KERNEL   output of build-kernel.sh -k (kernel.img, dtb.img)
#   -r ROOTFS   output of build-rootfs.sh (rootfs.img)
#   -f FDL      output of build-fdl.sh (fdl1.img, fdl2.img, eip.bin)
#
# Both slots get the same images. The root partition becomes a carrier file
# system with the root file system image, as on the stock partition; it grows
# to the end of the eMMC on the first boot. Needs e2fsprogs and xz. Outputs in
# OUT: nanokvm-pro-emmc.img.xz, nanokvm-pro.axp (with -f), SHA256SUMS.
set -eo pipefail

usage() { sed -n 2,20p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out= boot= uboot= kernel= rootfs= fdl=
while getopts o:b:u:k:r:f: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        b) boot=$(realpath -e "$OPTARG") ;;
        u) uboot=$(realpath -e "$OPTARG") ;;
        k) kernel=$(realpath -e "$OPTARG") ;;
        r) rootfs=$(realpath -e "$OPTARG") ;;
        f) fdl=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] && [ -n "$boot" ] && [ -n "$uboot" ] && [ -n "$kernel" ] && [ -n "$rootfs" ] || usage

marker=.ax630c-image
inside() { [ "$1" = "$2" ] || [[ "$1" == "$2"/* ]]; }
if [ -e "$out" ] && [ ! -e "$out/$marker" ]; then
    [ -d "$out" ] || { echo "$out is not a directory" >&2; exit 1; }
    found=$(find "$out" -mindepth 1 -maxdepth 1 -printf x -quit) ||
        { echo "cannot list $out" >&2; exit 1; }
    [ -z "$found" ] || { echo "$out is not empty and was not made by this script" >&2; exit 1; }
fi
for input in "$boot" "$uboot" "$kernel" "$rootfs" ${fdl:+"$fdl"} "$repo"; do
    if inside "$input" "$out" || inside "$out" "$input"; then
        echo "$input and the output directory $out overlap" >&2; exit 1
    fi
done
mkdir -p "$out"; touch "$out/$marker"
img=$out/nanokvm-pro-emmc.img
axp=$out/nanokvm-pro.axp
rm -f "$img" "$img.xz" "$axp" "$out/SHA256SUMS"
rm -rf "$out/carrier" "$out/carrier.img"

# The stock layout (the blkdevparts= of U-Boot and the kernel): name, size in
# KiB, image. The partitions without an image stay zero; the last one, the
# root partition, runs to the end of the eMMC.
axpack=$here/tools/axpack.py
layout=(
    spl:768:$boot/spl.img
    ddrinit:512:$boot/ddrinit.img
    atf:256:$boot/atf.img
    atf_b:256:$boot/atf.img
    uboot:1536:$uboot/uboot.img
    uboot_b:1536:$uboot/uboot.img
    env:1024:
    logo:6144:
    logo_b:6144:
    optee:1024:$boot/optee.img
    optee_b:1024:$boot/optee.img
    dtb:1024:$kernel/dtb.img
    dtb_b:1024:$kernel/dtb.img
    kernel:65536:$kernel/kernel.img
    kernel_b:65536:$kernel/kernel.img
    boot:131072:
)
for f in "$boot"/{atf,optee}.img "$uboot/uboot.img" "$kernel"/{dtb,kernel}.img; do
    python3 "$axpack" hdrcheck "$f" > /dev/null
done

# The root partition: the image, the marker that this partition carries no
# stock system (the bring-up /init boots the image on every boot), the boot
# marker the running system renews, and /data.
c=$out/carrier
mkdir -p "$c/nkos" "$c/data"
cp --sparse=always "$rootfs/rootfs.img" "$c/nkos/rootfs.img"
: > "$c/nkos/carrier"
: > "$c/nkos/boot-once"
rootkib=$(( ($(stat -c %s "$rootfs/rootfs.img") / 1024 + 262144 + 1023) / 1024 * 1024 ))

offset=0
for p in "${layout[@]}"; do
    IFS=: read -r name kib file <<< "$p"
    if [ -n "$file" ]; then
        size=$(stat -c %s "$file")
        [ "$size" -le $((kib * 1024)) ] ||
            { echo "${file##*/}: $size bytes, partition $name holds $((kib * 1024))" >&2; exit 1; }
        dd if="$file" of="$img" bs=1K seek=$offset conv=notrunc,sparse status=none
    fi
    offset=$((offset + kib))
done
[ "$offset" -eq 284416 ] || { echo "the layout ends at ${offset}K, the root partition starts at 284416K" >&2; exit 1; }
# mke2fs -d keeps the builder's owner; every file of the carrier is root's.
fs=$out/carrier.img
rm -f "$fs"
mke2fs -q -t ext4 -L nkos-data -d "$c" -E root_owner=0:0 "$fs" "${rootkib}K"
rm -rf "$c"
for f in /nkos /nkos/rootfs.img /nkos/carrier /nkos/boot-once /data; do
    printf 'sif %s uid 0\nsif %s gid 0\n' "$f" "$f"
done | debugfs -w -f - "$fs" > /dev/null
e2fsck -fn "$fs" > /dev/null
dd if="$fs" of="$img" bs=64K oflag=seek_bytes seek=$((offset * 1024)) conv=notrunc,sparse status=none
# The bundle names the same partitions and files: FDL2 takes the table from
# it and writes each file to its partition.
if [ -n "$fdl" ]; then
    python3 "$here/tools/axp.py" pack "$axp" --fdl1 "$fdl/fdl1.img" --fdl2 "$fdl/fdl2.img" \
        --eip "$fdl/eip.bin" "${layout[@]}" "rootfs:-:$fs"
fi
rm -f "$fs"
# conv=sparse skips trailing zeros: the image ends where the partition does.
truncate -s $(( (offset + rootkib) * 1024 )) "$img"

xz -T0 -6 -k "$img"
rm -f "$img"
(cd "$out" && sha256sum nanokvm-pro-emmc.img.xz ${fdl:+nanokvm-pro.axp} | tee SHA256SUMS)
