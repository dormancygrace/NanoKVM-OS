/* SPDX-License-Identifier: Apache-2.0 */
/* From which size OpenSSL gives work to the EIP-130 engine of the AX630C (platform/openssl/hwcrypto.patch). */
#ifndef OSSL_NANOKVM_HWCRYPTO_LIMITS_H
#define OSSL_NANOKVM_HWCRYPTO_LIMITS_H
#if !defined(FIPS_MODULE)
#define OSSL_HWCRYPTO
#endif
#define HWCRYPTO_AES_BLOCK_MIN 512
#define HWCRYPTO_AES_CTR_MIN 1024
#define HWCRYPTO_AES_CONTINUE_MIN 1024
#define HWCRYPTO_AES_RUN_MAX 65536
#define HWCRYPTO_AES_GCM_MIN 1024
/* In blocks of 64 bytes. */
#define HWCRYPTO_SHA256_START_BLOCKS 16
#define HWCRYPTO_SHA1_START_BLOCKS 16
#define HWCRYPTO_SHA_CONTINUE_BLOCKS 16
#endif
