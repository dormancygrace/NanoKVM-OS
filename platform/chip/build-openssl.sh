#!/bin/bash
# build-openssl.sh CHIP OUT: OpenSSL for the chip's cores in OUT/openssl, with Alpine's features and module paths.
# soc/CHIP/openssl-steps.sh adds the code and the tests that only its cores have, and crypto/hwcrypto_limits.h there
# the crypto engine, from the sizes measured on the chip.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
chip=$1 out=$(realpath "$2")
source "$here/functions.sh"
own=$repo/soc/$chip
openssl_pins=()          # of its sources
openssl_code() { :; }     # called in the source tree
openssl_tests() { :; }    # called in the built tree
[ ! -f "$own/openssl-steps.sh" ] || source "$own/openssl-steps.sh"
fetch openssl "${openssl_pins[@]}"
test -x "$out/sdk/bb-clang" && test -d "$out/sysroot/usr/lib" || exit 2
src=$out/openssl
rm -rf "$src"
mkdir "$src"
tar -xzf "$(archive openssl)" --strip-components=1 -C "$src"
cd "$src"
patch -p1 -F0 <"$here/openssl-musl.patch"
openssl_code
if [ -f "$own/crypto/hwcrypto_limits.h" ]; then
    patch -p1 -F0 <"$repo/platform/openssl/hwcrypto.patch"
    cp "$repo/platform/hwcrypto.h" "$own/crypto/hwcrypto_limits.h" include/crypto/
fi
export PATH="$out/sdk:$PATH" CC=bb-clang CXX=cxx AR=llvm-ar RANLIB=llvm-ranlib
export NM=llvm-nm STRIP=llvm-strip OBJCOPY=llvm-objcopy
export CFLAGS="-O3 -fstack-protector-strong -fstack-clash-protection -Wformat -Werror=format-security -D_FORTIFY_SOURCE=2 -ffunction-sections -fdata-sections -Wa,--noexecstack"
if [ "${3:-}" = --profile-archives ]; then CFLAGS+=" -fprofile-generate"; fi
[ -z "${NKOS_LIBS_PROFDATA:-}" ] || CFLAGS+=" -fprofile-use=$NKOS_LIBS_PROFDATA -Wno-profile-instr-unprofiled -Wno-profile-instr-missing"
export LDFLAGS="-Wl,--as-needed,-O1,-z,relro,-z,now"
# Use the pinned source timestamp for the build date embedded in libcrypto.
SOURCE_DATE_EPOCH=$(stat -c %Y VERSION.dat)
export SOURCE_DATE_EPOCH
perl ./Configure "${openssl_target:?}" --prefix=/usr --libdir=lib --openssldir=/etc/ssl \
    shared enable-fips enable-ktls no-zlib no-async no-comp no-idea no-mdc2 \
    no-rc5 no-ec2m no-ssl3 no-seed no-weak-ssl-ciphers no-tests
if [ "${3:-}" = --profile-archives ]; then
    make -j"$(nproc)" build_generated
    make -j"$(nproc)" libcrypto.a libssl.a
    exit 0
fi
make -j"$(nproc)" build_sw > "$out/openssl.log" 2>&1

# Keep the names and versions of both data and function symbols in sync.
exports() {
    llvm-readelf -W --dyn-syms "$1" | awk '$4 ~ /^(FUNC|OBJECT)$/ && $5 ~ /^(GLOBAL|WEAK)$/ && $7 !~ /^(UND|ABS)$/ {print $8}' | LC_ALL=C sort -u
}
for lib in libcrypto.so.3 libssl.so.3; do
    exports "$out/sysroot/usr/lib/$lib" > "$lib.alpine"
    exports "$lib" > "$lib.ours"
    test -s "$lib.alpine"
    diff -u "$lib.alpine" "$lib.ours"
done
llvm-strip --strip-unneeded apps/openssl lib{crypto,ssl}.so.3 engines/*.so providers/legacy.so
test -x apps/openssl
openssl_tests
