#!/bin/bash
# Build the root file system image for the NanoKVM Pro (AX630C) from its
# packages. It is for the first installation and the recovery: a running system
# updates its packages (update.md).
#
#   soc/ax630c/build-rootfs.sh -o OUT -p PACKAGES
#
# OUT receives rootfs.img (F2FS) and rootfs.img.gz, the lists of the installed
# packages, their licenses and all files, the first /etc/shadow, and the package
# state. PACKAGES is the output directory of build-packages.sh.
# Needs qemu-aarch64 (package qemu-user), newuidmap and newgidmap (package
# uidmap) with subordinate IDs for the build user, f2fs-tools and Linux 6.7 or
# newer for a binfmt_misc of the user namespace (platform/README.md).
set -eo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
source "$repo/scripts/check.sh"
usage() { sed -n 2,13p "$0"; exit 2; }
out='' packages=''
while getopts o:p: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        p) packages=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] && [ -n "$packages" ] || usage
mkdir -p "$out"
source "$here/alpine.sh"
read -r _ url sha < <(grep -E '^alpine-aarch64[[:space:]]' "$repo/platform/sources.lock")
tarball=$packages/downloads/${url##*/}

if [ "${NKOS_ROOTFS_USERNS:-0}" != 1 ]; then
    echo "$sha  $tarball" | sha256sum -c --quiet
    # Root of a user namespace with the subordinate IDs, so that the files
    # get their owners without host root.
    exec env NKOS_ROOTFS_USERNS=1 unshare --user --map-root-user \
        --map-users=auto --map-groups=auto --mount --pid --fork --kill-child "$0" -o "$out" -p "$packages"
fi

# The namespace functions of the SG2002 image, with their settings for the Pro.
export NKOS_SOC=ax630c
source "$repo/platform/package-steps.sh"
register_qemu
# A staging tree of this build alone, removed on exit.
r=$(mktemp -d "$out/tree.XXXXXX")
trap 'rm -rf --one-file-system "$r"' EXIT
rm -f "$out"/rootfs.img{,.gz} "$out"/installed-{packages,licenses}.txt "$out"/{files.sha256,shadow}
tar --numeric-owner -xzf "$tarball" -C "$r"

# The build key is trusted for this installation only: the packages get the
# release signature later (scripts/sign-release.sh).
key=$(echo "$packages"/release/apk/*.pub)
install -m 0644 "$key" "$repo"/firmware/alpine/keys/*.pub "$r/etc/apk/keys/"
printf '%s\n' /mnt/nanokvm-apk/recipes/aarch64/Packages.adb "$alpine_repo/main" "$alpine_repo/community" \
    > "$r/etc/apk/repositories"
# The network services of Settings > Services and OpenVPN beside the OS, as on
# the SG2002 (platform/package-steps.sh).
BIND=$packages/release/apk:/mnt/nanokvm-apk in_chroot "$r" /sbin/apk --no-cache add nanokvm-release "${service_packages[@]}"
rmdir "$r/mnt/nanokvm-apk"
rm "$r/etc/apk/keys/${key##*/}" "$r/etc/resolv.conf"
# They are there: the server does not install them again.
mkdir -p "$r/var/lib/nanokvm/device"
: > "$r/var/lib/nanokvm/device/base-packages"
case ${NANOKVM_CHANNEL:-stable} in
    stable | beta) channel=${NANOKVM_CHANNEL:-stable} ;;
    *) echo 'Unknown NanoKVM release channel' >&2; exit 1 ;;
esac
printf '%s\n' "https://dormancygrace.github.io/NanoKVM-OS/$channel/alpine/v$alpine_branch/ax630c/Packages.adb" \
    "$alpine_repo/main" "$alpine_repo/community" > "$r/etc/apk/repositories"
# Files of Alpine's base system.
install -m 0644 "$here"/rootfs/inittab "$r/etc/"
# As nkos-slots installs them on a device: apk does not own them, so that an
# update leaves those of the running kernel.
boot=$r/usr/lib/nanokvm/boot
release=$(cat "$boot/kernel.release") modules_id=$(cat "$boot/modules.id")
mkdir -p "$r/lib/modules/.sets"
cp -al "$boot/modules/$release" "$r/lib/modules/.sets/$modules_id"
ln -s ".sets/$modules_id" "$r/lib/modules/$release"

# OpenRC and the server must agree on the installed helper paths.
for path in usr/libexec/nanokvm/{usb-gadget,usb-normal,usb-hid,usb-network,identity,ethernet,ipv6,wifi,wifi-driver} \
    usr/libexec/nanokvm/{ssh-policy,persistent-cron,memory,mss-clamp,usb-role} \
    usr/sbin/{nkos-slots,nkos-apply-updates,nkos-usb-internet,nanokvm_update_edid} \
    usr/bin/nanokvm-rustdesk usr/lib/nanokvm-npu/bin/nanokvm-ocr kvmapp/server/NanoKVM-Server \
    "lib/modules/$release/modules.dep" usr/share/nanokvm/host-sensors/nanokvm-sensors.exe \
    etc/runlevels/{boot/nkos-state,default/nanokvm-app,default/nanokvm-network}; do
    [ -e "$r/$path" ] || [ -L "$r/$path" ] || { echo "rootfs: missing $path" >&2; exit 1; }
done
[ ! -e "$r/etc/runlevels/default/nanokvm-rustdesk" ] || { echo "rootfs: RustDesk starts at boot" >&2; exit 1; }
for l in "$r"/etc/runlevels/*/*; do
    case ${l##*/} in nkos-server | nkos-usb | nkos-policy | nkos-watchdog) continue ;; esac # nanokvm-base.post-install
    [ -e "$r/etc/init.d/${l##*/}" ] || { echo "rootfs: no service ${l##*/}" >&2; exit 1; }
done
check_first_settings "$r"
# One package owns each of these libraries, ours, built for these cores.
db=$r/lib/apk/db/installed
check_absent "rootfs: Alpine's OpenSSL, zlib or musl is installed" -xE 'P:(openssl|libcrypto3|libssl3|zlib|musl)' "$db"
for pub in "$r"/etc/apk/keys/*; do
    check_present "rootfs: no package owns ${pub##*/}" -x "R:${pub##*/}" "$db"
done
awk '/^P:/ { p = substr($0, 3) } /^V:/ { print p "=" substr($0, 3) }' "$db" | LC_ALL=C sort > "$out/installed-packages.txt"
awk '/^P:/ { p = substr($0, 3) } /^V:/ { v = substr($0, 3) } /^L:/ { print p "=" v "\t" substr($0, 3) }' "$db" |
    LC_ALL=C sort > "$out/installed-licenses.txt"

# What an offline update of the next release starts from (scripts/offline_delta.py).
python3 "$repo/scripts/offline_delta.py" state "$r" > "$out/package-state"

# For check-image.sh and build-migration.sh: no tool reads a file from F2FS by
# its path.
(cd "$r" && find . -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum) > "$out/files.sha256"
install -m 0644 "$r/etc/shadow" "$out/shadow"

# The size that fits the smallest system partition (nkos-data) with 512 MiB
# left: F2FS cannot grow while it is mounted.
truncate -s 1536M "$out/rootfs.img"
mkfs.f2fs -q -f -l nkos-root "$out/rootfs.img"
sload.f2fs -f "$r" -P -t / "$out/rootfs.img" > /dev/null
fsck.f2fs -f "$out/rootfs.img" > /dev/null
gzip -k "$out/rootfs.img"
sha256sum "$out/rootfs.img.gz"
