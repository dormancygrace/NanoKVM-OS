#!/bin/bash
# Make DIR/bin/apk.static for the build scripts here: apk of the pinned
# Alpine x86_64 release (alpine-signer in platform/sources.lock), run with
# its own loader and libraries. No apk needs to be installed on the host.
#
#   soc/rv1106/tools/apk-static.sh DIR
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../.." && pwd)
dir=$(realpath -m "${1:?provide a directory}")
mkdir -p "$dir/bin" "$dir/host" "$dir/downloads"
read -r _ url pin < <(awk '$1 == "alpine-signer"' "$repo/platform/sources.lock")
file=$dir/downloads/${url##*/}
[ -f "$file" ] || curl -fsSL --retry 3 "$url" -o "$file"
echo "$pin  $file" | sha256sum -c --quiet
tar -xzf "$file" -C "$dir/host" ./lib ./usr/lib ./sbin/apk
cat > "$dir/bin/apk.static" <<'APK'
#!/bin/sh
host=$(dirname "$0")/../host
exec "$host/lib/ld-musl-x86_64.so.1" --library-path "$host/lib:$host/usr/lib" "$host/sbin/apk" "$@"
APK
chmod +x "$dir/bin/apk.static"
