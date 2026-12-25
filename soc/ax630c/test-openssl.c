// The built libcrypto against published vectors. Prints a digest of GCM results for messages of every
// length, which is the same for every implementation that OPENSSL_armcap selects.
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/params.h>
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

// The shared secret of SECRET and PEER, and the public key of SECRET.
static void x25519(const unsigned char secret[32], const unsigned char peer[32], unsigned char shared[32],
		   unsigned char public[32])
{
	size_t n = 32, m = 32;
	EVP_PKEY *ours = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, NULL, secret, 32);
	EVP_PKEY *theirs = EVP_PKEY_new_raw_public_key(EVP_PKEY_X25519, NULL, peer, 32);
	EVP_PKEY_CTX *c = EVP_PKEY_CTX_new(ours, NULL);
	ok(EVP_PKEY_get_raw_public_key(ours, public, &n), "x25519 public key");
	ok(EVP_PKEY_derive_init(c), "x25519");
	ok(EVP_PKEY_derive_set_peer(c, theirs), "x25519 peer");
	ok(EVP_PKEY_derive(c, shared, &m), "x25519 shared secret");
	EVP_PKEY_CTX_free(c);
	EVP_PKEY_free(theirs);
	EVP_PKEY_free(ours);
}

static void test_x25519(void)
{
	unsigned char secret[32], peer[32], want[32], shared[32], public[32], again[32];
	const unsigned char base[32] = { 9 };
	// RFC 7748, section 6.1: Alice's secret, Bob's public key.
	unhex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a", secret, 32);
	unhex("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f", peer, 32);
	x25519(secret, peer, shared, public);
	unhex("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742", want, 32);
	ok(!memcmp(shared, want, 32), "x25519 vector");
	unhex("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a", want, 32);
	ok(!memcmp(public, want, 32), "x25519 public key vector");

	// Section 5.2: 1000 iterations, with the public key of each secret as well.
	memcpy(secret, base, 32);
	memcpy(peer, base, 32);
	for (int i = 0; i < 1000; ++i) {
		x25519(secret, peer, shared, public);
		x25519(secret, base, again, public);
		ok(!memcmp(again, public, 32), "x25519 public key");
		memcpy(peer, secret, 32);
		memcpy(secret, shared, 32);
	}
	unhex("684cf59ba83309552800ef566f2f4d3c1c3887c49360e3875f2eb94d99532c51", want, 32);
	ok(!memcmp(secret, want, 32), "x25519 iterated vector");
}

// TestAccumulated of Go's crypto/mlkem, after the accumulated vectors of C2SP/CCTV: 10000 public keys, ciphertexts and
// secrets, and the secrets of invalid ciphertexts, for inputs from an empty SHAKE128. EXPECTED is the hash of them all.
static void test_ml_kem(const char *name, const char *expected)
{
	static unsigned char seed[64], message[32], public[1568], ciphertext[1568], secret[32], again[32], hash[32], want[32];
	size_t public_len, len, secret_len;
	EVP_MD_CTX *in = EVP_MD_CTX_new(), *out = EVP_MD_CTX_new();
	ok(EVP_DigestInit_ex(in, EVP_shake128(), NULL) && EVP_DigestInit_ex(out, EVP_shake128(), NULL), "shake128");
	for (int i = 0; i < 10000; ++i) {
		EVP_PKEY *key = NULL;
		EVP_PKEY_CTX *c = EVP_PKEY_CTX_new_from_name(NULL, name, NULL);
		ok(EVP_DigestSqueeze(in, seed, sizeof seed) && EVP_DigestSqueeze(in, message, sizeof message), "shake128");
		OSSL_PARAM make[] = { OSSL_PARAM_octet_string("seed", seed, sizeof seed), OSSL_PARAM_END };
		OSSL_PARAM encap[] = { OSSL_PARAM_octet_string("ikme", message, sizeof message), OSSL_PARAM_END };
		ok(EVP_PKEY_keygen_init(c) > 0 && EVP_PKEY_CTX_set_params(c, make) > 0 && EVP_PKEY_generate(c, &key) > 0, name);
		ok(EVP_PKEY_get_octet_string_param(key, "pub", public, sizeof public, &public_len), name);
		EVP_PKEY_CTX_free(c);

		c = EVP_PKEY_CTX_new_from_pkey(NULL, key, NULL);
		len = sizeof ciphertext;
		secret_len = sizeof secret;
		ok(EVP_PKEY_encapsulate_init(c, encap) > 0 &&
		   EVP_PKEY_encapsulate(c, ciphertext, &len, secret, &secret_len) > 0, name);
		ok(EVP_PKEY_decapsulate_init(c, NULL) > 0 &&
		   EVP_PKEY_decapsulate(c, again, &secret_len, ciphertext, len) > 0 && !memcmp(secret, again, 32), name);
		ok(EVP_DigestUpdate(out, public, public_len) && EVP_DigestUpdate(out, ciphertext, len) &&
		   EVP_DigestUpdate(out, secret, 32) && EVP_DigestSqueeze(in, ciphertext, len), "shake128");
		ok(EVP_PKEY_decapsulate(c, secret, &secret_len, ciphertext, len) > 0 && EVP_DigestUpdate(out, secret, 32), name);
		EVP_PKEY_CTX_free(c);
		EVP_PKEY_free(key);
	}
	unhex(expected, want, sizeof want);
	ok(EVP_DigestFinalXOF(out, hash, sizeof hash) && !memcmp(hash, want, sizeof want), "ML-KEM vectors");
	EVP_MD_CTX_free(in);
	EVP_MD_CTX_free(out);
}

int main(int argc, char **argv)
{
	if (argc == 3) {
		test_ml_kem(argv[1], argv[2]);
		return 0;
	}
	test_x25519();
	test_gcm();
}
