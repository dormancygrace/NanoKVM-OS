#!/bin/bash
# build-openssl.sh CHIP OUT: OpenSSL for the chip's cores in OUT/openssl, with Alpine's features and module paths.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
chip=$1 out=$(realpath "$2")
source "$here/functions.sh"
fetch openssl
test -x "$out/sdk/bb-clang" && test -d "$out/sysroot/usr/lib" || exit 2
src=$out/openssl
rm -rf "$src"
mkdir "$src"
tar -xzf "$(archive openssl)" --strip-components=1 -C "$src"
cd "$src"
patch -p1 -F0 <"$here/openssl-musl.patch"
export PATH="$out/sdk:$PATH" CC=bb-clang CXX=cxx AR=llvm-ar RANLIB=llvm-ranlib
export NM=llvm-nm STRIP=llvm-strip OBJCOPY=llvm-objcopy
export CFLAGS="-O3 -fstack-protector-strong -fstack-clash-protection -Wformat -Werror=format-security -D_FORTIFY_SOURCE=2 -ffunction-sections -fdata-sections -Wa,--noexecstack"
export LDFLAGS="-Wl,--as-needed,-O1,-z,relro,-z,now"
# Use the pinned source timestamp for the build date embedded in libcrypto.
SOURCE_DATE_EPOCH=$(stat -c %Y VERSION.dat)
export SOURCE_DATE_EPOCH
perl ./Configure "${openssl_target:?}" --prefix=/usr --libdir=lib --openssldir=/etc/ssl \
    shared enable-fips enable-ktls no-zlib no-async no-comp no-idea no-mdc2 \
    no-rc5 no-ec2m no-ssl3 no-seed no-weak-ssl-ciphers no-tests
make -j"$(nproc)" build_sw > "$out/openssl.log"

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
