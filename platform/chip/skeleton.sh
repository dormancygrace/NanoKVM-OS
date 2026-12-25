#!/bin/bash
# skeleton.sh CHIP OUT: the directories and host tools every component of the chip finds in the output
# (components.toml): the downloads and the pinned Alpine x86_64 apk-tools with their own loader, so the build needs no
# apk from the host.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
chip=$1 out=$2
source "$here/functions.sh"
minirootfs=alpine-$(sed -n 's/^arch = "\(.*\)"$/\1/p' "$repo/soc/$chip/chip.toml")
fetch alpine-signer "$minirootfs"
mkdir -p "$out"/{bin,host,keys,server}
ln -s "$(realpath "$dl")" "$out/downloads"
tar -xzf "$(archive alpine-signer)" -C "$out/host" ./lib ./usr/lib ./sbin/apk
tar -xzf "$(archive "$minirootfs")" -C "$out/keys" --strip-components=4 ./etc/apk/keys
cat > "$out/bin/apk.static" <<'APK'
#!/bin/sh
host=$(dirname "$0")/../host
exec "$host/lib/ld-musl-x86_64.so.1" --library-path "$host/lib:$host/usr/lib" "$host/sbin/apk" "$@"
APK
chmod +x "$out/bin/apk.static"
