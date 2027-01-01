#!/bin/bash
# build-zlib.sh CHIP OUT: zlib-ng as zlib in OUT/zlib, in place of Alpine's.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
chip=$1 out=$(realpath "${2:?server output directory}")
sdk=$out/sdk
source "$here/functions.sh"
sys=$out/sysroot
# The chip's cores are all alike and known (zlib_options): nothing is detected at run time, or by configure tests on
# the build host.
rm -rf "$out/zlib-src" "$out/zlib"
fetch zlib-ng
unpack_git zlib-ng . "$out/zlib-src"
if [ "${3:-}" = --profile-archives ]; then export CFLAGS="-fprofile-generate"; fi
[ -z "${NKOS_LIBS_PROFDATA:-}" ] || export CFLAGS="-fprofile-use=$NKOS_LIBS_PROFDATA -Wno-profile-instr-unprofiled -Wno-profile-instr-missing"
cmake -S "$out/zlib-src" -B "$out/zlib" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$sdk/toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DZLIB_COMPAT=ON "${zlib_options[@]}" -DWITH_RUNTIME_CPU_DETECTION=OFF \
    -DWITH_GTEST=OFF -DBUILD_TESTING=OFF > "$out/zlib.log"
if [ "${3:-}" = --profile-archives ]; then
    cmake --build "$out/zlib" --target libz.a -j"$(nproc)"
    exit 0
fi
cmake --build "$out/zlib" --target zlib-ng >> "$out/zlib.log" 2>&1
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
