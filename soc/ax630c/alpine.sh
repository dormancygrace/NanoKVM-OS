# shellcheck shell=bash
# Direct Alpine dependencies of the three Pro environments. The daily
# upstream watcher reads the arrays as data, without running this file.
boot_packages=(alpine-baselayout busybox-static dropbear musl-dev compiler-rt linux-headers)
server_packages=(musl-dev linux-headers compiler-rt libc++-dev libc++-static
    llvm-libunwind-dev llvm-libunwind-static openssl-dev zlib-dev curl-dev)
# In the image besides the base set of the SG2002, which build-rootfs.sh reads
# from its recipes. The last line is what platform/package-steps.sh adds there
# for Settings > Services and OpenVPN.
image_packages=(alpine-base chrony tzdata openssh-server libssl3 libcrypto3 libcurl
    iproute2 ethtool kmod wpa_supplicant hostapd iw nftables avahi avahi-openrc
    dbus dbus-openrc dnsmasq openresolv e2fsprogs-extra
    lldpd lldpd-openrc net-snmp net-snmp-openrc nut nut-openrc openvpn)

# Keep the repository branch, target image and OS metadata in sync.
alpine_branch=$(sed -nE 's@^alpine-aarch64[[:space:]]+[^ ]*/alpine/v([0-9]+\.[0-9]+)/releases/aarch64/alpine-minirootfs-\1\.[0-9]+-aarch64\.tar\.gz[[:space:]].*@\1@p' "$repo/platform/sources.lock")
[[ $alpine_branch =~ ^[0-9]+\.[0-9]+$ ]] || { echo "Invalid Pro Alpine pin" >&2; exit 1; }
alpine_repo=https://dl-cdn.alpinelinux.org/alpine/v$alpine_branch
