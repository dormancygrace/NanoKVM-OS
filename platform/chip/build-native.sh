#!/bin/bash
# build-native.sh CHIP OUT: the capture library, nkos-uvc and nkos-agent in OUT/native.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
chip=$1 out=$(realpath "${2:?server output directory}")
sdk=$out/sdk
repo=$(cd "$here/../.." && pwd)
source "$repo/soc/$chip/build.conf"
mkdir -p "$out/native"
# The capture and the encoder are the chip's own (kvm_sources).
"$sdk/cc" -O2 -Wall -Wextra -Werror -fPIC -shared -Wl,-soname,libkvm.so -Wl,-z,defs -Wl,--exclude-libs,ALL \
    -I"$repo/parts/capture" -o "$out/native/libkvm.so" "${kvm_sources[@]/#/$repo/soc/$chip/rootfs/}"
# The webcam: nkos-uvc holds the UVC function's video node.
"$sdk/cc" -O2 -static -Wall -Wextra -Werror "$repo/firmware/services/nkos-uvc.c" -o "$out/native/nkos-uvc"
llvm-strip "$out/native/nkos-uvc"
# The computer agent: nkos-agent holds its USB interface.
"$sdk/cc" -O2 -static -Wall -Wextra -Werror "$repo/firmware/services/nkos-agent.c" -o "$out/native/nkos-agent"
llvm-strip "$out/native/nkos-agent"
