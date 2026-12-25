// The built libcrypto against published vectors. Prints a digest of GCM results for messages of every
// length, which is the same for every implementation that OPENSSL_armcap selects.
#include <openssl/err.h>
#include <openssl/evp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void ok(int result, const char *what)
{
	if (result > 0) return;
	fprintf(stderr, "test-openssl: %s\n", what);
	ERR_print_errors_fp(stderr);
	exit(1);
}

static size_t unhex(const char *hex, unsigned char *out, size_t size)
{
	size_t n;
	ok(OPENSSL_hexstr2buf_ex(out, size, &n, hex, 0), "hex");
	return n;
}

// Encrypts, checks that decryption accepts the tag and rejects a changed one.
static void gcm(const unsigned char key[32], const unsigned char iv[12], const unsigned char *aad, int aad_len,
		const unsigned char *in, int len, unsigned char *out, unsigned char tag[16])
{
	static unsigned char back[4096];
	EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
	int n;
	ok(EVP_EncryptInit_ex2(c, EVP_aes_256_gcm(), key, iv, NULL) && EVP_EncryptUpdate(c, NULL, &n, aad, aad_len) &&
	   EVP_EncryptUpdate(c, out, &n, in, len) && EVP_EncryptFinal_ex(c, out + len, &n) &&
	   EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_GET_TAG, 16, tag), "gcm encryption");
	for (int bad = 0; bad < 2; ++bad) {
		tag[15] ^= bad;
		ok(EVP_DecryptInit_ex2(c, EVP_aes_256_gcm(), key, iv, NULL) && EVP_DecryptUpdate(c, NULL, &n, aad, aad_len) &&
		   EVP_DecryptUpdate(c, back, &n, out, len) && EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_SET_TAG, 16, tag), "gcm decryption");
		ok((EVP_DecryptFinal_ex(c, back + len, &n) > 0) == !bad && !memcmp(back, in, len), "gcm tag");
		tag[15] ^= bad;
	}
	EVP_CIPHER_CTX_free(c);
}

static void test_gcm(void)
{
	unsigned char key[32], iv[12], aad[20], in[1500], out[1516], want[60], tag[16], want_tag[16], digest[32];
	// Test case 16 of the GCM specification (McGrew and Viega).
	unhex("feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308", key, sizeof key);
	unhex("cafebabefacedbaddecaf888", iv, sizeof iv);
	unhex("feedfacedeadbeeffeedfacedeadbeefabaddad2", aad, sizeof aad);
	int len = unhex("d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
			"1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39", in, sizeof in);
	unhex("522dc1f099567d07f47f37a32a84427d643a8cdcbfe5c0c97598a2bd2555d1aa"
	      "8cb08e48590dbb3da7b08b1056828838c5f61e6393ba7a0abcc9f662", want, sizeof want);
	unhex("76fc6ece0f4e1768cddf8853bb2d551b", want_tag, sizeof want_tag);
	gcm(key, iv, aad, sizeof aad, in, len, out, tag);
	ok(!memcmp(out, want, len) && !memcmp(tag, want_tag, 16), "gcm vector");

	EVP_MD_CTX *md = EVP_MD_CTX_new();
	ok(EVP_DigestInit_ex(md, EVP_sha256(), NULL), "sha256");
	memset(in, 0xff, sizeof in);
	for (len = 0; len <= 1400; len += len < 300 ? 1 : 37) {
		gcm(key, iv, in, len % 53, in, len, out, tag);
		ok(EVP_DigestUpdate(md, out, len) && EVP_DigestUpdate(md, tag, 16), "sha256");
		for (int i = 0; i < 32; ++i) key[i] ^= tag[i % 16] + i;
		for (int i = 0; i < len; ++i) in[i] = out[i];
	}
	ok(EVP_DigestFinal_ex(md, digest, NULL), "sha256");
	EVP_MD_CTX_free(md);
	for (int i = 0; i < 32; ++i) printf("%02x", digest[i]);
	puts("");
}

int main(void)
{
	test_gcm();
}
