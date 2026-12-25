/* SPDX-License-Identifier: Apache-2.0 */
/* From which size OpenSSL gives work to the EIP-130 engine of the AX630C (platform/openssl/hwcrypto.patch). */
#ifndef OSSL_NANOKVM_HWCRYPTO_LIMITS_H
#define OSSL_NANOKVM_HWCRYPTO_LIMITS_H
#if !defined(FIPS_MODULE)
#define OSSL_HWCRYPTO
#endif
/* The least size at which an EVP request ends sooner on the engine than on the
 * CPU (openssl speed on a Desk-B, us, engine against CPU): 1 KiB of CTR 15.5
 * against 15.6 and 1.5 KiB 19.6 against 23.1; 768 bytes of CBC 13.3 against
 * 14.1. GCM with 128 and 256 bits of key: 640 bytes 18.1 against 17.9 and 20.2
 * against 21.7, 768 bytes 19.6 against 20.9 and 21.9 against 25.9. */
#define HWCRYPTO_AES_BLOCK_MIN 768
#define HWCRYPTO_AES_CTR_MIN 1024
#define HWCRYPTO_AES_CONTINUE_MIN 1024
#define HWCRYPTO_AES_RUN_MAX 65536
#define HWCRYPTO_AES_GCM_MIN 640
/* In blocks of 64 bytes: 1 KiB of SHA-256 takes 12.3 us against 15.4. 4 KiB of
 * SHA-1 take 35.5 against 29.6, 8 KiB 54 against 57, 16 KiB 92 against 111. */
#define HWCRYPTO_SHA256_START_BLOCKS 16
#define HWCRYPTO_SHA1_START_BLOCKS 128
#define HWCRYPTO_SHA_CONTINUE_BLOCKS 16
/* In blocks of 128 bytes, SHA-384 and SHA-512. */
#define HWCRYPTO_SHA512_START_BLOCKS 16
#endif
