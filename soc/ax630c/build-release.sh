#!/bin/bash
# Build the Pro packages and installers in the unprivileged release build job.
# Usage: NANOKVM_VERSION=v5.4.0 NK_GIT_DOWNLOADS=... C906_ROOT=... LLVM_ROOT=... build-release.sh OUT
# With COMPONENT_CACHE (scripts/components.py) only components whose inputs changed are built.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out=$(realpath -m "${1:?provide a new Pro build directory}")
[[ $out != / && $out/ != "$repo/"* && $repo/ != "$out/"* ]] || exit 2
[[ ${NANOKVM_VERSION:?missing release tag} =~ ^v([5-9]|[1-9][0-9]+)\.[0-9]+\.[0-9]+(-beta(\.[1-9][0-9]*)?)?$ ]] || exit 2

(cd "$repo" && python3 scripts/components.py soc/ax630c/components.toml build --for image "$out")
python3 "$repo/server-cpp/libkvm.py" check "$repo/parts/capture/kvm_vision.h" \
    "$out/server/server-out/NanoKVM-Server" "$out/server/native/libkvm.so"
# Everything is compiled and stripped by now: the packages need no compiler, which a full cache does not fetch.
export PATH="$out/bin:$PATH"
"$repo/platform/chip/fetch-host-sensors.sh" "$out/server"
"$here/build-packages.sh" "$out/packages" "$out/boot" "$out/uboot" "$out/fit" "$out/modules" "$out/server" "$out/tools"
"$here/build-rootfs.sh" -o "$out/rootfs" -p "$out/packages"
bash "$here/tools/check-image.sh" "$out/rootfs/files.sha256" "$out/server"
"$here/build-slot-b.sh" "$out/bundle" "$out/boot" "$out/uboot" "$out/fit" "$out/rootfs"
"$here/build-migration.sh" "$out/bundle" "$out/bundle/nanokvm-pro-slot-b.tar" "$out/rootfs/rootfs.img" "$NANOKVM_VERSION"
"$here/build-image.sh" -c -o "$out/image" -b "$out/boot" -u "$out/uboot" -k "$out/fit" -r "$out/rootfs"
