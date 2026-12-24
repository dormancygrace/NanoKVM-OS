#!/bin/bash
# Build the APK packages of the NanoKVM Pro (AX630C), as platform/build.sh does
# for the SG2002: packages.list names the files, packages/ has the recipes that
# differ, and scripts/package-versions.py the versions.
#
#   soc/ax630c/build-packages.sh OUT BOOT UBOOT KERNEL SERVER SYSROOT
#
# OUT/release/apk/recipes/aarch64 receives the packages, signed with a throwaway
# key (platform/build.sh -u). The others are the outputs of the build scripts
# and the sysroot that build-kernel.sh takes. With NANOKVM_PREVIOUS, the
# address of the published directory, unchanged packages are taken from there.
set -euo pipefail
[ $# = 6 ] || { sed -n 2,12p "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
source "$here/userspace-target.sh"
mkdir -p "$1"
out=$(realpath "$1") boot=$(realpath -e "$2") uboot=$(realpath -e "$3") kernel=$(realpath -e "$4")
server=$(realpath -e "$5") sysroot=$(realpath -e "$6")
img=$out/images
rm -rf "$img" "$out/payloads"
mkdir -p "$img"/{boot/modules,tools,server,system,native,edid,models} "$out/downloads"
touch "$out/.llvm-build"

# nanokvm-kernel
for dir in "$boot" "$uboot" "$kernel"; do (cd "$dir" && sha256sum -c --quiet SHA256SUMS); done
cp "$boot/atf.img" "$uboot/uboot.img" "$kernel"/{dtb.img,kernel.img,kernel.release} "$img/boot/"
python3 -B "$here/tools/slot-optee.py" --prepare "$boot/sdk/build/tools/imgsign/eip_ax620e.bin" \
    "$boot/optee.img" "$img/boot/optee.template"
cp -r "$kernel/modules/lib/modules/." "$img/boot/modules/"
[ "$(ls "$img/boot/modules")" = "$(cat "$img/boot/kernel.release")" ]

# nanokvm-firmware
cp -r "$kernel/modules/lib/firmware" "$img/firmware"
bash "$repo/platform/build-edid.sh" python3 "$img/edid" --pro
python3 "$here/tools/edid-audio.py" "$img"/edid/NanoKVM-monitor-*.bin \
    "$img"/edid/NanoKVM-portrait-*.bin "$img/edid/NanoKVM-final-video-profiles.bin"

# nanokvm, nanokvm-web, nanokvm-npu
cp "$server"/server-out/{NanoKVM-Server,nkos-apply-updates,nkos-standby,nkos-torrent,nkos-update,nkos-usb-internet} \
    "$server"/ipp/{nkos-ipp,nkos-ipp-engine,cups-LICENSE} "$img/server/"
cp -r "$server/images/web" "$img/web"
cp "$server/kvm_system/kvm_system" "$img/system/"
cp "$server"/native/{libkvm.so,usb-audio-capture,libaxnpu.so,axrun,nanokvm-ocr,nanokvm-screen} "$img/native/"
cp "$server/ocr/models"/{cyr.axmodel,cyr.txt,sure.axmodel,screen.axmodel,latin.map,ocr-det.axmodel,ocr-rec.axmodel,ocr-dict.txt} \
    "$server/ocr/models"/{latin,cyr}-{160,640}.axmodel "$img/models/"
cp "$server/npu/LICENSE" "$img/axera-npu-LICENSE"

# nanokvm-base
for tool in nkos-boot-ok nkos-optee nkos-shutdown nanokvm_update_edid; do
    clang "${userspace_target[@]}" --sysroot="$sysroot" -static -O2 -Wall -Wextra -Werror \
        -fuse-ld=lld -rtlib=compiler-rt --unwindlib=none -resource-dir="$sysroot/usr/lib/llvm23/lib/clang/23" \
        -o "$img/tools/$tool" "$here/rootfs/$tool.c"
    llvm-strip "$img/tools/$tool"
done
cp "$server"/native/{nkos-uvc,nkos-agent} "$img/tools/"
sc=$img/tools/serial-console
mkdir "$sc"
cp "$repo/firmware/services/nanokvm-serial-console.sh" "$sc/"
python3 "$repo/scripts/build-serial-console-disk.py" --script "$sc/nanokvm-serial-console.sh" \
    --output "$sc/nanokvm-serial-console.img"

# nanokvm-zlib and nanokvm-openssl3
install -D -t "$img/tools/zlib-ng" "$server/zlib/libz.so.1.3.2.zlib-ng"
cp "$server/zlib-src/LICENSE.md" "$img/tools/zlib-ng/"
llvm-strip "$img/tools/zlib-ng/libz.so.1.3.2.zlib-ng"
ssl=$server/openssl tls=$img/tools/openssl
mkdir -p "$tls"/{etc/ssl,usr/bin,usr/lib/engines-3,usr/lib/ossl-modules,usr/share/licenses/nanokvm-openssl3}
cp "$ssl"/apps/{openssl,ct_log_list}.cnf "$tls/etc/ssl/"
cp "$ssl/apps/openssl" "$tls/usr/bin/"
cp "$ssl"/lib{crypto,ssl}.so.3 "$tls/usr/lib/"
cp "$ssl"/engines/{afalg,capi,loader_attic,padlock}.so "$tls/usr/lib/engines-3/"
cp "$ssl/providers/legacy.so" "$tls/usr/lib/ossl-modules/"
cp "$ssl/LICENSE.txt" "$tls/usr/share/licenses/nanokvm-openssl3/"
llvm-strip --strip-unneeded "$tls"/usr/{bin/openssl,lib/*.so.3,lib/*/*.so}
# What the shared recipe says it provides.
ver=$(awk -F= '/^(MAJOR|MINOR|PATCH)=/ {v[$1]=$2} END {print v["MAJOR"] "." v["MINOR"] "." v["PATCH"]}' "$ssl/VERSION.dat")
grep -q "^provides=.* libcrypto3=$ver-r100 " "$repo/firmware/alpine/packages/nanokvm-openssl3/APKBUILD"

# nanokvm-rustdesk and nanokvm-host-sensors
cp -r "$server/rustdesk" "$server/host-sensors" "$server/rustdesk.version" "$server/host-sensors.version" "$img/"

read -r _ url sha < <(grep -E '^alpine-aarch64[[:space:]]' "$repo/platform/sources.lock")
[ -f "$out/downloads/${url##*/}" ] || curl -fL --retry 3 -o "$out/downloads/${url##*/}" "$url"
echo "$sha  $out/downloads/${url##*/}" | sha256sum -c --quiet
NKOS_SOC=ax630c "$repo/platform/build.sh" -o "$out" -u payloads packages
