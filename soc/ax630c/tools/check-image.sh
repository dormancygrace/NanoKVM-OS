#!/bin/bash
# Compare the ext4 contents with this build without mounting the image.
set -euo pipefail
image=${1:?rootfs.img}
server=${2:?server output}
read_file() { debugfs -R "cat $1" "$image"; }
check() {
    test -s "$server/$2"
    read_file "$1" | cmp - "$server/$2"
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
read_file /lib/apk/db/installed | awk '
    /^P:/ {name=substr($0,3)}
    /^V:/ {print name, substr($0,3); seen[name]=1}
    END {if (!seen["nanokvm-openssl"] || !seen["nanokvm-zlib"] || !seen["nanokvm-rustdesk"] || !seen["nanokvm-host-sensors"]) exit 1}
' | LC_ALL=C sort
