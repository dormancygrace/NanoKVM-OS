#include "http/named_certificate.hpp"

#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <memory>

namespace nkos::http {

namespace {

struct FreeChain {
	void operator()(STACK_OF(X509) *chain) const { sk_X509_pop_free(chain, X509_free); }
};

struct Named {
	std::unique_ptr<X509, decltype(&X509_free)> leaf{nullptr, X509_free};
	std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key{nullptr, EVP_PKEY_free};
	std::unique_ptr<STACK_OF(X509), FreeChain> chain{sk_X509_new_null()};
};
// Never destroyed: OpenSSL cleans itself up before the static objects go.
auto &named = *new std::unique_ptr<Named>;

// OpenSSL calls it once the client's hello is read, before a certificate is picked.
int choose(SSL *ssl, void *)
{
	const char *name = SSL_get_servername(ssl, TLSEXT_NAMETYPE_host_name);
	if (!name || !named || X509_check_host(named->leaf.get(), name, 0, 0, nullptr) != 1) return 1;
	// An expired pair is no better than the listener's own, which may be a valid one for the name.
	if (X509_cmp_current_time(X509_get0_notAfter(named->leaf.get())) < 0) return 1;
	SSL_certs_clear(ssl);
	return SSL_use_cert_and_key(ssl, named->leaf.get(), named->key.get(), named->chain.get(), 1) == 1;
}

} // namespace

std::string set_named_certificate(const std::string &cert_pem, const std::string &key_pem)
{
	auto next = std::make_unique<Named>();
	std::unique_ptr<BIO, decltype(&BIO_free)> certs(BIO_new_mem_buf(cert_pem.data(), static_cast<int>(cert_pem.size())), BIO_free);
	std::unique_ptr<BIO, decltype(&BIO_free)> key(BIO_new_mem_buf(key_pem.data(), static_cast<int>(key_pem.size())), BIO_free);
	// Tried on a context of its own: a pair that fails here would fail every handshake.
	std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> trial(SSL_CTX_new(TLS_server_method()), SSL_CTX_free);
	bool good = certs && key && trial && next->chain;
	if (good) {
		next->leaf.reset(PEM_read_bio_X509(certs.get(), nullptr, nullptr, nullptr));
		next->key.reset(PEM_read_bio_PrivateKey(key.get(), nullptr, nullptr, nullptr));
		good = next->leaf && next->key;
	}
	while (X509 *x = good ? PEM_read_bio_X509(certs.get(), nullptr, nullptr, nullptr) : nullptr)
		if (sk_X509_push(next->chain.get(), x) <= 0) {
			X509_free(x);
			good = false;
		}
	good = good && SSL_CTX_use_cert_and_key(trial.get(), next->leaf.get(), next->key.get(), next->chain.get(), 1) == 1;
	ERR_clear_error();
	if (!good) return "the HTTPS listener cannot use the certificate";
	named = std::move(next);
	return "";
}

void clear_named_certificate() { named.reset(); }

void offer_named_certificate(SSL_CTX *ctx) { SSL_CTX_set_cert_cb(ctx, choose, nullptr); }

} // namespace nkos::http
