#!/bin/bash
# build-openssl.sh OUT: the Pro libraries in OUT/openssl, with Alpine's AArch64 features and module paths.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath "$1")
source "$here/functions.sh"
fetch openssl s2n-bignum
test -x "$out/sdk/bb-clang" && test -d "$out/sysroot/usr/lib" || exit 2
src=$out/openssl
rm -rf "$src"
mkdir "$src"
tar -xzf "$(archive openssl)" --strip-components=1 -C "$src"
cd "$src"
for patch in openssl-musl openssl-ghash-neon openssl-x25519-neon; do patch -p1 -F0 <"$here/$patch.patch"; done
tar -xf "$dl/s2n-bignum.tar" -C crypto/ec --strip-components=2 arm/curve25519
tar -xf "$dl/s2n-bignum.tar" -C crypto/ec --strip-components=1 include
tar -xOf "$dl/s2n-bignum.tar" LICENSE > LICENSE.s2n-bignum
# AES, SHA-1 and SHA-256 on the crypto engine, from the sizes measured on this chip.
patch -p1 -F0 <"$here/../../platform/openssl/hwcrypto.patch"
cp "$here/../../platform/hwcrypto.h" "$here/crypto/hwcrypto_limits.h" include/crypto/
export PATH="$out/sdk:$PATH" CC=bb-clang CXX=cxx AR=llvm-ar RANLIB=llvm-ranlib
export NM=llvm-nm STRIP=llvm-strip OBJCOPY=llvm-objcopy
export CFLAGS="-O3 -fstack-protector-strong -fstack-clash-protection -Wformat -Werror=format-security -D_FORTIFY_SOURCE=2 -ffunction-sections -fdata-sections -Wa,--noexecstack"
export LDFLAGS="-Wl,--as-needed,-O1,-z,relro,-z,now"
# Use the pinned source timestamp for the build date embedded in libcrypto.
SOURCE_DATE_EPOCH=$(stat -c %Y VERSION.dat)
export SOURCE_DATE_EPOCH
perl ./Configure linux-aarch64 --prefix=/usr --libdir=lib --openssldir=/etc/ssl \
    shared enable-fips enable-ktls no-zlib no-async no-comp no-idea no-mdc2 \
    no-rc5 no-ec2m no-ssl3 no-seed no-weak-ssl-ciphers no-tests
make -j"$(nproc)" build_sw > "$out/openssl.log"

# Keep the names and versions of both data and function symbols in sync.
exports() {
    llvm-readelf -W --dyn-syms "$1" | awk '$4 ~ /^(FUNC|OBJECT)$/ && $5 ~ /^(GLOBAL|WEAK)$/ && $7 !~ /^(UND|ABS)$/ {print $8}' | LC_ALL=C sort -u
}
for lib in libcrypto.so.3 libssl.so.3; do
    exports "$out/sysroot/usr/lib/$lib" > "$lib.alpine"
    exports "$lib" > "$lib.pro"
    test -s "$lib.alpine"
    diff -u "$lib.alpine" "$lib.pro"
done
llvm-strip --strip-unneeded apps/openssl lib{crypto,ssl}.so.3 engines/*.so providers/legacy.so
test -x apps/openssl

# Published vectors, and the same results from C (0), from NEON as on this chip (1) and with PMULL (0x21).
"$out/sdk/cc" -O2 -Iinclude "$here/test-openssl.c" -L. -lcrypto -o test-openssl
for armcap in 0 1 0x21; do
    OPENSSL_armcap=$armcap qemu-aarch64 -cpu cortex-a57 -L "$out/sysroot" -E LD_LIBRARY_PATH="$src" ./test-openssl
done > test-openssl.txt
test "$(sort -u test-openssl.txt | wc -l)" = 1
test "$(wc -l < test-openssl.txt)" = 3
