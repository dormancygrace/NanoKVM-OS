#!/bin/bash
# build-tools.sh CHIP OUT SYSROOT: the small static programs of the root file system in OUT.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
chip=$1 out=$2 sysroot=$3
source "$repo/soc/$chip/userspace-target.sh"
source "$repo/soc/$chip/build.conf"
mkdir -p "$out"
for tool in "${base_tools[@]}"; do
    clang "${userspace_target[@]}" --sysroot="$sysroot" -static -O2 -Wall -Wextra -Werror \
        -fuse-ld=lld -rtlib=compiler-rt --unwindlib=none -resource-dir="$sysroot/usr/lib/llvm23/lib/clang/23" \
        -o "$out/$tool" "$repo/soc/$chip/rootfs/$tool.c"
    llvm-strip "$out/$tool"
done
