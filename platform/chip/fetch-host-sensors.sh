#!/bin/bash
# fetch-host-sensors.sh SERVER: the agents of Settings > Computer in SERVER/host-sensors.
#
# They run on the managed computer, so the SG2002's published package has them
# for the other chips too. The signed index of the add-on repository names it by its hash.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out=$(realpath "$1")
rm -rf "$out/host-sensors" "$out/addon"
mkdir -p "$out/host-sensors" "$out/addon"/{root,apk}
apk.static --arch riscv64 --root "$out/addon/root" --no-cache --keys-dir "$repo/firmware/alpine/keys" \
    --repositories-file /dev/null -X "$(cat "$repo/firmware/alpine/etc/apk/repositories.d/nanokvm-addons.list")" \
    fetch --output "$out/addon/apk" nanokvm-host-sensors
apk=$(echo "$out"/addon/apk/nanokvm-host-sensors-[0-9]*.apk)
apk.static extract --allow-untrusted --destination "$out/host-sensors" "$apk"
test -s "$out/host-sensors/usr/share/nanokvm/host-sensors/nanokvm-sensors.exe"
apk=${apk##*/nanokvm-host-sensors-}
echo "${apk%.apk}" > "$out/host-sensors.version"
