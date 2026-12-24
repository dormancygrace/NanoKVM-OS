#!/bin/bash
# The directories and host tools every component of the Pro finds in the output (components.toml): the downloads and
# the pinned Alpine x86_64 apk-tools with their own loader, so the build needs no apk from the host.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$1
source "$here/functions.sh"
fetch alpine-signer alpine-aarch64
mkdir -p "$out"/{bin,host,keys,server}
ln -s "$(realpath "$dl")" "$out/downloads"
tar -xzf "$(archive alpine-signer)" -C "$out/host" ./lib ./usr/lib ./sbin/apk
tar -xzf "$(archive alpine-aarch64)" -C "$out/keys" --strip-components=4 ./etc/apk/keys
cat > "$out/bin/apk.static" <<'APK'
#!/bin/sh
host=$(dirname "$0")/../host
exec "$host/lib/ld-musl-x86_64.so.1" --library-path "$host/lib:$host/usr/lib" "$host/sbin/apk" "$@"
APK
chmod +x "$out/bin/apk.static"
