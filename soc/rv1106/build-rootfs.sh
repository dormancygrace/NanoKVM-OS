#!/bin/bash
# Build the root file system image for the Luckfox PicoKVM Lite (RV1106).
#
#   soc/rv1106/build-rootfs.sh -o OUT -k KERNEL -v SERVER
#
# OUT receives rootfs.img (ext4): Alpine 3.25 for armv7 with the server, the
# kernel and its modules, and boot/extlinux/extlinux.conf, which U-Boot
# reads. KERNEL is the output directory of build-kernel.sh, SERVER that of
# build-server.sh, whose compiler builds the tools here.
# Needs apk.static (apk-tools 3), qemu-arm (package qemu-user), newuidmap and
# newgidmap (package uidmap) with subordinate IDs for the build user, mke2fs
# and Linux 6.7 or newer for a binfmt_misc of the user namespace
# (platform/README.md).
set -eo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
usage() { sed -n 2,13p "$0"; exit 2; }
out='' kernel='' server=''
while getopts o:k:v: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        k) kernel=$(realpath -e "$OPTARG") ;;
        v) server=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] && [ -n "$kernel" ] && [ -n "$server" ] || usage
board=rv1106g3-luckfox-picokvm-lite

if [ "${NKOS_ROOTFS_USERNS:-0}" != 1 ]; then
    mkdir -p "$out/dl"
    # Alpine minirootfs, pinned in sources.lock
    read -r _ url sha < <(grep -E '^alpine-armv7[[:space:]]' "$here/sources.lock")
    tarball=$out/dl/${url##*/}
    [ -f "$tarball" ] || curl -fL --retry 3 -o "$tarball" "$url"
    echo "$sha  $tarball" | sha256sum -c --quiet
    "$server/sdk/cc" -static -O2 -Wall -Wextra -Werror -o "$out/nanokvm_update_edid" \
        "$here/rootfs/nanokvm_update_edid.c"
    llvm-strip "$out/nanokvm_update_edid"
    # Root of a user namespace with the subordinate IDs, so that the files
    # get their owners without host root.
    exec env NKOS_ROOTFS_USERNS=1 NKOS_TARBALL="$tarball" unshare --user --map-root-user \
        --map-users=auto --map-groups=auto --mount --pid --fork --kill-child "$0" -o "$out" -k "$kernel" -v "$server"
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
# The namespace's own binfmt_misc runs the armv7 programs of the package
# scripts. F: the kernel opens qemu now, so it need not exist in the tree.
mount -t binfmt_misc binfmt_misc "$bfm"
printf '%s%s:F' ':nkos-arm:M::\x7fELF\x01\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x02\x00\x28\x00:\xff\xff\xff\xff\xff\xff\xff\x00\xff\xff\xff\xff\xff\xff\xff\xff\xfe\xff\xff\xff:' \
    /usr/bin/qemu-arm > "$bfm/register"

rm -f "$out/rootfs.img"
tar --numeric-owner -xzf "$NKOS_TARBALL" -C "$r"
mount --rbind /dev "$r/dev"
mount -t proc proc "$r/proc"
cp -L /etc/resolv.conf "$r/etc/resolv.conf"
source "$here/alpine.sh"
printf '%s\n' "$alpine_repo/main" \
    "$alpine_repo/community" > "$r/etc/apk/repositories"
# libssl3 to libcurl: the libraries NanoKVM-Server links against. iproute2 and
# ethtool for ethernet (busybox ip has no monitor); nftables for the USB
# network's internet sharing; avahi (with D-Bus) for mDNS; dnsmasq for the
# USB network's DHCP and DNS; openresolv, which keeps the DNS servers of each
# source (DHCP, DHCPv6, manual) apart as on the SG2002; tzdata for the time
# zone setting; e2fsprogs-extra, sfdisk and partx for nkos-root.
chroot "$r" /sbin/apk --no-cache add "${image_packages[@]}"
# Let apk replace the distribution library and track the new owner.
# Only locally built packages are installed offline without signatures.
zver=$(awk '$2 == "ZLIBNG_VERSION" {gsub(/"/, "", $3); print $3}' "$server/zlib/zlib.h")
test -n "$zver"
payload="$r/tmp/nkos-zlib"
install -Dm755 "$server/zlib/libz.so.1" "$payload/usr/lib/libz.so.1"
llvm-strip "$payload/usr/lib/libz.so.1"
install -Dm644 "$server/zlib-src/LICENSE.md" "$payload/usr/share/licenses/nanokvm-zlib/LICENSE.md"
apk.static mkpkg -I name:nanokvm-zlib -I "version:$zver-r0" -I arch:armv7 -I license:Zlib \
    -I "description:zlib-ng for the PicoKVM Lite" -I "depends:so:libc.musl-armv7.so.1" \
    -I "provides:zlib=1.3.2-r100 so:libz.so.1=1.3.2" -I replaces:zlib \
    -F "$payload" -o "$r/tmp/nanokvm-zlib.apk"
chroot "$r" /sbin/apk --no-network --repositories-file /dev/null --allow-untrusted add /tmp/nanokvm-zlib.apk
cmp "$payload/usr/lib/libz.so.1" "$r/usr/lib/libz.so.1"
rm -rf "$payload" "$r/tmp/nanokvm-zlib.apk"
chroot "$r" /sbin/apk info -v 2>/dev/null | sort > "$out/image-packages.txt"

# root's password: "root", as on the SG2002 system.
printf 'root:root\n' | chroot "$r" chpasswd
umount -l "$r/dev" "$r/proc"
rm "$r/etc/resolv.conf"

cp -r "$here/rootfs/etc/." "$r/etc/"
# The kernel and what U-Boot reads to start it.
mkdir -p "$r/boot/extlinux"
install -m 0644 "$here/rootfs/boot/extlinux/extlinux.conf" "$r/boot/extlinux/extlinux.conf"
install -m 0644 "$kernel/zImage" "$kernel/uImage" "$kernel/$board.dtb" "$r/boot/"
# Alpine assumes the bpf syscall exists. Keep every other sysctl intact.
if grep -qx '# CONFIG_BPF_SYSCALL is not set' "$here/kernel/config"; then
    sed -i '/^kernel\.unprivileged_bpf_disabled[[:space:]]*=/d' "$r/usr/lib/sysctl.d/00-alpine.conf"
fi
# Time as on the SG2002 system; the board's RTC has no battery. One Chrony
# configuration, /etc/chrony.conf, for the daemon, the server's time
# settings, and the restart wrapper the server runs.
install -m 0644 "$repo/firmware/alpine/etc/chrony.conf" "$r/etc/chrony.conf"
rm -f "$r/etc/chrony/chrony.conf"
printf '%s\n' 'cfgfile="/etc/chrony.conf"' > "$r/etc/conf.d/chronyd"
install -D -m 0755 "$repo/firmware/alpine/compat/nanokvm-import-ssh-config" "$r/usr/libexec/nanokvm/import-ssh-config"
install -m 0755 "$repo/firmware/alpine/openrc/nanokvm-ssh" "$r/etc/init.d/nanokvm-ssh"
install -m 0755 "$repo/firmware/alpine/compat/ssh-policy" "$r/usr/libexec/nanokvm/ssh-policy"
chmod 0755 "$r"/etc/init.d/nkos-*
install -m 0755 "$out/nanokvm_update_edid" "$r/usr/sbin/"
# The monitor profiles of the other boards. The TC358743 takes up to
# 1920x1200 at 60 Hz: the stock profile, Full HD, is the default one, which
# nkos-video installs until another is chosen.
profiles=$r/usr/share/nanokvm/edid
bash "$repo/platform/build-edid.sh" python3 "$profiles"
ln -s NanoKVM-stock.bin "$profiles/default.bin"
# The kernel's modules: the HDMI capture drivers, which nkos-video loads, and
# the rest of the modular options.
cp -r "$kernel/modules/lib/." "$r/lib/"
# The server where the SG2002 system has it, with the capture library and the
# web UI.
install -m 0755 "$server/server-out/nkos-update" "$server/server-out/nkos-standby" "$r/usr/sbin/"
install -D -m 0755 "$server/server-out/NanoKVM-Server" "$r/kvmapp/server/NanoKVM-Server"
install -D -m 0755 "$server/native/libkvm.so" "$r/kvmapp/server/dl_lib/libkvm.so"
install -D -m 0755 "$server/native/usb-audio-capture" "$r/kvmapp/system/bin/usb-audio-capture"
cp -r "$server/images/web" "$r/kvmapp/server/web"
# The server's helpers: BitTorrent downloads of disk images, and the USB
# network (its address, DHCP and DNS, internet sharing), which usb-network runs
# and the nanokvm-usb-internet service watches while NCM or RNDIS is on.
for t in nkos-torrent nkos-usb-internet; do
    install -m 0755 "$server/server-out/$t" "$r/usr/sbin/$t"
done
# The USB printer (usb-ipp starts nkos-ipp before the gadget binds) and the
# webcam (usb-uvc starts nkos-uvc after it), which usb-gadget runs.
install -D -m 0755 "$server/ipp/nkos-ipp" "$r/usr/libexec/nanokvm/nkos-ipp"
install -m 0755 "$server/ipp/nkos-ipp-engine" "$r/usr/libexec/nanokvm/nkos-ipp-engine"
install -D -m 0644 "$server/ipp/cups-LICENSE" "$r/usr/share/licenses/nanokvm/cups-LICENSE"
install -m 0755 "$repo/kvmapp/system/init.d/usb-ipp" "$r/usr/libexec/nanokvm/usb-ipp"
install -m 0755 "$server/native/nkos-uvc" "$r/usr/libexec/nanokvm/nkos-uvc"
install -m 0755 "$repo/kvmapp/system/init.d/usb-uvc" "$r/usr/libexec/nanokvm/usb-uvc"
install -m 0755 "$server/native/nkos-agent" "$r/usr/libexec/nanokvm/nkos-agent"
install -m 0755 "$repo/kvmapp/system/init.d/usb-agent" "$r/usr/libexec/nanokvm/usb-agent"
install -D -m 0755 "$repo/firmware/alpine/compat/usb-network" "$r/usr/libexec/nanokvm/usb-network"
install -m 0755 "$repo/firmware/alpine/openrc/nanokvm-usb-internet" "$r/etc/init.d/nanokvm-usb-internet"
install -m 0755 "$repo/firmware/alpine/compat/identity" "$r/usr/libexec/nanokvm/identity"
install -m 0755 "$here/rootfs/usb-role" "$r/usr/libexec/nanokvm/usb-role"
# The USB gadget script of the SG2002 system, where the server runs it; the
# USB settings live in /etc/nkos/usb.
install -D -m 0755 "$repo/kvmapp/system/init.d/usb-gadget" "$r/usr/libexec/nanokvm/usb-gadget"
# The two compositions' scripts, which the server copies over the active one
# for a USB settings change, as the SG2002 application package has them.
install -m 0755 "$repo/kvmapp/system/init.d/usb-gadget" "$r/usr/libexec/nanokvm/usb-normal"
install -m 0755 "$repo/kvmapp/system/init.d/usb-hid" "$r/usr/libexec/nanokvm/usb-hid"
# Ethernet as on the SG2002: the nanokvm-network service runs ethernet; its
# settings are the /boot/eth.* files, here in the root file system.
install -m 0755 "$repo/firmware/alpine/openrc/nanokvm-network" "$r/etc/init.d/nanokvm-network"
install -D -m 0755 "$repo/kvmapp/system/init.d/ethernet" "$r/usr/libexec/nanokvm/ethernet"
mkdir -p "$r/boot"
# The board has no Wi-Fi; the server and nanokvm-network still run the
# SG2002's scripts, which find no interface.
install -D -m 0755 "$repo/soc/sg2002/rootfs/kvmapp/system/init.d/wifi-driver" \
    "$r/usr/libexec/nanokvm/wifi-driver"
install -m 0755 "$repo/kvmapp/system/init.d/wifi" "$r/usr/libexec/nanokvm/wifi"
install -D -m 0644 "$repo/soc/sg2002/rootfs/modprobe.d/nanokvm-wifi.conf" "$r/etc/modprobe.d/nanokvm-wifi.conf"
install -m 0755 "$repo/firmware/alpine/compat/wpa-passphrase-compat" "$r/usr/libexec/nanokvm/wpa-passphrase-compat"
# mDNS as on the SG2002: nanokvm-mdns starts avahi-daemon unless the server's
# setting turned it off (/etc/nkos/mdns_disabled).
install -m 0755 "$repo/firmware/alpine/openrc/nanokvm-mdns" "$r/etc/init.d/nanokvm-mdns"
# The system policy of the SG2002: its sysctl settings (queueing, TCP, panic,
# multihoming, hardening), the sshd limits, and the scripts nkos-policy runs
# at boot: the TCP MSS clamp and the swap settings, which the server changes
# through /usr/libexec/nanokvm/memory.
install -m 0644 "$repo"/firmware/alpine/etc/sysctl.d/*.conf "$r/etc/sysctl.d/"
install -D -m 0644 "$repo/firmware/alpine/etc/ssh/sshd_config.d/10-nanokvm-limits.conf" \
    "$r/etc/ssh/sshd_config.d/10-nanokvm-limits.conf"
# Root signs in with its password as on the SG2002, within those limits.
printf 'PermitRootLogin yes\n' > "$r/etc/ssh/sshd_config.d/00-nanokvm-root.conf"
# Scheduled tasks: crond reads the crontabs in /etc/nkos/cron/crontabs, where
# persistent-cron (run by nkos-policy) points the spool, and runs them
# through run-task.
for s in mss-clamp memory persistent-cron; do
    install -m 0755 "$repo/kvmapp/system/init.d/$s" "$r/usr/libexec/nanokvm/$s"
done
install -m 0755 "$repo/firmware/alpine/compat/nanokvm-run-task" "$r/usr/libexec/nanokvm/run-task"
# Diagnostics > Prepare archive for developers runs dev-archive.
install -m 0755 "$repo/firmware/alpine/compat/nanokvm-dev-archive" "$r/usr/libexec/nanokvm/dev-archive"
# The headless-Linux console helper: its script and the read-only FAT disk
# that usb-gadget attaches with USB serial, built as platform/build.sh does.
sc=$r/kvmapp/system/share/serial-console
install -D -m 0755 "$repo/firmware/services/nanokvm-serial-console.sh" "$sc/nanokvm-serial-console.sh"
python3 "$repo/scripts/build-serial-console-disk.py" \
    --script "$repo/firmware/services/nanokvm-serial-console.sh" --output "$sc/nanokvm-serial-console.img"
chmod 0644 "$sc/nanokvm-serial-console.img"
# What the device finds out about itself: no settings.
mkdir -p "$r/var/lib/nanokvm/device"
# The release files the SG2002's nanokvm-release package carries (as
# platform/package-steps.sh writes them): the server shows the version and
# reports it over Redfish and IPMI.
version=${NANOKVM_VERSION:-$(sed -n 's/^NANOKVM_VERSION=//p' "$repo/firmware/alpine/release.env")}
commit=$(git -C "$repo" rev-parse HEAD 2>/dev/null || echo unknown)
[ -z "$(git -C "$repo" status --porcelain 2>/dev/null)" ] || commit=$commit-dirty
printf 'NAME="NanoKVM OS"\nVERSION="%s"\nALPINE_VERSION="%s"\nBUILD_PROFILE="stock"\nSOURCE_COMMIT="%s"\n' \
    "$version" "$alpine_branch" "$commit" > "$r/etc/nanokvm-release"
printf 'stock\n' > "$r/etc/nanokvm-build-profile"
printf '%s\n' "${version#v}" > "$r/kvmapp/version"
# IPv6: ipv6 applies the saved setting when ethernet and wifi bring an
# interface up, and runs the DHCPv6 client through dhcpv6. The image runs no
# udev, so the SG2002's udev rule for interfaces added later has nothing to
# do here: wifi applies it to wlan0 itself.
for s in dhcpv6 dhcpv6-event; do
    install -m 0755 "$repo/server-cpp/data/network-scripts/nanokvm-$s" "$r/usr/libexec/nanokvm/$s"
done
install -m 0755 "$repo/server-cpp/data/network-scripts/ipv6" "$r/usr/libexec/nanokvm/ipv6"
# crond and the server use /etc/crontabs: a link there, as the SG2002's
# nanokvm-base makes it, with Alpine's crontab moved in.
mkdir -p -m 0700 "$r/etc/nkos/cron/crontabs"
cp -a "$r/etc/crontabs/." "$r/etc/nkos/cron/crontabs/"
rm -rf "$r/etc/crontabs"
ln -s /etc/nkos/cron/crontabs "$r/etc/crontabs"
# Smaller parts of the SG2002 system: the TOTP reset command, the UPS
# selector check before upsd starts, the AI agent's instructions and the
# video state links in /kvmapp/kvm.
install -m 0755 "$repo/firmware/alpine/compat/nkos-totp-reset" "$r/usr/sbin/nkos-totp-reset"
install -m 0644 "$repo/firmware/alpine/etc/conf.d/nut-upsd" "$r/etc/conf.d/nut-upsd"
install -D -m 0644 "$repo/kvmapp/zeroclaw/instructions.md" "$r/kvmapp/zeroclaw/instructions.md"
mkdir -p "$r/kvmapp/kvm"
for f in height now_fps state width wifi_state; do ln -s "/run/nanokvm/$f" "$r/kvmapp/kvm/$f"; done
# /data, where the server keeps disk images, the user disk and files: a
# directory of the root file system.
mkdir -p "$r/data"
# Both markers make the server keep the USB settings in /etc/nkos/usb too.
install -D -m 0644 "$repo/kvmapp/system/usb-flags-layout" "$r/usr/share/nanokvm/usb-flags-layout"
mkdir -p "$r/etc/nkos/usb"
touch "$r/etc/nkos/usb/.layout-v1"
# The server's DHCP integration, as it installs it at its start: udhcpc
# leaves /etc/resolv.conf to openresolv and the hooks, so the first lease of
# a new image, which comes before the server, keeps a manual DNS setting.
for d in post-bound post-renew; do
    for h in 99-nanokvm-dns 99-nanokvm-gateway 98-nanokvm-wifi-source; do
        install -D -m 0755 "$repo/server-cpp/data/network-scripts/$h" "$r/etc/udhcpc/$d/$h"
    done
done
install -D -m 0755 "$repo/server-cpp/data/network-scripts/98-nanokvm-wifi-source" \
    "$r/etc/udhcpc/post-deconfig/98-nanokvm-wifi-source"
printf '%s\n' 'RESOLV_CONF="no" # NanoKVM: openresolv owns /etc/resolv.conf' >> "$r/etc/udhcpc/udhcpc.conf"
# OpenRC and the server must agree on the installed helper paths.
for helper in usb-gadget usb-normal usb-hid usb-network identity ethernet ipv6 wifi wifi-driver \
              ssh-policy persistent-cron memory mss-clamp usb-role usb-agent nkos-agent; do
    [ -x "$r/usr/libexec/nanokvm/$helper" ] || { echo "rootfs: missing helper $helper" >&2; exit 1; }
done
for script in "$r"/etc/init.d/S[0-9][0-9]*; do
    if [ -e "$script" ] || [ -L "$script" ]; then
        echo "rootfs: unexpected numbered init script $script" >&2
        exit 1
    fi
done
for s in devfs dmesg sysfs; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/sysinit/$s"; done
for s in nkos-root nkos-state swclock hostname bootmisc sysctl seedrng syslog; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/boot/$s"; done
# nanokvm-network in default, as on the SG2002: after sysctl (boot), so the
# interfaces it brings up get the default qdisc of sysctl.d.
for s in nkos-crypto nanokvm-network chronyd nanokvm-ssh nanokvm-mdns nkos-policy nkos-watchdog nkos-usb nanokvm-usb-internet nkos-video nkos-server crond; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/default/$s"; done
for s in killprocs savecache mount-ro; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/shutdown/$s"; done
for l in "$r"/etc/runlevels/*/*; do
    [ -e "$r/etc/init.d/${l##*/}" ] || { echo "rootfs: no service ${l##*/}" >&2; exit 1; }
done
# The server's libraries must be the image's: every one it needs is here.
for lib in $(llvm-readelf -d "$r/kvmapp/server/NanoKVM-Server" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
    [ -e "$r/usr/lib/$lib" ] || [ -e "$r/lib/$lib" ] || [ -e "$r/kvmapp/server/dl_lib/$lib" ] ||
        { echo "rootfs: NanoKVM-Server needs $lib" >&2; exit 1; }
done

# U-Boot reads the kernel from this file system: without the features its
# ext4 code does not know. A fixed size; nkos-root grows it on the card.
mke2fs -q -t ext4 -L nkos-root -O ^orphan_file,^metadata_csum_seed -d "$r" -E root_owner=0:0 "$out/rootfs.img" 512M
sha256sum "$out/rootfs.img"
