#!/bin/bash
# Stage the bring-up initramfs and write its gen_init_cpio list.
#
#   initramfs.sh SYSROOT OUTDIR
#
# SYSROOT is an Alpine 3.25 aarch64 root (README.md). OUTDIR receives the
# staged files and OUTDIR/list with paths below it, which build-fit.sh turns
# into the cpio, device nodes included, without being root. OUTDIR
# must be new, empty, or one this script made before (it holds
# .ax630c-initramfs), and must not overlap SYSROOT: it is emptied first.
set -eo pipefail

here=$(cd "$(dirname "$0")" && pwd)
source "$here/../userspace-target.sh"
source "$here/../../../scripts/check.sh"
[ $# -eq 2 ] && [ -d "$1/usr/lib" ] && [ -n "$2" ] || { sed -n 2,10p "$0"; exit 2; }
R=$(realpath -e "$1") T=$(realpath -m "$2")
marker=.ax630c-initramfs
if [ -e "$T" ] && [ ! -e "$T/$marker" ]; then
    [ -d "$T" ] || { echo "$T is not a directory" >&2; exit 1; }
    found=$(find "$T" -mindepth 1 -maxdepth 1 -printf x -quit) ||
        { echo "cannot list $T" >&2; exit 1; }
    [ -z "$found" ] || { echo "$T is not empty and was not made by this script" >&2; exit 1; }
fi
if [ "$R" = "$T" ] || [[ "$R" == "$T"/* ]] || [[ "$T" == "$R"/* ]]; then
    echo "SYSROOT $R and OUTDIR $T overlap" >&2; exit 1
fi
rm -rf "$T"; mkdir -p "$T/bin" "$T/lib"; touch "$T/$marker"

clang "${userspace_target[@]}" --sysroot="$R" -static -O2 -Wall -Wextra -Werror \
    -fuse-ld=lld -rtlib=compiler-rt --unwindlib=none -resource-dir="$R/usr/lib/llvm23/lib/clang/23" \
    -o "$T/init" "$here/init.c"
llvm-strip "$T/init"

# dropbear is linked dynamically on Alpine: take the loader and every
# library it needs, transitively
libs=()
need() { llvm-readelf -d "$1" | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p'; }
todo=("$R/usr/sbin/dropbear" "$R/usr/bin/dropbearkey")
while [ ${#todo[@]} -gt 0 ]; do
    next=()
    for f in "${todo[@]}"; do
        for n in $(need "$f"); do
            [ "$n" = libc.musl-aarch64.so.1 ] && continue  # the loader, below
            [[ " ${libs[*]} " == *" $n "* ]] && continue
            src=
            for d in "$R/usr/lib" "$R/lib"; do
                [ -e "$d/$n" ] && { src=$d/$n; break; }
            done
            [ -n "$src" ] || { echo "$f needs $n: not in $R" >&2; exit 1; }
            libs+=("$n"); cp -L "$src" "$T/lib/$n"; next+=("$src")
        done
    done
    todo=("${next[@]}")
done
cp -L "$R/lib/ld-musl-aarch64.so.1" "$T/lib/"
cp -L "$R/bin/busybox.static" "$T/bin/busybox"
cp -L "$R/usr/sbin/dropbear" "$R/usr/bin/dropbearkey" "$T/bin/"
cp "$here/udhcpc.script" "$T/udhcpc.script"
cp "$here/nkos-migrate" "$here/slots.sh" "$T/"
# Our own udhcpc (CVE-2026-88833), built from the pinned BusyBox with the same
# fix as the SG2002 initramfs. Everything else stays busybox-static; only the
# DHCP client that init.c runs is ours.
NK_OUT=$(dirname "$R") bash "$here/build-udhcpc.sh" "$R" "$T/bin/udhcpc"
printf 'root:x:0:0:root:/root:/bin/sh\n' > "$T/passwd"
printf 'root:x:0:\ntty:x:5:\n' > "$T/group"

{
    for d in /bin /dev /dev/pts /etc /etc/dropbear /lib /mnt /proc /root /run /sys /tmp /usr /usr/lib; do
        echo "dir $d 0755 0 0"
    done
    echo "nod /dev/console 0600 0 0 c 5 1"
    echo "nod /dev/null 0666 0 0 c 1 3"
    echo "nod /dev/kmsg 0644 0 0 c 1 11"
    echo "file /init init 0755 0 0"
    echo "file /bin/busybox bin/busybox 0755 0 0"
    echo "file /bin/udhcpc bin/udhcpc 0755 0 0"
    echo "file /bin/nkos-migrate nkos-migrate 0755 0 0"
    echo "file /bin/slots.sh slots.sh 0644 0 0"
    echo "file /bin/dropbear bin/dropbear 0755 0 0"
    echo "file /bin/dropbearkey bin/dropbearkey 0755 0 0"
    echo "file /lib/ld-musl-aarch64.so.1 lib/ld-musl-aarch64.so.1 0755 0 0"
    echo "slink /lib/libc.musl-aarch64.so.1 ld-musl-aarch64.so.1 0777 0 0"
    for n in "${libs[@]}"; do
        echo "file /usr/lib/$n lib/$n 0755 0 0"
    done
    echo "slink /sbin bin 0777 0 0"
    echo "file /etc/udhcpc.script udhcpc.script 0755 0 0"
    echo "file /etc/passwd passwd 0644 0 0"
    echo "file /etc/group group 0644 0 0"
    for a in $(qemu-aarch64 "$T/bin/busybox" --list 2>/dev/null || "$T/bin/busybox" --list); do
        # udhcpc is our own patched binary installed above, not a busybox slink.
        case "$a" in busybox|udhcpc) continue;; esac
        echo "slink /bin/$a busybox 0777 0 0"
    done
} > "$T/list"
# What nkos-migrate runs; the shell has the rest built in.
for a in sh awk cat cmp cut dd gunzip head mkdir mount sed sha256sum sync tail tar tr umount; do
    check_present "the static busybox has no $a" "^slink /bin/$a " "$T/list"
done
[ "$(grep -c '^slink /bin/' "$T/list")" -gt 50 ] || { echo "busybox --list failed (needs qemu-aarch64 or binfmt)" >&2; exit 1; }
echo "initramfs list: $(grep -c . "$T/list") entries"
