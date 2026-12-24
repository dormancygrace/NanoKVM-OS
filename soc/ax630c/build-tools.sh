#!/bin/bash
# build-tools.sh OUT SYSROOT: the small static programs of the root file system in OUT.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
source "$here/userspace-target.sh"
out=$1 sysroot=$2
mkdir -p "$out"
for tool in nkos-boot-ok nkos-optee nkos-shutdown nanokvm_update_edid; do
    clang "${userspace_target[@]}" --sysroot="$sysroot" -static -O2 -Wall -Wextra -Werror \
        -fuse-ld=lld -rtlib=compiler-rt --unwindlib=none -resource-dir="$sysroot/usr/lib/llvm23/lib/clang/23" \
        -o "$out/$tool" "$here/rootfs/$tool.c"
    llvm-strip "$out/$tool"
done
