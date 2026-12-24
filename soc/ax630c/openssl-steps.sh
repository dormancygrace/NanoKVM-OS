# shellcheck shell=bash disable=SC2034,SC2154
# Sourced by platform/chip/build-openssl.sh: what OpenSSL has for the Cortex-A53, which has no AES and SHA
# instructions, and its tests.
openssl_pins=(s2n-bignum mlkem-native)

openssl_code() {
    local name
    for name in ghash x25519 ml-kem; do patch -p1 -F0 <"$own/openssl-$name-neon.patch"; done
    tar -xf "$dl/s2n-bignum.tar" -C crypto/ec --strip-components=2 arm/curve25519
    tar -xf "$dl/s2n-bignum.tar" -C crypto/ec --strip-components=1 include
    tar -xOf "$dl/s2n-bignum.tar" LICENSE > LICENSE.s2n-bignum
    mkdir crypto/ml_kem/mlkem
    tar -xf "$dl/mlkem-native.tar" -C crypto/ml_kem/mlkem --strip-components=1 mlkem
    tar -xOf "$dl/mlkem-native.tar" LICENSE > LICENSE.mlkem-native
}

run_test() { OPENSSL_armcap=$1 qemu-aarch64 -cpu cortex-a57 -L "$out/sysroot" -E LD_LIBRARY_PATH="$src" ./test-openssl "${@:2}"; }

openssl_tests() {
    local armcap name hash
    # Published vectors, and the same AES-GCM results from C (0), from NEON as on this chip (1) and with PMULL (0x21).
    "$out/sdk/cc" -O2 -Iinclude "$own/test-openssl.c" -L. -lcrypto -o test-openssl
    for armcap in 0 1 0x21; do run_test $armcap; done > test-openssl.txt
    test "$(sort -u test-openssl.txt | wc -l)" = 1
    test "$(wc -l < test-openssl.txt)" = 3
    # Hashes of 10000 ML-KEM results: ML-KEM-768 is published (test-openssl.c), the others are of OpenSSL's C code.
    printf '%s\n' "ML-KEM-512 e0112db334d4240ca6feed5b0beab1318925edd4ff7d840c2ebe6d61971fc14c" \
        "ML-KEM-768 8a518cc63da366322a8e7a818c7a0d63483cb3528d34a4cf42f35d5ad73f22fc" \
        "ML-KEM-1024 f1a3925c9cf8538bb104c56efb2f5ecb74cc3df25087460b73f6c873e96bcb6a" |
        while read -r name hash; do run_test 1 "$name" "$hash"; done
}
