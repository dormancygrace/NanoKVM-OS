#!/bin/bash
# Build the first-install archive for a Pro running the factory system in A.
# Usage: build-slot-b.sh OUT BOOT UBOOT KERNEL ROOTFS
set -euo pipefail
[[ $# == 5 ]] || { head -n3 "$0" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
out=$(realpath "$1")
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
name=nanokvm-pro-slot-b
d=$stage/$name
mkdir "$d"
for dir in "$2" "$3" "$4"; do
    (cd "$dir" && sha256sum -c --quiet SHA256SUMS)
done
cp "$2/atf.img" "$3/uboot.img" "$4"/{dtb,kernel}.img "$d/"
cp "$here"/tools/{axpack.py,slot-optee.py,stock-emmc.sh} "$d/"
python3 -B "$d/slot-optee.py" --prepare "$2/sdk/build/tools/imgsign/eip_ax620e.bin" \
    "$2/optee.img" "$d/optee.template"
for img in "$d"/*.img; do
    python3 "$here/tools/axpack.py" check "$img"
done
fsck.f2fs -f "$5/rootfs.img"
cp "$5"/{rootfs.img.gz,package-state} "$d/"
gzip -dc "$d/rootfs.img.gz" | cmp - "$5/rootfs.img"
(cd "$5" && sha256sum rootfs.img) >"$d/ROOTFS.sha256"
install -m755 "$here/tools/install-slot-b.sh" "$d/install.sh"
cp "$here"/tools/{nkos-slot-b.service,start-slot-b.sh} "$d/"
cp "$here/slot-b.md" "$d/README.md"
(cd "$d" && sha256sum ./*.img ./*.py optee.template rootfs.img.gz ROOTFS.sha256 package-state install.sh stock-emmc.sh start-slot-b.sh nkos-slot-b.service README.md >SHA256SUMS)
tar -C "$stage" --owner=0 --group=0 --numeric-owner --sort=name --mtime=@0 -cf "$stage/$name.tar" "$name"
(cd "$stage" && sha256sum "$name.tar" >"$name.tar.sha256")
mv "$stage/$name.tar" "$stage/$name.tar.sha256" "$out/"
