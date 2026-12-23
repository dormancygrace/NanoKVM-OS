#!/bin/bash
# Build the root file system image for the NanoKVM Pro (AX630C).
#
#   soc/ax630c/build-rootfs.sh -o OUT -s SYSROOT -m MODULES -v SERVER
#
# OUT receives rootfs.img (ext4) and rootfs.img.gz. SYSROOT is the Alpine 3.25
# aarch64 root that build-kernel.sh takes; nkos-boot-ok is built against it.
# MODULES is OUT/modules of build-kernel.sh, SERVER the output directory of
# build-server.sh.
# Needs apk.static (apk-tools 3), qemu-aarch64 (package qemu-user), newuidmap and newgidmap (package
# uidmap) with subordinate IDs for the build user, mke2fs and Linux 6.7 or
# newer for a binfmt_misc of the user namespace (platform/README.md).
set -eo pipefail

here=$(cd "$(dirname "$0")" && pwd)
source "$here/userspace-target.sh"
repo=$(cd "$here/../.." && pwd)
usage() { sed -n 2,12p "$0"; exit 2; }
out='' sysroot='' modules='' server=''
while getopts o:s:m:v: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        s) sysroot=$(realpath -e "$OPTARG") ;;
        m) modules=$(realpath -e "$OPTARG") ;;
        v) server=$(realpath -e "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] && [ -n "$sysroot" ] && [ -n "$modules" ] && [ -n "$server" ] || usage

if [ "${NKOS_ROOTFS_USERNS:-0}" != 1 ]; then
    mkdir -p "$out/dl"
    # Alpine minirootfs, pinned in platform/sources.lock
    read -r _ url sha < <(grep -E '^alpine-aarch64[[:space:]]' "$repo/platform/sources.lock")
    tarball=$out/dl/${url##*/}
    [ -f "$tarball" ] || curl -fL --retry 3 -o "$tarball" "$url"
    echo "$sha  $tarball" | sha256sum -c --quiet
    for tool in nkos-boot-ok nkos-optee nkos-shutdown nanokvm_update_edid; do
        clang "${userspace_target[@]}" --sysroot="$sysroot" -static -O2 -Wall -Wextra -Werror \
            -fuse-ld=lld -rtlib=compiler-rt --unwindlib=none -resource-dir="$sysroot/usr/lib/llvm23/lib/clang/23" \
            -o "$out/$tool" "$here/rootfs/$tool.c"
        llvm-strip "$out/$tool"
    done
    # Root of a user namespace with the subordinate IDs, so that the files
    # get their owners without host root.
    exec env NKOS_ROOTFS_USERNS=1 NKOS_TARBALL="$tarball" unshare --user --map-root-user \
        --map-users=auto --map-groups=auto --mount --pid --fork --kill-child "$0" -o "$out" -s "$sysroot" -m "$modules" -v "$server"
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
source "$here/alpine.sh"
printf '%s\n' "$alpine_repo/main" \
    "$alpine_repo/community" > "$r/etc/apk/repositories"
# libssl3 to libcurl: the libraries NanoKVM-Server links against. iproute2
# and ethtool for ethernet (busybox ip has no monitor); wpa_supplicant,
# hostapd, iw and nftables for wifi; avahi (with D-Bus) for mDNS; dnsmasq
# for the USB network's DHCP and DNS; openresolv, which keeps the DNS servers
# of each source (DHCP, DHCPv6, manual) apart as on the SG2002; tzdata for
# the time zone setting.
# The base set of the SG2002 comes from its recipes, so that a package added
# there is not forgotten here.
base_packages=()
for p in $(sed -n 's/^depends="\(.*\)"$/\1/p' "$repo"/firmware/alpine/packages/nanokvm-{release,base}/APKBUILD); do
    case ${p%%[<>=]*} in
        !*) ;;
        nanokvm-exfatprogs1) base_packages+=(exfatprogs) ;;
        # Installed below.
        nanokvm-openssl3 | nanokvm-zlib | nanokvm-rustdesk | nanokvm-host-sensors) ;;
        # Files of the image, or the Pro has its own.
        nanokvm | nanokvm-app-helpers | nanokvm-ipmi-server | nanokvm-base | nanokvm-keys | nanokvm-web | \
        nanokvm-kernel | nanokvm-kmod | nanokvm-firmware | nanokvm-bootloader | nanokvm-musl | nanokvm-tpu | \
        nanokvm-model-screen) ;;
        nanokvm*) echo "Decide what the Pro does for ${p%%[<>=]*} of the SG2002" >&2; exit 1 ;;
        *) base_packages+=("${p%%[<>=]*}") ;;
    esac
