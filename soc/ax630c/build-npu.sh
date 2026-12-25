#!/bin/bash
# build-npu.sh OUT: the NPU runtime, axrun and the OCR and screen helpers in OUT/native, all against the same libaxnpu.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath "${1:?server output directory}")
sdk=$out/sdk
chip=ax630c
source "$here/../../platform/chip/functions.sh"
mkdir -p "$out/native"
# The native C runtime submits compiled models directly to /dev/npu.
. "$here/npu-source.sh"
"$sdk/cc" -O3 -Wall -Wextra -Werror -fPIC -shared -Wl,-soname,libaxnpu.so -Wl,-z,defs \
    "$out/npu/c_src/axnpu.c" -o "$out/native/libaxnpu.so"
"$sdk/cc" -O2 -Wall -Wextra -Werror -I"$out/npu/c_src" "$out/npu/tools/axrun.c" \
    -L"$out/native" -laxnpu -o "$out/native/axrun"
llvm-strip "$out/native/libaxnpu.so" "$out/native/axrun"

# The screen text helper.
src=$out/npu/c_src ocr=$out/ocr
mkdir -p "$ocr"
patch --batch --fuzz=0 -o "$ocr/ocr.c" "$src/ocr.c" < "$here/rootfs/ocr-planar.patch"
flags=(-O3 -Wall -Wextra -Werror -I"$src")
"$out/sdk/cc" "${flags[@]}" -c "$ocr/ocr.c" -o "$ocr/ocr.o"
"$out/sdk/cxx" "${flags[@]}" -I"$here/../../parts/models" "$here/rootfs/nanokvm-ocr.cpp" \
    "$ocr/ocr.o" -L"$out/native" -laxnpu -lm -o "$out/native/nanokvm-ocr"
"$out/sdk/cc" -O3 -Wall -Wextra -Werror -I"$src" "$here/rootfs/nanokvm-screen.c" \
    -L"$out/native" -laxnpu -lm -o "$out/native/nanokvm-screen"
llvm-strip "$out/native/nanokvm-ocr" "$out/native/nanokvm-screen"
