// The certificate for the Tailscale name: which connections get it, and getting, keeping, renewing and removing it.

#include "check.hpp"
#include "extensions/tailscale_cert.hpp"
#include "http/named_certificate.hpp"

#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <sys/stat.h>

using namespace nkos;
namespace cert = extensions::tailscale_cert;
namespace tls = system::tls;

namespace {

constexpr std::int64_t day = 86400;
const std::string node = "kvm.example.ts.net";

// A self-signed pair for name, valid from now+from to now+to seconds; the key first, as tailscaled can answer.
std::string make_pair(const std::string &name, std::int64_t from, std::int64_t to)
{
	std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(EVP_EC_gen("P-256"), EVP_PKEY_free);
	std::unique_ptr<X509, decltype(&X509_free)> x(X509_new(), X509_free);
	static long serial = 0;
	X509_set_version(x.get(), X509_VERSION_3);
	ASN1_INTEGER_set(X509_get_serialNumber(x.get()), ++serial);
	X509_gmtime_adj(X509_getm_notBefore(x.get()), from);
	X509_gmtime_adj(X509_getm_notAfter(x.get()), to);
	X509_NAME_add_entry_by_txt(X509_get_subject_name(x.get()), "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char *>(name.c_str()), -1, -1, 0);
	X509_set_issuer_name(x.get(), X509_get_subject_name(x.get()));
	X509_set_pubkey(x.get(), key.get());
	X509_EXTENSION *san = X509V3_EXT_conf_nid(nullptr, nullptr, NID_subject_alt_name, ("DNS:" + name).c_str());
	X509_add_ext(x.get(), san, -1);
	X509_EXTENSION_free(san);
	X509_sign(x.get(), key.get(), EVP_sha256());
	std::unique_ptr<BIO, decltype(&BIO_free)> out(BIO_new(BIO_s_mem()), BIO_free);
	PEM_write_bio_PrivateKey(out.get(), key.get(), nullptr, nullptr, 0, nullptr, nullptr);
	PEM_write_bio_X509(out.get(), x.get());
	char *bytes = nullptr;
	const auto size = BIO_get_mem_data(out.get(), &bytes);
	return {bytes, static_cast<std::size_t>(size)};
}

tls::Parsed parsed(const std::string &pem) { return *tls::parse_certificate_pair(pem, pem); }

// The name on the certificate a client of the listener context sees; with the number of certificates sent.
std::string presented(SSL_CTX *listener, const char *sni, int version, int *count = nullptr)
{
	std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> client_ctx(SSL_CTX_new(TLS_client_method()), SSL_CTX_free);
	SSL_CTX_set_max_proto_version(client_ctx.get(), version);
	std::unique_ptr<SSL, decltype(&SSL_free)> server(SSL_new(listener), SSL_free), client(SSL_new(client_ctx.get()), SSL_free);
	BIO *a = nullptr, *b = nullptr;
	BIO_new_bio_pair(&a, 0, &b, 0);
	SSL_set_bio(server.get(), a, a);
	SSL_set_bio(client.get(), b, b);
	SSL_set_accept_state(server.get());
	SSL_set_connect_state(client.get());
	if (sni) SSL_set_tlsext_host_name(client.get(), sni);
	for (int i = 0; i < 20 && !(SSL_is_init_finished(client.get()) && SSL_is_init_finished(server.get())); i++) {
		SSL_do_handshake(client.get());
		SSL_do_handshake(server.get());
	}
	if (count) *count = sk_X509_num(SSL_get_peer_cert_chain(client.get()));
	X509 *peer = SSL_get0_peer_certificate(client.get());
	char name[256] = "";
	if (peer) X509_NAME_get_text_by_NID(X509_get_subject_name(peer), NID_commonName, name, sizeof name);
	return name;
}

void names()
{
	std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> ctx(SSL_CTX_new(TLS_server_method()), SSL_CTX_free);
	const auto own = parsed(make_pair("nanokvm", -day, day));
	std::unique_ptr<BIO, decltype(&BIO_free)> c(BIO_new_mem_buf(own.cert_out.data(), -1), BIO_free), k(BIO_new_mem_buf(own.key_out.data(), -1), BIO_free);
	std::unique_ptr<X509, decltype(&X509_free)> x(PEM_read_bio_X509(c.get(), nullptr, nullptr, nullptr), X509_free);
	std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(PEM_read_bio_PrivateKey(k.get(), nullptr, nullptr, nullptr), EVP_PKEY_free);
	SSL_CTX_use_cert_and_key(ctx.get(), x.get(), key.get(), nullptr, 1);
	http::offer_named_certificate(ctx.get());

	for (int version : {TLS1_2_VERSION, TLS1_3_VERSION}) {
		http::clear_named_certificate();
		CHECK(presented(ctx.get(), node.c_str(), version) == "nanokvm");
		const auto named = parsed(make_pair(node, -day, day));
		CHECK(http::set_named_certificate(named.cert_out + own.cert_out, named.key_out).empty());
		int count = 0;
		CHECK(presented(ctx.get(), node.c_str(), version, &count) == node && count == 2, std::to_string(count));
		CHECK(presented(ctx.get(), "KVM.Example.ts.net", version) == node);
		CHECK(presented(ctx.get(), "other.example.ts.net", version) == "nanokvm");
		CHECK(presented(ctx.get(), "nanokvm.local", version, &count) == "nanokvm" && count == 1);
		CHECK(presented(ctx.get(), nullptr, version) == "nanokvm");
		// A pair that does not fit keeps the previous one.
		CHECK(!http::set_named_certificate(named.cert_out, own.key_out).empty() && !http::set_named_certificate("", "").empty());
		CHECK(presented(ctx.get(), node.c_str(), version) == node);
		// Expired: the listener's own.
		const auto expired = parsed(make_pair(node, -2 * day, -day));
		CHECK(http::set_named_certificate(expired.cert_out, expired.key_out).empty());
		CHECK(presented(ctx.get(), node.c_str(), version) == "nanokvm");
	}
	http::clear_named_certificate();
}

bool has(const extensions::Reply &r, const std::string &text) { return r.data.find(text) != std::string::npos; }

void lifecycle(const std::string &dir)
{
	auto &e = cert::env();
	e.file = dir + "/tls/tailscale.pem";
	extensions::tailscale::CertName name{"notInstall", ""};
	e.name = [&] { return name; };
	std::string answer, error, asked;
	std::int64_t validity = -1;
	int fetches = 0;
	std::function<void()> during;
	e.fetch = [&](const std::string &domain, std::int64_t min_validity, std::string &pem) {
		fetches++;
		asked = domain;
		validity = min_validity;
		if (during) during();
		pem = answer;
		return error;
	};
	std::optional<std::string> served;
	e.serve = [&](const tls::Parsed *pair) { served = pair ? std::optional(pair->pair.leaf.der) : std::nullopt; };
	auto now = tls::now();
	e.now = [&] { return now; };
	auto issue = [] {
		auto r = cert::issue();
		cert::check::wait_job();
		return r;
	};

	// Not possible, and never on its own.
	CHECK(issue().code != 0);
	name = {"running", ""};
	CHECK(issue().code != 0 && has(cert::get_status(), "\"stored\":false"));
	name.domain = node;
	CHECK(cert::check::renew() && fetches == 0);

	// A failed first request leaves nothing.
	error = "500 Internal Server Error: acme";
	CHECK(issue().code == 0 && !std::filesystem::exists(e.file) && has(cert::get_status(), "acme"));
	error.clear();
	answer = make_pair("other.example.ts.net", -day, 89 * day);
	CHECK(issue().code == 0 && !std::filesystem::exists(e.file) && has(cert::get_status(), "another name"));

	const auto first = make_pair(node, -day, 89 * day);
	answer = first;
	CHECK(issue().code == 0 && asked == node && validity == 0 && served == parsed(first).pair.leaf.der);
	struct stat st{};
	CHECK(::stat(e.file.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600);
	CHECK(::stat((dir + "/tls").c_str(), &st) == 0 && (st.st_mode & 0777) == 0700);
	auto status = cert::get_status();
	CHECK(has(status, "\"stored\":true,\"running\":false}") && has(status, node) && !has(status, "PRIVATE"), status.data);

	// Unchanged: not written or served again.
	served.reset();
	CHECK(cert::check::renew() && validity == 0 && !served);
	// Less than a third left: a renewal is asked for; a failure keeps the pair and is told.
	now.sec += 65 * day;
	error = "no network";
	CHECK(!cert::check::renew() && validity == 30 * day && !served && has(cert::get_status(), "no network"), std::to_string(validity));
	CHECK(tls::load_certificate_pair(e.file, e.file)->pair.leaf.der == parsed(first).pair.leaf.der);
	error.clear();
	const auto second = make_pair(node, 64 * day, 154 * day);
	answer = second;
	CHECK(cert::check::renew() && served == parsed(second).pair.leaf.der && !has(cert::get_status(), "\"error\""));

	// Tailscale stopped: nothing is asked, and nothing failed.
	name = {"stopped", ""};
	fetches = 0;
	CHECK(!cert::check::renew() && fetches == 0 && !has(cert::get_status(), "\"error\""));
	// Renamed.
	name = {"running", "desk.example.ts.net"};
	const auto renamed = make_pair(name.domain, 64 * day, 154 * day);
	answer = renamed;
	CHECK(cert::check::renew() && asked == name.domain && validity == 0 && served == parsed(renamed).pair.leaf.der);

	// Removed, also while a request runs: it does not come back.
	CHECK(cert::remove().code == 0 && !served && !std::filesystem::exists(e.file));
	CHECK(cert::check::renew() && fetches == 1);
	during = [] { CHECK(cert::remove().code == 0 && cert::issue().code != 0); };
	CHECK(issue().code == 0 && !served && !std::filesystem::exists(e.file) && has(cert::get_status(), "\"stored\":false"));
}

} // namespace

int main()
{
	char dir[] = "/tmp/tailscale-cert-XXXXXX";
	if (!::mkdtemp(dir)) return 1;
	names();
	lifecycle(dir);
	std::filesystem::remove_all(dir);
	return finish("tailscale_cert_test");
}