done
[ ${#base_packages[@]} -gt 20 ]
chroot "$r" /sbin/apk --no-cache add "${image_packages[@]}" "${base_packages[@]}"
# The network services are there: the server does not install them again.
mkdir -p "$r/etc/kvm"
: > "$r/etc/kvm/base-packages"
# Let apk replace the distribution library and track the new owner.
# Only locally built packages are installed offline without signatures.
install_local() { # PAYLOAD NAME VERSION LICENSE DESCRIPTION [mkpkg option...]
    apk.static mkpkg -I "name:$2" -I "version:$3" -I arch:aarch64 -I "license:$4" -I "description:$5" "${@:6}" \
        -F "$1" -o "$r/tmp/$2.apk"
    chroot "$r" /sbin/apk --no-network --repositories-file /dev/null --allow-untrusted add "/tmp/$2.apk"
    rm "$r/tmp/$2.apk"
}
zver=$(awk '$2 == "ZLIBNG_VERSION" {gsub(/"/, "", $3); print $3}' "$server/zlib/zlib.h")
test -n "$zver"
payload="$r/tmp/nkos-zlib"
install -Dm755 "$server/zlib/libz.so.1" "$payload/usr/lib/libz.so.1"
llvm-strip "$payload/usr/lib/libz.so.1"
install -Dm644 "$server/zlib-src/LICENSE.md" "$payload/usr/share/licenses/nanokvm-zlib/LICENSE.md"
install_local "$payload" nanokvm-zlib "$zver-r0" Zlib "zlib-ng for NanoKVM Pro" \
    -I "depends:so:libc.musl-aarch64.so.1" -I "provides:zlib=1.3.2-r100 so:libz.so.1=1.3.2" -I replaces:zlib
cmp "$payload/usr/lib/libz.so.1" "$r/usr/lib/libz.so.1"
rm -rf "$payload"
# Preserve Alpine's TLS configuration. Refuse to displace a newer package.
ssl=$server/openssl
ver=$(awk -F= '/^(MAJOR|MINOR|PATCH)=/ {v[$1]=$2} END {print v["MAJOR"] "." v["MINOR"] "." v["PATCH"]}' "$ssl/VERSION.dat")
for pkg in libcrypto3 libssl3; do
    if ! chroot "$r" /sbin/apk info -e "$pkg=$ver-r0" >/dev/null; then
        echo "Check OpenSSL $ver against the installed $pkg before replacing it" >&2
        exit 1
    fi
done
payload="$r/tmp/nkos-openssl"
mkdir -p "$payload/etc/ssl" "$payload/usr/lib/engines-3"
cp "$r"/etc/ssl/{ct_log_list,openssl}.cnf{,.dist} "$payload/etc/ssl/"
install -m755 "$ssl"/lib{crypto,ssl}.so.3 "$payload/usr/lib/"
install -m755 "$ssl"/engines/{afalg,capi,loader_attic,padlock}.so "$payload/usr/lib/engines-3/"
install -Dm755 "$ssl/providers/legacy.so" "$payload/usr/lib/ossl-modules/legacy.so"
install -Dm755 "$ssl/apps/openssl" "$payload/usr/bin/openssl"
install -Dm644 "$ssl/LICENSE.txt" "$payload/usr/share/licenses/nanokvm-openssl/LICENSE.txt"
llvm-strip --strip-unneeded "$payload"/usr/{bin/openssl,lib/*.so.3,lib/*/*.so}
install_local "$payload" nanokvm-openssl "$ver-r0" Apache-2.0 "OpenSSL for NanoKVM Pro" \
    -I "depends:so:libc.musl-aarch64.so.1" -I "replaces:openssl libcrypto3 libssl3" \
    -I "provides:openssl=$ver-r0 libcrypto3=$ver-r0 libssl3=$ver-r0 so:libcrypto.so.3=3 so:libssl.so.3=3 cmd:openssl=$ver-r0"
for lib in libcrypto.so.3 libssl.so.3; do
    cmp "$payload/usr/lib/$lib" "$r/usr/lib/$lib"
done
rm -rf "$payload"
# One provider owns OpenSSL, as on the SG2002: ours, built for these cores.
! grep -qxE 'P:(openssl|libcrypto3|libssl3)' "$r/lib/apk/db/installed" ||
    { echo "rootfs: Alpine's OpenSSL is installed" >&2; exit 1; }
# RustDesk, and the agents for the managed computer. Both stay off until they
# are switched on. Their packages take effect here without the versions of the
# server that the SG2002's ones ask for: the image is built as one set.
cp -r "$server/rustdesk" "$r/tmp/payload"
rustdesk=$repo/firmware/alpine/packages/nanokvm-rustdesk/nanokvm-rustdesk
install_local "$r/tmp/payload" nanokvm-rustdesk "$(cat "$server/rustdesk.version")" AGPL-3.0-only \
    "RustDesk HDMI and USB HID endpoint for NanoKVM OS" -I depends:openrc --script "pre-deinstall:$rustdesk.pre-deinstall"
rm -rf "$r/tmp/payload"
cp -r "$server/host-sensors" "$r/tmp/payload"
install_local "$r/tmp/payload" nanokvm-host-sensors "$(cat "$server/host-sensors.version")" \
    "$(jq -r .license "$repo/addons/host-sensors/addon.json")" "$(jq -r .description "$repo/addons/host-sensors/addon.json")"
rm -rf "$r/tmp/payload"

# root's password where no stock system provides one (the full eMMC image):
# "root", as on the SG2002 system. On the stock partition /init replaces it.
printf 'root:root\n' | chroot "$r" chpasswd
umount -l "$r/dev" "$r/proc"
rm "$r/etc/resolv.conf"

cp -r "$here/rootfs/etc/." "$r/etc/"
# Both localmount and mount-ro must leave the loop backing mount for PID 1.
printf '\nno_umounts="$no_umounts /media/stock"\n' >> "$r/etc/rc.conf"
# Alpine assumes the bpf syscall exists. Keep every other sysctl intact.
if grep -qx '# CONFIG_BPF_SYSCALL is not set' "$here/kernel/config"; then
    sed -i '/^kernel\.unprivileged_bpf_disabled[[:space:]]*=/d' "$r/usr/lib/sysctl.d/00-alpine.conf"
fi
# Time as on the SG2002 system; the board has no RTC. One Chrony
# configuration, /etc/chrony.conf, for the daemon, the server's time
# settings and nkos-state, and the restart wrapper the server runs.
install -m 0644 "$repo/firmware/alpine/etc/chrony.conf" "$r/etc/chrony.conf"
rm -f "$r/etc/chrony/chrony.conf"
printf '%s\n' 'cfgfile="/etc/chrony.conf"' > "$r/etc/conf.d/chronyd"
install -D -m 0755 "$repo/firmware/alpine/compat/nanokvm-import-ssh-config" "$r/usr/libexec/nanokvm/import-ssh-config"
install -m 0755 "$repo/firmware/alpine/openrc/nanokvm-ssh" "$r/etc/init.d/nanokvm-ssh"
install -m 0755 "$repo/firmware/alpine/compat/ssh-policy" "$r/usr/libexec/nanokvm/ssh-policy"
chmod 0755 "$r"/etc/init.d/nkos-*
install -m 0755 "$out"/{nkos-boot-ok,nkos-optee,nkos-shutdown,nanokvm_update_edid} "$here/rootfs/nkos-slots" "$r/usr/sbin/"
install -m 0644 "$here/bringup/slots.sh" "$r/usr/libexec/nanokvm/slots.sh"
# Updates are signed with the release key.
install -m 0644 "$repo"/firmware/alpine/keys/nkos-release-ec-*.pub "$r/etc/apk/keys/"
profiles=$r/usr/share/nanokvm/edid
bash "$repo/platform/build-edid.sh" python3 "$profiles" --pro
python3 "$here/tools/edid-audio.py" "$profiles"/NanoKVM-monitor-*.bin \
    "$profiles"/NanoKVM-portrait-*.bin "$profiles/NanoKVM-final-video-profiles.bin"
mkdir -p "$r/media/stock"
# The kernel's modules (the HDMI capture drivers, which nkos-video loads, and
# the rest of the modular options), the Wi-Fi driver and its firmware.
cp -r "$modules/lib/." "$r/lib/"
# The server where the SG2002 system has it, with the capture library and the
# web UI.
install -m 0755 "$server/server-out/nkos-update" "$server/server-out/nkos-standby" "$r/usr/sbin/"
install -D -m 0755 "$server/server-out/NanoKVM-Server" "$r/kvmapp/server/NanoKVM-Server"
install -D -m 0755 "$server/native/libkvm.so" "$r/kvmapp/server/dl_lib/libkvm.so"
install -D -m 0755 "$server/native/usb-audio-capture" "$r/kvmapp/system/bin/usb-audio-capture"
install -D -m 0755 "$server/native/axrun" "$r/usr/bin/axrun"
install -D -m 0755 "$server/native/libaxnpu.so" "$r/usr/lib/libaxnpu.so"
install -D -m 0755 "$server/native/nanokvm-ocr" "$r/usr/lib/nanokvm-npu/bin/nanokvm-ocr"
install -D -m 0755 "$server/native/nanokvm-screen" "$r/usr/lib/nanokvm-npu/bin/nanokvm-screen"
install -d "$r/usr/lib/nanokvm-npu/models"
install -m 0644 "$server/ocr/models"/{cyr.axmodel,cyr.txt,sure.axmodel,screen.axmodel,latin.map,{latin,cyr}-{160,640}.axmodel} "$r/usr/lib/nanokvm-npu/models/"
install -m 0644 "$server/ocr/models"/ocr-{det.axmodel,rec.axmodel,dict.txt} "$r/usr/lib/nanokvm-npu/models/"
install -D -m 0644 "$here/../sg2002/tpu/models/LICENSE.PaddleOCR" "$r/usr/share/licenses/nanokvm/LICENSE.PaddleOCR"
install -D -m 0644 "$here/rootfs/NOTICE.ocr" "$r/usr/share/licenses/nanokvm/NOTICE.ocr"
install -D -m 0644 "$server/npu/LICENSE" "$r/usr/share/licenses/nanokvm/axera-npu-LICENSE"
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
# The status screen on the mini-display (nkos-display).
install -D -m 0755 "$server/kvm_system/kvm_system" "$r/kvmapp/kvm_system/kvm_system"
install -m 0755 "$repo/kvmapp/system/init.d/usb-uvc" "$r/usr/libexec/nanokvm/usb-uvc"
install -D -m 0755 "$repo/firmware/alpine/compat/usb-network" "$r/usr/libexec/nanokvm/usb-network"
install -m 0755 "$repo/firmware/alpine/openrc/nanokvm-usb-internet" "$r/etc/init.d/nanokvm-usb-internet"
install -m 0755 "$repo/firmware/alpine/compat/identity" "$r/usr/libexec/nanokvm/identity"
install -m 0755 "$here/rootfs/usb-role" "$r/usr/libexec/nanokvm/usb-role"
# The USB gadget script of the SG2002 system, where the server runs it; the
# USB settings live in /etc/kvm/usb.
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
# Wi-Fi as on the SG2002: nanokvm-network runs wifi, which loads the
# driver through wifi-driver while Wi-Fi is on; udev does not load it.
install -D -m 0755 "$repo/soc/sg2002/rootfs/kvmapp/system/init.d/wifi-driver" \
    "$r/usr/libexec/nanokvm/wifi-driver"
install -m 0755 "$repo/kvmapp/system/init.d/wifi" "$r/usr/libexec/nanokvm/wifi"
install -D -m 0644 "$repo/soc/sg2002/rootfs/modprobe.d/nanokvm-wifi.conf" "$r/etc/modprobe.d/nanokvm-wifi.conf"
install -m 0755 "$repo/firmware/alpine/compat/wpa-passphrase-compat" "$r/usr/libexec/nanokvm/wpa-passphrase-compat"
# mDNS as on the SG2002: nanokvm-mdns starts avahi-daemon unless the server's
# setting turned it off (/etc/kvm/mdns_disabled).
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
# Scheduled tasks: crond reads the crontabs in /etc/kvm/cron/crontabs, where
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
mkdir -p -m 0700 "$r/etc/kvm/cron/crontabs"
cp -a "$r/etc/crontabs/." "$r/etc/kvm/cron/crontabs/"
rm -rf "$r/etc/crontabs"
ln -s /etc/kvm/cron/crontabs "$r/etc/crontabs"
# Smaller parts of the SG2002 system: the TOTP reset command, the UPS
# selector check before upsd starts, the AI agent's instructions and the
# video state links in /kvmapp/kvm.
install -m 0755 "$repo/firmware/alpine/compat/nkos-totp-reset" "$r/usr/sbin/nkos-totp-reset"
install -m 0644 "$repo/firmware/alpine/etc/conf.d/nut-upsd" "$r/etc/conf.d/nut-upsd"
install -D -m 0644 "$repo/kvmapp/zeroclaw/instructions.md" "$r/kvmapp/zeroclaw/instructions.md"
mkdir -p "$r/kvmapp/kvm"
for f in height now_fps state width wifi_state; do ln -s "/run/nanokvm/$f" "$r/kvmapp/kvm/$f"; done
# /data: the stock system's, mounted by nkos-data.
mkdir -p "$r/data"
# Both markers make the server keep the USB settings in /etc/kvm/usb too.
install -D -m 0644 "$repo/kvmapp/system/usb-flags-layout" "$r/usr/share/nanokvm/usb-flags-layout"
mkdir -p "$r/etc/kvm/usb"
touch "$r/etc/kvm/usb/.layout-v1"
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
              ssh-policy persistent-cron memory mss-clamp usb-role; do
    [ -x "$r/usr/libexec/nanokvm/$helper" ] || { echo "rootfs: missing helper $helper" >&2; exit 1; }
done
for script in "$r"/etc/init.d/S[0-9][0-9]*; do
    if [ -e "$script" ] || [ -L "$script" ]; then
        echo "rootfs: unexpected numbered init script $script" >&2
        exit 1
    fi
done
for s in devfs dmesg sysfs; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/sysinit/$s"; done
for s in nkos-state nkos-ssh-state swclock hostname bootmisc sysctl seedrng syslog; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/boot/$s"; done
# nanokvm-network in default, as on the SG2002: after sysctl (boot), so the
# interfaces it brings up get the default qdisc of sysctl.d.
for s in nanokvm-network chronyd nanokvm-ssh nanokvm-mdns nkos-policy nkos-data nkos-boot-ok nkos-watchdog nkos-slots nkos-packages nkos-usb nanokvm-usb-internet nkos-video nkos-npu nkos-server nkos-display crond; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/default/$s"; done
for s in killprocs savecache mount-ro; do ln -s "/etc/init.d/$s" "$r/etc/runlevels/shutdown/$s"; done
for l in "$r"/etc/runlevels/*/*; do
    [ -e "$r/etc/init.d/${l##*/}" ] || { echo "rootfs: no service ${l##*/}" >&2; exit 1; }
done
# What nkos-packages takes for the image's own.
mkdir -p "$r/usr/share/nkos"
{
    sed -n 's/^\([a-z0-9][^<>=~@]*\).*/package \1/p' "$r/etc/apk/world"
    (cd "$r/etc/runlevels" && find . -type l) | sed 's|^\./|service |'
} > "$r/usr/share/nkos/image-packages"

mke2fs -q -t ext4 -L nkos-root -d "$r" -E root_owner=0:0 "$out/rootfs.img" 1G
gzip -k "$out/rootfs.img"
sha256sum "$out/rootfs.img.gz"
