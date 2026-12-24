#!/bin/bash
# build-native.sh OUT: the capture library, nkos-uvc and nkos-agent in OUT/native.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath "${1:?server output directory}")
sdk=$out/sdk
repo=$(cd "$here/../.." && pwd)
mkdir -p "$out/native"
# Capture through VIN and encode with JENC or VENC.
"$sdk/cc" -O2 -Wall -Wextra -Werror -fPIC -shared -Wl,-soname,libkvm.so -Wl,-z,defs -Wl,--exclude-libs,ALL \
    -I"$repo/soc/sg2002/support/additional/kvm/include" -o "$out/native/libkvm.so" "$here/rootfs/kvm_pro.c" "$here/rootfs/hantro.c" "$here/rootfs/transform.c"
# The webcam: nkos-uvc holds the UVC function's video node.
"$sdk/cc" -O2 -static -Wall -Wextra -Werror "$repo/firmware/services/nkos-uvc.c" -o "$out/native/nkos-uvc"
llvm-strip "$out/native/nkos-uvc"
# The computer agent: nkos-agent holds its USB interface.
"$sdk/cc" -O2 -static -Wall -Wextra -Werror "$repo/firmware/services/nkos-agent.c" -o "$out/native/nkos-agent"
llvm-strip "$out/native/nkos-agent"
