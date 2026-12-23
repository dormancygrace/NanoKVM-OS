#!/bin/bash
# Build the Pro installers in the unprivileged release build job.
# Usage: NANOKVM_VERSION=v5.4.0 C906_ROOT=... LLVM_ROOT=... build-release.sh OUT
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out=$(realpath -m "${1:?provide a Pro build directory}")
[[ $out != / && $out/ != "$repo/"* && $repo/ != "$out/"* ]] || exit 2
[[ ${NANOKVM_VERSION:?missing release tag} =~ ^v5\.[0-9]+\.[0-9]+(-beta(\.[1-9][0-9]*)?)?$ ]] || exit 2
# nanokvm-llvm compiles and links; the SDK has the tools it does not rebuild.
export PATH="$out/bin:${C906_ROOT:?missing nanokvm-llvm}/bin:${LLVM_ROOT:?missing LLVM SDK}/bin:$PATH"
mkdir -p "$out"/{bin,host,keys,downloads}

# Use the pinned Alpine x86_64 tools with their own loader. No host apk
# installation or signing credentials are needed in this job.
fetch_root() {
    local name=$1 url pin file
    read -r _ url pin < <(awk -v name="$name" '$1 == name' "$repo/platform/sources.lock")
    file=$out/downloads/${url##*/}
    [[ -f $file ]] || curl -fsSL --retry 3 "$url" -o "$file"
    echo "$pin  $file" | sha256sum -c --quiet
    tar -xzf "$file" "${@:2}"
}
fetch_root alpine-signer -C "$out/host" ./lib ./usr/lib ./sbin/apk
fetch_root alpine-aarch64 -C "$out/keys" --strip-components=4 ./etc/apk/keys
cat > "$out/bin/apk.static" <<'APK'
#!/bin/sh
host=$(dirname "$0")/../host
exec "$host/lib/ld-musl-x86_64.so.1" --library-path "$host/lib:$host/usr/lib" "$host/sbin/apk" "$@"
APK
chmod +x "$out/bin/apk.static"
source "$here/alpine.sh"
apk.static --arch aarch64 --root "$out/sysroot" --initdb --usermode --no-scripts --no-cache \
    --keys-dir "$out/keys" -X "$alpine_repo/main" \
    -X "$alpine_repo/community" \
    add "${boot_packages[@]}"

"$here/build-boot.sh" -o "$out/boot"
key=$out/boot/sdk/tools/imgsign/private.pem
"$here/build-uboot.sh" -o "$out/uboot" -k "$key"
"$here/build-kernel.sh" -o "$out/kernel" -s "$out/sysroot" -k "$key"
"$here/build-server.sh" -o "$out/server"
"$here/build-rustdesk.sh" "$out/server"
"$here/build-rootfs.sh" -o "$out/rootfs" -s "$out/sysroot" -m "$out/kernel/modules" -v "$out/server"
bash "$here/tools/check-image.sh" "$out/rootfs/rootfs.img" "$out/server" > "$out/image-packages.txt"
"$here/build-slot-b.sh" "$out/bundle" "$out/boot" "$out/uboot" "$out/kernel" "$out/rootfs"
"$here/build-migration.sh" "$out/bundle" "$out/bundle/nanokvm-pro-slot-b.tar" "$out/rootfs/rootfs.img" "$NANOKVM_VERSION"
"$here/build-update.sh" "$out/bundle" "$out/bundle/nanokvm-pro-slot-b.tar" "$out/boot" "$out/rootfs" "$NANOKVM_VERSION"
