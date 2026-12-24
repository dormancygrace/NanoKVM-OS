# shellcheck shell=bash
# Direct Alpine dependencies of the PicoKVM Lite environments, as data.
server_packages=(musl-dev linux-headers compiler-rt libc++-dev libc++-static
    llvm-libunwind-dev llvm-libunwind-static openssl-dev openssl-libs-static zlib-dev curl-dev)
image_packages=(alpine-base chrony tzdata openssh-server libssl3 libcrypto3 libcurl
    iproute2 ethtool kmod nftables avahi avahi-openrc dbus dbus-openrc dnsmasq openresolv
    e2fsprogs-extra sfdisk partx openvpn)

# Keep the repository branch and the pinned root file system in sync.
alpine_branch=$(sed -nE 's@^alpine-armv7[[:space:]]+[^ ]*/alpine/v([0-9]+\.[0-9]+)/releases/armv7/alpine-minirootfs-\1\.[0-9]+-armv7\.tar\.gz[[:space:]].*@\1@p' "$repo/soc/rv1106/sources.lock")
[[ $alpine_branch =~ ^[0-9]+\.[0-9]+$ ]] || { echo "Invalid PicoKVM Alpine pin" >&2; exit 1; }
alpine_repo=https://dl-cdn.alpinelinux.org/alpine/v$alpine_branch
