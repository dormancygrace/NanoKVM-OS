#!/bin/bash
# Assemble the NanoKVM Pro (AX630C) full eMMC image: every partition of the
# stock layout, for the recovery methods that write the whole eMMC (USB disk
# mode, Etcher, dd), and with -f the same partitions as an AXDL bundle for
# the boot ROM's USB download mode. With -c the image of a microSD card that
# the board starts from instead (sd-card.md).
#
#   soc/ax630c/build-image.sh -o OUT -b BOOT -u UBOOT -k KERNEL -r ROOTFS [-f FDL | -c]
#
#   -o OUT      output directory: new, empty, or one this script made before
#               (it holds .ax630c-image)
#   -b BOOT     output of build-boot.sh (spl.img, ddrinit.img, atf.img, optee.img)
#   -u UBOOT    output of build-uboot.sh -k (uboot.img)
#   -k KERNEL   output of build-fit.sh (kernel.img, dtb.img)
#   -r ROOTFS   output of build-rootfs.sh (rootfs.img)
#   -f FDL      output of build-fdl.sh (fdl1.img, fdl2.img, eip.bin)
#   -c          for a card
#
# Both slots get the same images. The root partition becomes a carrier file
# system with the root file system image, as on the stock partition; it grows
# to the end of the eMMC on the first boot. For a card both are smaller, so
# that one of 1 GB holds them. Needs e2fsprogs and xz, and dosfstools,
# f2fs-tools and mtools with -c. Outputs in OUT: nanokvm-pro-emmc.img.xz or
# nanokvm-pro-sd.img.xz, nanokvm-pro.axp (with -f), SHA256SUMS.
set -eo pipefail

usage() { sed -n 2,24p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out= boot= uboot= kernel= rootfs= fdl= card=
while getopts o:b:u:k:r:f:c opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        b) boot=$(realpath -e "$OPTARG") ;;
        u) uboot=$(realpath -e "$OPTARG") ;;
        k) kernel=$(realpath -e "$OPTARG") ;;
        r) rootfs=$(realpath -e "$OPTARG") ;;
        f) fdl=$(realpath -e "$OPTARG") ;;
        c) card=1 ;;
        *) usage ;;
    esac
done
[ -n "$out" ] && [ -n "$boot" ] && [ -n "$uboot" ] && [ -n "$kernel" ] && [ -n "$rootfs" ] &&
    [ -z "$fdl" -o -z "$card" ] || usage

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
img=$out/nanokvm-pro-${card:+sd}
[ -n "$card" ] || img+=emmc
img+=.img
axp=$out/nanokvm-pro.axp
rm -f "$img" "$img.xz" "$axp" "$out/SHA256SUMS"
rm -f "$out"/{carrier,boot,rootfs}.img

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
if [ -n "$card" ]; then
    # The ROM reads the first stage of a card from the file boot.bin of a FAT
    # file system, which the partition table names. The loader and Linux know
    # the partitions without a table, so the rest is as on the eMMC.
    fat=$out/boot.img
    truncate -s 128M "$fat"
    mkfs.fat --invariant -F 32 -S 512 -s 1 -h 306688 -i 4e4b4f53 -n NANOKVM "$fat" > /dev/null
    mcopy -i "$fat" -m "$boot/spl-sd.img" ::/boot.bin
    fsck.fat -n "$fat" > /dev/null
    layout[15]=boot:131072:$fat
fi
for f in "$boot"/{atf,optee}.img "$uboot/uboot.img" "$kernel"/{dtb,kernel}.img; do
    python3 "$axpack" hdrcheck "$f" > /dev/null
done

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
fs=$out/carrier.img
if [ -n "$card" ]; then
    # A card sold as 1 GB can have 950 million bytes. The system ends at 852 MiB,
    # and /data gets the rest.
    small=$out/rootfs.img
    cp --sparse=always "$rootfs/rootfs.img" "$small"
    resize.f2fs -s -t $((480 * 2048)) "$small" > /dev/null
    truncate -s 480M "$small"
    fsck.f2fs -f "$small" > /dev/null
    bash "$here/tools/carrier.sh" "$small" "$fs" 576
    rm -f "$small"
else
    bash "$here/tools/carrier.sh" "$rootfs/rootfs.img" "$fs"
fi
dd if="$fs" of="$img" bs=64K oflag=seek_bytes seek=$((offset * 1024)) conv=notrunc,sparse status=none
# The bundle names the same partitions and files: FDL2 takes the table from
# it and writes each file to its partition.
if [ -n "$fdl" ]; then
    python3 "$here/tools/axp.py" pack "$axp" --fdl1 "$fdl/fdl1.img" --fdl2 "$fdl/fdl2.img" \
        --eip "$fdl/eip.bin" "${layout[@]}" "rootfs:-:$fs"
fi
if [ -n "$card" ]; then
    # The table lies in the header of the first stage's first copy, which
    # nothing starts from here. nkos-optee reads the firmware behind it.
    # The disk ID says NKOS, and the byte after it that this system returns to
    # the eMMC when nobody reaches it (nkos-boot-from, service nkos-boot-ok).
    { head -c 440 /dev/zero && printf 'NKOS\1\0' &&
        printf '\x00\xfe\xff\xff\x0c\xfe\xff\xff\x00\xae\x04\x00\x00\x00\x04\x00' &&
        head -c 48 /dev/zero && printf '\x55\xaa'; } | dd of="$img" conv=notrunc status=none
fi
carrier=$(stat -c %s "$fs")
rm -f "$fs" "$out/boot.img"
# conv=sparse skips trailing zeros: the image ends where the partition does.
truncate -s $((offset * 1024 + carrier)) "$img"

xz -T0 -6 -k "$img"
rm -f "$img"
(cd "$out" && sha256sum "${img##*/}.xz" ${fdl:+nanokvm-pro.axp} | tee SHA256SUMS)
