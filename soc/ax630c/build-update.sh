#!/bin/bash
# Build the update of an installed NanoKVM OS on a Pro (update.md) from a
# finished slot B archive (build-slot-b.sh). BOOT and ROOTFS are the outputs of
# build-boot.sh and build-rootfs.sh behind it. The archive is not signed:
# scripts/sign-pro-update.py adds the signature a device asks for.
# Usage: build-update.sh OUT SLOT_B_TAR BOOT ROOTFS VERSION
set -euo pipefail
[[ $# == 5 ]] || { sed -n 2,6p "$0" >&2; exit 2; }
version=$5
[[ $version =~ ^v[0-9]+\.[0-9]+\.[0-9]+(-beta(\.[1-9][0-9]*)?)?$ ]] || { echo "Invalid version $version" >&2; exit 2; }
out=$(realpath -m "$1")
mkdir -p "$out"
stage=$(mktemp -d "$out/update.XXXXXX")
trap 'rm -rf "$stage"' EXIT
tar -xf "$2" -C "$stage"
d=$stage/nanokvm-pro-slot-b
(cd "$d" && sha256sum -c --quiet --strict SHA256SUMS)
# The device's own tool must make the signed OP-TEE image out of the template
# and the first stage.
qemu-aarch64 "$4/nkos-optee" "$d/optee.template" "$3/spl.img" "$stage/optee.img"
cmp "$stage/optee.img" "$3/optee.img"
echo "$(stat -c %s "$4/rootfs.img") $(cut -d' ' -f1 "$d/ROOTFS.sha256")" > "$d/rootfs"
printf 'nanokvm-pro 1\n%s\n' "$version" > "$d/release"
cd "$d"
files=(release atf.img dtb.img kernel.img optee.template rootfs rootfs.img.gz uboot.img)
sha256sum "${files[@]}" > SHA256SUMS
tar --format=ustar --mtime=@0 --owner=0 --group=0 --numeric-owner --mode=0644 \
    -cf "$out/nanokvm-pro-update.tar" "${files[@]}" SHA256SUMS
