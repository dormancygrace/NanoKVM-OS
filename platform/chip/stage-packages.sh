#!/bin/bash
# Stage what the packages of every chip have, for platform/build.sh payloads.
#
#   platform/chip/stage-packages.sh CHIP OUT SERVER TOOLS
#
# OUT/images is made anew: @ in platform/packages.list. SERVER and TOOLS are the
# outputs of the components (soc/CHIP/components.toml), SERVER also of
# fetch-host-sensors.sh. The files of the chip alone are staged by its
# build-packages.sh.
set -euo pipefail
[ $# = 4 ] || { sed -n 2,10p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
chip=$1 server=$(realpath -e "$3") tools=$(realpath -e "$4")
source "$repo/scripts/check.sh"
source "$repo/soc/$chip/build.conf"
mkdir -p "$2"
out=$(realpath "$2")
img=$out/images
rm -rf "$img" "$out/payloads"
mkdir -p "$img"/{tools,server} "$out/downloads"
touch "$out/.llvm-build"

# nanokvm and nanokvm-web
cp "$server"/server-out/{NanoKVM-Server,nkos-apply-updates,nkos-standby,nkos-torrent,nkos-update,nkos-usb-internet} \
    "$server"/ipp/{nkos-ipp,nkos-ipp-engine,cups-LICENSE} "$img/server/"
cp -r "$server/images/web" "$img/web"

# nanokvm-base
for tool in "${base_tools[@]}"; do cp "$tools/$tool" "$img/tools/"; done
cp "$server"/native/{nkos-uvc,nkos-agent} "$img/tools/"
sc=$img/tools/serial-console
mkdir "$sc"
cp "$repo/firmware/services/nanokvm-serial-console.sh" "$sc/"
python3 "$repo/scripts/build-serial-console-disk.py" --script "$sc/nanokvm-serial-console.sh" \
    --output "$sc/nanokvm-serial-console.img"

# nanokvm-zlib and nanokvm-openssl3
install -D -t "$img/tools/zlib-ng" "$server/zlib/libz.so.1.3.2.zlib-ng"
cp "$server/zlib-src/LICENSE.md" "$img/tools/zlib-ng/"
ssl=$server/openssl tls=$img/tools/openssl
mkdir -p "$tls"/{etc/ssl,usr/bin,usr/lib/engines-3,usr/lib/ossl-modules,usr/share/licenses/nanokvm-openssl3}
cp "$ssl"/apps/{openssl,ct_log_list}.cnf "$tls/etc/ssl/"
cp "$ssl/apps/openssl" "$tls/usr/bin/"
cp "$ssl"/lib{crypto,ssl}.so.3 "$tls/usr/lib/"
cp "$ssl"/engines/{afalg,capi,loader_attic,padlock}.so "$tls/usr/lib/engines-3/"
cp "$ssl/providers/legacy.so" "$tls/usr/lib/ossl-modules/"
cp "$ssl"/LICENSE* "$tls/usr/share/licenses/nanokvm-openssl3/"
# What the shared recipe says it provides.
ver=$(awk -F= '/^(MAJOR|MINOR|PATCH)=/ {v[$1]=$2} END {print v["MAJOR"] "." v["MINOR"] "." v["PATCH"]}' "$ssl/VERSION.dat")
check_present "nanokvm-openssl3 does not provide libcrypto3 $ver" "^provides=.* libcrypto3=$ver-r100 " "$repo/firmware/alpine/packages/nanokvm-openssl3/APKBUILD"

# nanokvm-rustdesk and nanokvm-host-sensors
cp -r "$server/rustdesk" "$server/host-sensors" "$server/rustdesk.version" "$server/host-sensors.version" "$img/"
profile=soc/$chip/profile/rustdesk/nanokvm-rustdesk.proftext.xz
[ ! -f "$repo/$profile" ] || profile_used=$(printf ', "execution_profile": "%s", "execution_profile_sha256": "%s"' "$profile" "$(sha256sum < "$repo/$profile" | cut -d' ' -f1)")
printf '{"url": "https://github.com/dormancygrace/NanoKVM-OS/tree/%s/addons/rustdesk", "publication": "git-tree", "package_version": "%s", "build_profile": "release"%s}\n' \
    "$(git -C "$repo" rev-parse HEAD)" "$(cat "$img/rustdesk.version")" "${profile_used:-}" > "$img/rustdesk/usr/share/nanokvm-rustdesk/source.json"
