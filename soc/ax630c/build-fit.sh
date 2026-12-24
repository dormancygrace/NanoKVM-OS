#!/bin/bash
# The images of the kernel and dtb partitions in OUT/fit, from the results in OUT: the kernel (build-kernel.sh), the
# initramfs (bringup/initramfs.sh), the modules (build-modules.sh) and U-Boot's mkimage (build-uboot.sh).
# Usage: build-fit.sh OUT KEY
#   KEY  RSA-2048 key for the image headers (the SDK's imgsign/private.pem)
# Outputs: kernel.img, dtb.img, kernel.release and SHA256SUMS, and what the images hold, boot.fit and board.dtb.
# Check new payloads on the device's GZIPD block before writing them (README).
set -euo pipefail
[ $# = 2 ] || { sed -n 2,7p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath -e "$1") key=$(realpath -e "$2")
fit=$out/fit
rm -rf "$fit"
mkdir "$fit"
# With the name of the modules that belong to this kernel (build-modules.sh).
(cd "$out/initramfs" && { cat list; echo "file /modules.id $out/modules/id 0644 0 0"; } |
    "$out/kernel/build/scripts/gen_init_cpio" -t 0 -) > "$fit/initramfs.cpio"
cp "$here/boot.its" "$fit/"
ln -s ../kernel/Image "$fit/Image"
(cd "$fit" && SOURCE_DATE_EPOCH=0 "$out/uboot/mkimage" -f boot.its boot.fit > /dev/null)
# bootstock in U-Boot decodes at most this much.
[ "$(stat -c %s "$fit/boot.fit")" -le $((0x2000000)) ] || { echo "The kernel and the initramfs are too large for U-Boot." >&2; exit 1; }
# U-Boot grows /chosen in place: the blob needs room for it. -a 8 keeps its
# size a multiple of 8, which GZIPD output always is, so the decoded payload
# compares equal to this file.
dtc -q -I dtb -O dtb -p 4096 -a 8 -o "$fit/board.dtb" "$out/kernel/ax630c-nanokvm-pro-stock.dtb"
for image in kernel:boot.fit dtb:board.dtb; do
    name=${image%:*}
    python3 "$here/tools/axpack.py" pack "$fit/${image#*:}" "$fit/$name.gz"
    python3 "$here/tools/axpack.py" sign "$fit/$name.gz" "$fit/$name.img" --key "$key"
done
cp "$out/kernel/kernel.release" "$fit/"
(cd "$fit" && sha256sum boot.fit board.dtb kernel.img dtb.img kernel.release | tee SHA256SUMS)
