#!/bin/bash
# Build the root file system image for the NanoKVM Pro (AX630C).
#
#   soc/ax630c/build-rootfs.sh -o OUT -s SYSROOT
#
# OUT receives rootfs.img (ext4) and rootfs.img.gz. SYSROOT is the Alpine 3.25
# aarch64 root that build-kernel.sh takes; nkos-boot-ok is built against it.
# Needs qemu-aarch64 (package qemu-user), newuidmap and newgidmap (package
# uidmap) with subordinate IDs for the build user, mke2fs and Linux 6.7 or
# newer for a binfmt_misc of the user namespace (platform/README.md).
set -eo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
usage() { sed -n 2,10p "$0"; exit 2; }
out='' sysroot=''
while getopts o:s: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        s) sysroot=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] && [ -n "$sysroot" ] || usage

if [ "${NKOS_ROOTFS_USERNS:-0}" != 1 ]; then
    mkdir -p "$out/dl"
    # Alpine minirootfs, pinned in platform/sources.lock
    read -r _ url sha < <(grep -E '^alpine-aarch64[[:space:]]' "$repo/platform/sources.lock")
    tarball=$out/dl/${url##*/}
    [ -f "$tarball" ] || curl -fL --retry 3 -o "$tarball" "$url"
    echo "$sha  $tarball" | sha256sum -c --quiet
    clang --target=aarch64-alpine-linux-musl --sysroot="$sysroot" -static -O2 -Wall -Wextra -Werror \
        -fuse-ld=lld -rtlib=compiler-rt --unwindlib=none -resource-dir="$sysroot/usr/lib/llvm23/lib/clang/23" \
        -o "$out/nkos-boot-ok" "$here/rootfs/nkos-boot-ok.c"
    llvm-strip "$out/nkos-boot-ok"
    # Root of a user namespace with the subordinate IDs, so that the files
    # get their owners without host root.
    exec env NKOS_ROOTFS_USERNS=1 NKOS_TARBALL="$tarball" unshare --user --map-root-user \
        --map-users=auto --map-groups=auto --mount --pid --fork --kill-child "$0" -o "$out" -s "$sysroot"
fi

mount --make-rprivate /
# A staging tree of this build alone, removed on exit with everything below.
r=$(mktemp -d "$out/tree.XXXXXX")
bfm=$(mktemp -d)
cleanup() {
    umount -l "$r/dev" "$r/proc" "$bfm" 2>/dev/null || true
    rm -rf "$r"
    rmdir "$bfm"
}
trap cleanup EXIT
# The namespace's own binfmt_misc runs the aarch64 programs of the package
# scripts. F: the kernel opens qemu now, so it need not exist in the tree.
mount -t binfmt_misc binfmt_misc "$bfm"
printf '%s%s:F' ':nkos-aarch64:M::\x7fELF\x02\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x02\x00\xb7\x00:\xff\xff\xff\xff\xff\xff\xff\x00\xff\xff\xff\xff\xff\xff\xff\xff\xfe\xff\xff\xff:' \
    /usr/bin/qemu-aarch64 > "$bfm/register"

rm -f "$out/rootfs.img" "$out/rootfs.img.gz"
tar --numeric-owner -xzf "$NKOS_TARBALL" -C "$r"
mount --rbind /dev "$r/dev"
mount -t proc proc "$r/proc"
cp -L /etc/resolv.conf "$r/etc/resolv.conf"
printf '%s\n' https://dl-cdn.alpinelinux.org/alpine/v3.25/main \
    https://dl-cdn.alpinelinux.org/alpine/v3.25/community > "$r/etc/apk/repositories"
chroot "$r" /sbin/apk --no-cache add alpine-base chrony ifupdown-ng openssh-server
umount -l "$r/dev" "$r/proc"
rm "$r/etc/resolv.conf"

cp -r "$here/rootfs/etc/." "$r/etc/"
# Time as on the SG2002 system; the board has no RTC.
install -m 0644 "$repo/firmware/alpine/etc/chrony.conf" "$r/etc/chrony/chrony.conf"
chmod 0755 "$r/etc/init.d/nkos-watchdog" "$r/etc/init.d/nkos-boot-ok"
install -m 0755 "$out/nkos-boot-ok" "$r/usr/sbin/nkos-boot-ok"
mkdir -p "$r/media/stock"
for s in devfs dmesg sysfs; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/sysinit/$s"; done
for s in swclock hostname bootmisc sysctl seedrng syslog networking; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/boot/$s"; done
for s in chronyd sshd nkos-boot-ok nkos-watchdog; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/default/$s"; done
for s in killprocs savecache mount-ro; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/shutdown/$s"; done
for l in "$r"/etc/runlevels/*/*; do
    [ -e "$r/etc/init.d/${l##*/}" ] || { echo "rootfs: no service ${l##*/}" >&2; exit 1; }
done

mke2fs -q -t ext4 -L nkos-root -d "$r" -E root_owner=0:0 "$out/rootfs.img" 1G
gzip -k "$out/rootfs.img"
sha256sum "$out/rootfs.img.gz"
