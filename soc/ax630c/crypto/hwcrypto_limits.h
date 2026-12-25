/* SPDX-License-Identifier: Apache-2.0 */
/* From which size OpenSSL gives work to the EIP-130 engine of the AX630C (platform/openssl/hwcrypto.patch). */
#ifndef OSSL_NANOKVM_HWCRYPTO_LIMITS_H
#define OSSL_NANOKVM_HWCRYPTO_LIMITS_H
#if !defined(FIPS_MODULE)
#define OSSL_HWCRYPTO
#endif
/* The least size at which a request ends sooner on the engine than on the CPU
 * (docs/ACCELERATORS.md, EIP-130): 512 bytes of CTR take 10.4 us against 11.4,
 * of CBC 10.5 against 12.9 and of GCM 14.5 against 19.2. */
#define HWCRYPTO_AES_BLOCK_MIN 512
#define HWCRYPTO_AES_CTR_MIN 512
#define HWCRYPTO_AES_CONTINUE_MIN 512
#define HWCRYPTO_AES_RUN_MAX 65536
#define HWCRYPTO_AES_GCM_MIN 512
/* In blocks of 64 bytes: 1 KiB of SHA-256 takes 9.4 us against 13.1, 4 KiB of
 * SHA-1 23.6 against 27.1. */
#define HWCRYPTO_SHA256_START_BLOCKS 16
#define HWCRYPTO_SHA1_START_BLOCKS 64
#define HWCRYPTO_SHA_CONTINUE_BLOCKS 16
#endif
