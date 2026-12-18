#!/bin/bash
# Build the NanoKVM Pro (AX630C) kernel and its boot partition images.
#
#   soc/ax630c/build-kernel.sh -o OUT -s SYSROOT [-k KEY]
#
#   -o OUT      output directory (the kernel tree and build go below it)
#   -s SYSROOT  Alpine 3.25 aarch64 root with busybox-static, dropbear,
#               musl-dev, compiler-rt and linux-headers, for the bring-up
#               initramfs (README.md shows how to make one)
#   -k KEY      RSA key for the image headers (the SDK's imgsign/private.pem);
#               without it only the unsigned GZIPD payloads are written
#
# clang, ld.lld, llvm-* and dtc come from PATH (LLVM 23). Outputs in OUT:
#   Image, ax630c-nanokvm-pro-stock.dtb (dtc -p 4096),
#   kernel.gz, dtb.gz (GZIPD payloads), kernel.img, dtb.img (signed, with -k).
# Check new payloads on the device's GZIPD block before writing them (README).
set -eo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out= sysroot= key=
while getopts o:s:k: opt; do
    case $opt in
        o) out=$OPTARG ;;
        s) sysroot=$(cd "$OPTARG" && pwd) ;;
        k) key=$(realpath "$OPTARG") ;;
        *) sed -n 2,16p "$0"; exit 2 ;;
    esac
done
[ -n "$out" ] && [ -n "$sysroot" ] || { sed -n 2,16p "$0"; exit 2; }
mkdir -p "$out"; out=$(cd "$out" && pwd)

# Linux, pinned in platform/sources.lock
read -r _ url sha < <(grep -E '^linux[[:space:]]' "$repo/platform/sources.lock")
tarball=$out/${url##*/}
[ -f "$tarball" ] || curl -fL --retry 3 -o "$tarball" "$url"
echo "$sha  $tarball" | sha256sum -c --quiet

ksrc=$out/linux
rm -rf "$ksrc"; mkdir -p "$ksrc"
tar -xf "$tarball" -C "$ksrc" --strip-components=1
for patch in "$repo"/platform/kernel/*.patch "$here"/kernel/*.patch; do
    GIT_CEILING_DIRECTORIES=$out git -C "$ksrc" apply --whitespace=nowarn "$patch"
done

# Bring-up initramfs: a gen_init_cpio list, so the device nodes need no root
"$here/bringup/initramfs.sh" "$sysroot" "$out/initramfs"

kout=$out/build
mkdir -p "$kout"
cp "$here/kernel/config" "$kout/.config"
"$ksrc/scripts/config" --file "$kout/.config" --set-str INITRAMFS_SOURCE "$out/initramfs/list"
make="make -C $ksrc O=$kout ARCH=arm64 LLVM=1 -j$(nproc)"
$make olddefconfig >/dev/null
# the committed config must already be complete: only the initramfs path may differ
diff <(grep -v '^CONFIG_INITRAMFS_SOURCE=' "$here/kernel/config") \
     <(grep -v '^CONFIG_INITRAMFS_SOURCE=' "$kout/.config")
$make Image axera/ax630c-nanokvm-pro-stock.dtb

cp "$kout/arch/arm64/boot/Image" "$out/Image"
# U-Boot grows /chosen in place: the blob needs room for it
dtc -q -I dtb -O dtb -p 4096 -o "$out/ax630c-nanokvm-pro-stock.dtb" \
    "$kout/arch/arm64/boot/dts/axera/ax630c-nanokvm-pro-stock.dtb"

axpack=$here/tools/axpack.py
python3 "$axpack" pack "$out/Image" "$out/kernel.gz"
python3 "$axpack" pack "$out/ax630c-nanokvm-pro-stock.dtb" "$out/dtb.gz"
if [ -n "$key" ]; then
    python3 "$axpack" sign "$out/kernel.gz" "$out/kernel.img" --key "$key"
    python3 "$axpack" sign "$out/dtb.gz" "$out/dtb.img" --key "$key"
fi
sha256sum "$out"/Image "$out"/*.dtb "$out"/*.gz "$out"/*.img 2>/dev/null
