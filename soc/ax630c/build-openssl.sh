#!/bin/bash
# build-openssl.sh OUT: the Pro libraries in OUT/openssl, with Alpine's AArch64 features and module paths.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath "$1")
source "$here/functions.sh"
fetch openssl s2n-bignum mlkem-native
test -x "$out/sdk/bb-clang" && test -d "$out/sysroot/usr/lib" || exit 2
src=$out/openssl
rm -rf "$src"
mkdir "$src"
tar -xzf "$(archive openssl)" --strip-components=1 -C "$src"
cd "$src"
for patch in openssl-musl openssl-ghash-neon openssl-x25519-neon openssl-ml-kem-neon; do patch -p1 -F0 <"$here/$patch.patch"; done
tar -xf "$dl/s2n-bignum.tar" -C crypto/ec --strip-components=2 arm/curve25519
tar -xf "$dl/s2n-bignum.tar" -C crypto/ec --strip-components=1 include
tar -xOf "$dl/s2n-bignum.tar" LICENSE > LICENSE.s2n-bignum
mkdir crypto/ml_kem/mlkem
tar -xf "$dl/mlkem-native.tar" -C crypto/ml_kem/mlkem --strip-components=1 mlkem
tar -xOf "$dl/mlkem-native.tar" LICENSE > LICENSE.mlkem-native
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

# Published vectors, and the same AES-GCM results from C (0), from NEON as on this chip (1) and with PMULL (0x21).
"$out/sdk/cc" -O2 -Iinclude "$here/test-openssl.c" -L. -lcrypto -o test-openssl
run_test() { OPENSSL_armcap=$1 qemu-aarch64 -cpu cortex-a57 -L "$out/sysroot" -E LD_LIBRARY_PATH="$src" ./test-openssl "${@:2}"; }
for armcap in 0 1 0x21; do run_test $armcap; done > test-openssl.txt
test "$(sort -u test-openssl.txt | wc -l)" = 1
test "$(wc -l < test-openssl.txt)" = 3
# Hashes of 10000 ML-KEM results: ML-KEM-768 is published (test-openssl.c), the others are of OpenSSL's C code.
printf '%s\n' "ML-KEM-512 e0112db334d4240ca6feed5b0beab1318925edd4ff7d840c2ebe6d61971fc14c" \
    "ML-KEM-768 8a518cc63da366322a8e7a818c7a0d63483cb3528d34a4cf42f35d5ad73f22fc" \
    "ML-KEM-1024 f1a3925c9cf8538bb104c56efb2f5ecb74cc3df25087460b73f6c873e96bcb6a" |
    while read -r name hash; do run_test 1 "$name" "$hash"; done
