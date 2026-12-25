#!/bin/bash
# Compare the files that build-rootfs.sh put in the image with this build.
set -euo pipefail
source "$(dirname "$0")/../../../scripts/check.sh"
files=${1:?files.sha256}
server=${2:?server output}
check() {
    test -s "$server/$2"
    check_present "Not of this build: $1" -xF "$(sha256sum < "$server/$2" | cut -d' ' -f1)  .$1" "$files"
}
for helper in nkos-update nkos-standby; do
    check "/usr/sbin/$helper" "server-out/$helper"
done
check /kvmapp/server/NanoKVM-Server server-out/NanoKVM-Server
check /kvmapp/server/web/index.html images/web/index.html
check /kvmapp/server/dl_lib/libkvm.so native/libkvm.so
check /kvmapp/system/bin/usb-audio-capture native/usb-audio-capture
check /usr/lib/libaxnpu.so native/libaxnpu.so
check /usr/bin/nanokvm-rustdesk rustdesk/usr/bin/nanokvm-rustdesk
for helper in nanokvm-ocr nanokvm-screen; do
    check "/usr/lib/nanokvm-npu/bin/$helper" "native/$helper"
done
for model in ocr-det.axmodel ocr-rec.axmodel ocr-dict.txt cyr.axmodel cyr.txt sure.axmodel screen.axmodel \
    latin.map {latin,cyr}-{160,640}.axmodel; do
    check "/usr/lib/nanokvm-npu/models/$model" "ocr/models/$model"
done
