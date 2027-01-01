#!/bin/bash
# build-musl.sh OUT: musl as OUT/musl/ld-musl-aarch64.so.1, in place of Alpine's: the same release with Alpine's
# patches, and the string functions of Arm's Optimized Routines (musl/README.md).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath "${1:?server output directory}")
chip=ax630c
source "$here/../../platform/chip/functions.sh"
fetch musl arm-optimized-routines
src=$out/musl-src
rm -rf "$src" "$out/musl"
mkdir "$src" "$out/musl"
tar -xzf "$(archive musl)" --strip-components=1 -C "$src"
for patch in "$repo"/platform/musl/*.patch; do patch -d "$src" -p1 -F0 < "$patch"; done > "$out/musl.log"
unpack_git arm-optimized-routines string/aarch64 "$src/src/string/aarch64/arm"
tar -xf "$dl/arm-optimized-routines.tar" -C "$src/src/string/aarch64/arm" LICENSE
cp "$here"/musl/*.S "$src/src/string/aarch64/"
(
    cd "$src"
    export CC=$out/sdk/cc AR=llvm-ar RANLIB=llvm-ranlib
    LIBCC=$("$CC" -print-libgcc-file-name)
    test -f "$LIBCC"
    export LIBCC CFLAGS="-ffile-prefix-map=$src=musl" LDFLAGS=-Wl,-soname,libc.musl-aarch64.so.1
    if [ "${2:-}" = --profile-archives ]; then
        ./configure --target=aarch64 --prefix=/usr --disable-wrapper
        make -j"$(nproc)" CPPFLAGS="-fprofile-generate -mllvm -disable-vp" lib/libc.a
        exit 0
    fi
    ./configure --target=aarch64 --prefix=/usr --disable-static --disable-wrapper
    [ -z "${NKOS_LIBS_PROFDATA:-}" ] || export CPPFLAGS="-fprofile-use=$NKOS_LIBS_PROFDATA -Wno-profile-instr-unprofiled -Wno-profile-instr-missing"
    make -j"$(nproc)" ${CPPFLAGS:+CPPFLAGS="$CPPFLAGS"} lib/libc.so
) >> "$out/musl.log" 2>&1
[ "${2:-}" != --profile-archives ] || exit 0
lib=$out/musl/ld-musl-aarch64.so.1
llvm-strip --strip-unneeded "$src/lib/libc.so" -o "$lib"

# Every program of the image is linked with Alpine's library: the same symbols, no more and no fewer.
exports() { llvm-nm -D --defined-only -f posix "$1" | awk '{print $1, $2}' | LC_ALL=C sort; }
exports "$out/sysroot/lib/ld-musl-aarch64.so.1" > "$out/musl/alpine.exports"
exports "$lib" > "$out/musl/pro.exports"
test -s "$out/musl/alpine.exports"
diff -u "$out/musl/alpine.exports" "$out/musl/pro.exports"

"$out/sdk/cc" -O2 -fno-builtin "$here/musl/test-strings.c" -o "$out/musl/test-strings"
qemu-aarch64 "$lib" "$out/musl/test-strings"
