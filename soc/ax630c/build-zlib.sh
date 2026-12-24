#!/bin/bash
# build-zlib.sh OUT: zlib-ng as zlib in OUT/zlib, in place of Alpine's.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath "${1:?server output directory}")
sdk=$out/sdk
source "$here/functions.sh"
sys=$out/sysroot
# Pro has CRC32 and NEON on both cores. Do not let configure tests on
# the build host select the optional DotProd and PMULL/EOR3 variants.
rm -rf "$out/zlib-src" "$out/zlib"
fetch zlib-ng
unpack_git zlib-ng . "$out/zlib-src"
cmake -S "$out/zlib-src" -B "$out/zlib" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$sdk/toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DZLIB_COMPAT=ON -DWITH_NEON=ON -DWITH_ARMV8=ON \
    -DWITH_RUNTIME_CPU_DETECTION=OFF -DNEON_HAS_DOTPROD=OFF -DHAVE_ARMV8_PMULL_EOR3_INTRIN=OFF \
    -DWITH_GTEST=OFF -DBUILD_TESTING=OFF > "$out/zlib.log"
cmake --build "$out/zlib" --target zlib-ng >> "$out/zlib.log"
# Retain the versioned entry points of the Alpine library we replace.
zlib_exports() {
    llvm-readelf -W --dyn-syms "$1" | awk '$4 == "FUNC" && $5 == "GLOBAL" && $7 != "UND" { print $8 }' | LC_ALL=C sort -u
}
zlib_exports "$sys/usr/lib/libz.so" > "$out/zlib/alpine.exports"
zlib_exports "$out/zlib/libz.so" > "$out/zlib/ng.exports"
LC_ALL=C comm -23 "$out/zlib/alpine.exports" "$out/zlib/ng.exports" > "$out/zlib/missing"
if [ -s "$out/zlib/missing" ]; then
    echo "zlib-ng is missing Alpine symbols" >&2
    cat "$out/zlib/missing" >&2
    exit 1
fi
llvm-strip "$(realpath "$out/zlib/libz.so.1")"
