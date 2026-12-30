// Sign-in through LDAP and OpenID Connect: the LDAP client against a small server in this program (its answers are
// made here byte by byte, also ones no directory gives), filters and names, ID tokens signed with keys made here, and
// what the account store does with the people who come from outside.

#include "check.hpp"

#include "auth/external.hpp"
#include "auth/jwt.hpp"
#include "auth/ldap.hpp"
#include "auth/oidc.hpp"
#include "auth/store.hpp"
#include "common/log.hpp"

#include <openssl/bn.h>
#include <openssl/core_names.h>
#include <openssl/ecdsa.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <thread>

using namespace nkos;
using namespace std::chrono_literals;

namespace ldap = nkos::auth::ldap;

// brute_force reports a lockout to the notification service, which is not linked here.
namespace nkos::notify {
void login_locked_out(const std::string &, int, int) {}
}

namespace {

std::string bytes(std::initializer_list<int> list)
{
	std::string out;
	for (int b : list) out += static_cast<char>(b);
	return out;
}

std::string tlv(int tag, const std::string &content)
{
	std::string out(1, static_cast<char>(tag));
	if (content.size() < 0x80) out += static_cast<char>(content.size());
	else out += bytes({0x82, static_cast<int>(content.size() >> 8), static_cast<int>(content.size() & 0xff)});
	return out + content;
}

void filters()
{
	// The examples of RFC 4515, section 4, in the form RFC 4511 gives them.
	CHECK(ldap::encode_filter("(cn=Babs Jensen)") == tlv(0xa3, tlv(4, "cn") + tlv(4, "Babs Jensen")));
	CHECK(ldap::encode_filter("(!(cn=Tim Howes))") == tlv(0xa2, tlv(0xa3, tlv(4, "cn") + tlv(4, "Tim Howes"))));
	CHECK(ldap::encode_filter("(&(objectClass=Person)(|(sn=Jensen)(cn=Babs J*)))") ==
	      tlv(0xa0, tlv(0xa3, tlv(4, "objectClass") + tlv(4, "Person")) +
	                    tlv(0xa1, tlv(0xa3, tlv(4, "sn") + tlv(4, "Jensen")) + tlv(0xa4, tlv(4, "cn") + tlv(0x30, tlv(0x80, "Babs J"))))));
	CHECK(ldap::encode_filter("(o=univ*of*mich*)") ==
	      tlv(0xa4, tlv(4, "o") + tlv(0x30, tlv(0x80, "univ") + tlv(0x81, "of") + tlv(0x81, "mich"))));
	CHECK(ldap::encode_filter("(seeAlso=)") == tlv(0xa3, tlv(4, "seeAlso") + tlv(4, "")));
	CHECK(ldap::encode_filter("(cn:caseExactMatch:=Fred Flintstone)") ==
	      tlv(0xa9, tlv(0x81, "caseExactMatch") + tlv(0x82, "cn") + tlv(0x83, "Fred Flintstone")));
	CHECK(ldap::encode_filter("(o:dn:=Ace Industry)") == tlv(0xa9, tlv(0x82, "o") + tlv(0x83, "Ace Industry") + tlv(0x84, "\xff")));
	CHECK(ldap::encode_filter("(o=Parens R Us \\28for all your parenthetical needs\\29)") ==
	      tlv(0xa3, tlv(4, "o") + tlv(4, "Parens R Us (for all your parenthetical needs)")));
	CHECK(ldap::encode_filter("(cn=*\\2A*)") == tlv(0xa4, tlv(4, "cn") + tlv(0x30, tlv(0x81, "*"))));
	CHECK(ldap::encode_filter("(uid=*)") == tlv(0x87, "uid"));
	CHECK(ldap::encode_filter("(member:1.2.840.113556.1.4.1941:=cn=a)"));
	CHECK(ldap::encode_filter("(n>=5)") == tlv(0xa5, tlv(4, "n") + tlv(4, "5")));
	for (const char *bad : {"", "uid=x", "(uid=x", "(uid=x))", "(uid=x)(uid=y)", "()", "(&)", "(=x)", "(uid)", "(uid=a(b)", "(uid=\\2)", "(uid=\\zz)",
	                        "(uid=a**b)", "(n>=a*)", "(!(a=b)(c=d))", "(:=x)", "(u id=x)"})
		CHECK(!ldap::encode_filter(bad), bad);
	std::string deep;
	for (int i = 0; i < 100000; i++) deep += "(!";
	CHECK(!ldap::encode_filter(deep), "nested");
	// A name from the directory cannot end the filter it is put into.
	std::string hostile = "cn=a)(uid=*";
	auto encoded = ldap::encode_filter("(member=" + ldap::escape_filter(hostile) + ")");
	CHECK(encoded == tlv(0xa3, tlv(4, "member") + tlv(4, hostile)));
}

void groups()
{
	const std::string dn = "CN=KVM Admins,OU=Groups,DC=example,DC=com";
	CHECK(ldap::same_group(dn, "kvm admins"));
	CHECK(ldap::same_group(dn, "cn=kvm admins, ou=groups, dc=Example, dc=com"));
	CHECK(ldap::same_group("plain-name", "Plain-Name"));
	CHECK(ldap::same_group("cn=Admins\\, KVM,ou=g", "admins, kvm"));
	CHECK(ldap::same_group("cn=Admins\\2c KVM,ou=g", "admins, kvm"));
	CHECK(!ldap::same_group(dn, "kvm"));
	CHECK(!ldap::same_group(dn, "groups"));
	CHECK(!ldap::same_group(dn, ""));
	CHECK(!ldap::same_group(dn, "cn=kvm admins"));
	CHECK(!ldap::same_group("cn=x\\,cn=kvm admins,ou=g", "kvm admins"));

	auth::external::Roles roles{{"admins"}, {"operators"}, {"watchers"}, ""};
	CHECK(auth::external::role_of(roles, {"cn=watchers,dc=x", "cn=admins,dc=x"}) == "admin");
	CHECK(auth::external::role_of(roles, {"cn=watchers,dc=x", "operators"}) == "user");
	CHECK(auth::external::role_of(roles, {"others"}).empty());
	roles.otherwise = "viewer";
	CHECK(auth::external::role_of(roles, {}) == "viewer");
}

// --- the directory -------------------------------------------------------------------------------------------------

std::string message(int id, const std::string &op) { return tlv(0x30, tlv(2, bytes({id})) + op); }
std::string result(int tag, int code) { return tlv(tag, tlv(10, bytes({code})) + tlv(4, "") + tlv(4, "")); }
std::string entry(const std::string &dn, const std::vector<std::string> &values)
{
	std::string set;
	for (const auto &v : values) set += tlv(4, v);
	return tlv(0x64, tlv(4, dn) + tlv(0x30, tlv(0x30, tlv(4, "memberOf") + tlv(0x31, set))));
}

// The directory's key and its certificate, for 127.0.0.1.
struct Identity {
	EVP_PKEY *key = EVP_EC_gen("P-256");
	X509 *certificate = X509_new();
	std::string pem;
	Identity()
	{
		X509_set_version(certificate, X509_VERSION_3);
		ASN1_INTEGER_set(X509_get_serialNumber(certificate), 1);
		X509_gmtime_adj(X509_getm_notBefore(certificate), -3600);
		X509_gmtime_adj(X509_getm_notAfter(certificate), 3600);
		X509_set_pubkey(certificate, key);
		X509_NAME *name = X509_NAME_new();
		X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char *>("directory"), -1, -1, 0);
		X509_set_subject_name(certificate, name);
		X509_set_issuer_name(certificate, name);
		X509_NAME_free(name);
		X509_EXTENSION *address = X509V3_EXT_conf_nid(nullptr, nullptr, NID_subject_alt_name, "IP:127.0.0.1");
		X509_add_ext(certificate, address, -1);
		X509_EXTENSION_free(address);
		X509_sign(certificate, key, EVP_sha256());
		BIO *out = BIO_new(BIO_s_mem());
		PEM_write_bio_X509(out, certificate);
		char *data = nullptr;
		pem.assign(data, static_cast<std::size_t>((BIO_get_mem_data(out, &data), BIO_pending(out))));
		BIO_free(out);
	}
	~Identity()
	{
		X509_free(certificate);
		EVP_PKEY_free(key);
	}
	Identity(const Identity &) = delete;
	Identity &operator=(const Identity &) = delete;
};

const Identity &identity()
{
	static const Identity one;
	return one;
}

// Answers one connection: respond gives the bytes to send for each request (its number from 1, its operation's tag
// and all of it); empty ends the connection. After the go-ahead for StartTLS the connection is encrypted, with ldaps
// from its beginning.
class Directory {
public:
	using Respond = std::function<std::string(int id, int tag, const std::string &request)>;
	explicit Directory(Respond respond, bool ldaps = true)
	{
		listener_ = ::socket(AF_INET, SOCK_STREAM, 0);
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		socklen_t size = sizeof address;
		if (::bind(listener_, reinterpret_cast<sockaddr *>(&address), size) != 0 || ::listen(listener_, 4) != 0) std::abort();
		getsockname(listener_, reinterpret_cast<sockaddr *>(&address), &size);
		port = ntohs(address.sin_port);
		thread_ = std::thread([this, ldaps, respond = std::move(respond)] {
			int fd = ::accept(listener_, nullptr, nullptr);
			SSL_CTX *context = SSL_CTX_new(TLS_server_method());
			SSL_CTX_use_certificate(context, identity().certificate);
			SSL_CTX_use_PrivateKey(context, identity().key);
			SSL *tls = nullptr;
			auto encrypt = [&] {
				tls = SSL_new(context);
				SSL_set_fd(tls, fd);
				return SSL_accept(tls) == 1;
			};
			char buffer[8192];
			bool open = fd >= 0 && (!ldaps || encrypt());
			for (ssize_t n; open && (n = tls ? SSL_read(tls, buffer, sizeof buffer) : ::recv(fd, buffer, sizeof buffer, 0)) > 4;) {
				std::string request(buffer, static_cast<std::size_t>(n));
				if (!tls) in_the_clear += request;
				std::size_t header = static_cast<unsigned char>(request[1]) & 0x80 ? 2 + (static_cast<unsigned char>(request[1]) & 0x7f) : 2;
				int tag = static_cast<unsigned char>(request[header + 3]);
				seen += static_cast<char>(tag);
				std::string answer = respond(static_cast<unsigned char>(request[header + 2]), tag, request);
				if (answer.empty()) break;
				if (tls) (void)SSL_write(tls, answer.data(), static_cast<int>(answer.size()));
				else (void)::send(fd, answer.data(), answer.size(), MSG_NOSIGNAL);
				if (!tls && tag == 0x77 && answer == message(1, result(0x78, 0))) open = encrypt();
			}
			SSL_free(tls);
			SSL_CTX_free(context);
			if (fd >= 0) ::close(fd);
		});
	}
	~Directory() { finish(); }
	void finish()
	{
		if (!thread_.joinable()) return;
		::shutdown(listener_, SHUT_RDWR);
		thread_.join();
		::close(listener_);
	}
	int port = 0;
	// Once finish() has returned: the tags of the requests, and all that came without encryption.
	std::string seen, in_the_clear;

private:
	int listener_ = -1;
	std::thread thread_;
};

ldap::Settings to(int port, const std::string &security = "ldaps")
{
	ldap::Settings s;
	s.server = "127.0.0.1";
	s.port = port;
	s.security = security;
	s.ca = identity().pem;
	s.bindDn = "cn=lookup";
	s.bindPassword = "secret";
	s.baseDn = "dc=x";
	return s;
}

void directory()
{
	using Kind = ldap::Answer::Kind;
	const std::string person = "cn=Anna,dc=x";
	// A directory with one person, whose password is "right".
	auto usual = [&](int id, int tag, const std::string &request) -> std::string {
		if (tag == 0x60) {
			bool ok = request.find("cn=lookup") != std::string::npos ? request.ends_with("secret") : request.ends_with("right");
			return message(id, result(0x61, ok ? 0 : 49));
		}
		if (tag == 0x63) {
			if (request.find("anna") == std::string::npos) return message(id, result(0x65, 0));
			// A referral to elsewhere is passed over.
			return message(id, entry(person, {"cn=admins,dc=x"})) + message(id, tlv(0x73, tlv(4, "ldap://other"))) + message(id, result(0x65, 0));
		}
		return "";
	};
	{
		Directory d(usual);
		auto a = ldap::check(to(d.port), "anna", "right");
		CHECK(a.kind == Kind::ok && a.dn == person && a.groups == std::vector<std::string>{"cn=admins,dc=x"}, a.detail);
		d.finish();
		CHECK(d.seen == std::string("\x60\x63\x60\x42", 4), "the lookup account, the search, the person, the end");
	}
	{
		Directory d(usual);
		CHECK(ldap::check(to(d.port), "anna", "bad").kind == Kind::wrong);
	}
	{
		Directory d(usual);
		CHECK(ldap::check(to(d.port), "boris", "right").kind == Kind::wrong);
	}
	// The own name for the search: the entry that the filter finds must take the password too.
	for (bool same : {true, false}) {
		Directory d([&](int id, int tag, const std::string &request) {
			bool other = !same && tag == 0x60 && request.find(person) != std::string::npos;
			return other ? message(id, result(0x61, 49)) : usual(id, tag, request);
		});
		auto s = to(d.port);
		s.bindDn = "{username}@corp";
		CHECK(ldap::check(s, "anna", "right").kind == (same ? Kind::ok : Kind::wrong), "the own name");
	}
	// A password with a one-time code in it: the directory takes it once.
	{
		int binds = 0;
		Directory d([&](int id, int tag, const std::string &request) { return tag == 0x60 && binds++ ? message(id, result(0x61, 49)) : usual(id, tag, request); });
		auto s = to(d.port);
		s.bindDn = "cn={username}, DC=x";
		CHECK(ldap::check(s, "anna", "right").kind == Kind::ok, "the own entry, once");
	}
	// No password is a bind that succeeds without one: the directory is not even asked.
	CHECK(ldap::check(to(1), "anna", "").kind == Kind::wrong);
	{
		Directory d(usual);
		auto s = to(d.port);
		s.bindPassword = "other";
		CHECK(ldap::check(s, "anna", "right").kind == Kind::failed, "the lookup account's password");
	}

	// An answer with what for the search, after a usual bind.
	auto search = [&](std::function<std::string(int)> what) {
		Directory d([&](int id, int tag, const std::string &) { return tag == 0x60 ? message(id, result(0x61, 0)) : tag == 0x63 ? what(id) : ""; });
		return ldap::check(to(d.port), "anna", "right", 1500ms);
	};
	CHECK(search([&](int id) { return message(id, entry(person, {})) + message(id, result(0x65, 0)); }).kind == Kind::ok);
	CHECK(search([&](int id) { return message(id, entry(person, {})) + message(id, entry("cn=other", {})) + message(id, result(0x65, 0)); }).kind == Kind::failed, "two people");
	CHECK(search([&](int id) { return message(id, entry(person, {})) + message(id, result(0x65, 4)); }).kind == Kind::failed, "more than were asked for");
	CHECK(search([&](int id) { return message(id, entry("", {})) + message(id, result(0x65, 0)); }).kind == Kind::failed, "an entry without a name");
	CHECK(search([&](int id) { return message(id + 1, entry(person, {})) + message(id, result(0x65, 0)); }).kind == Kind::wrong, "an answer to something else");
	CHECK(search([&](int) { return message(0, result(0x78, 52)); }).kind == Kind::failed, "a notice of disconnection");
	CHECK(search([&](int) { return std::string("HTTP/1.1 400 Bad Request\r\n\r\n"); }).kind == Kind::failed);
	CHECK(search([&](int) { return bytes({0x30, 0x84, 0x7f, 0xff, 0xff, 0xff, 0, 0}); }).kind == Kind::failed, "a huge message");
	CHECK(search([&](int) { return bytes({0x30, 0x80, 0, 0}); }).kind == Kind::failed, "no length");
	CHECK(search([&](int id) { return message(id, bytes({0x64, 0x50, 4, 1})); }).kind == Kind::failed, "lengths beyond the message");
	CHECK(search([&](int id) { return message(id, tlv(0x65, "")); }).kind == Kind::failed, "no result");
	CHECK(search([&](int) { return std::string(); }).kind == Kind::failed, "the connection closed");
	auto begun = std::chrono::steady_clock::now();
	CHECK(search([&](int) { return bytes({0x30, 0x20, 2}); }).kind == Kind::failed, "half a message");
	CHECK(std::chrono::steady_clock::now() - begun < 4s, "the time limit");

	// Without encryption, where the administrator chose it. Another word for it is not taken for it.
	{
		Directory d(usual, false);
		auto a = ldap::check(to(d.port, "none"), "anna", "right");
		CHECK(a.kind == Kind::ok && a.dn == person && a.groups.size() == 1, a.detail);
		d.finish();
		CHECK(d.seen == std::string("\x60\x63\x60\x42", 4));
	}
	{
		Directory d(usual, false);
		CHECK(ldap::check(to(d.port, "none"), "anna", "bad").kind == Kind::wrong);
	}
	for (const char *security : {"", "LDAPS", "plain"}) {
		Directory d(usual, false);
		CHECK(ldap::check(to(d.port, security), "anna", "right").kind == Kind::failed, security);
		d.finish();
		CHECK(d.seen.empty(), security);
	}

	const std::string go_ahead = message(1, result(0x78, 0));
	const std::string start = tlv(0x30, tlv(2, bytes({1})) + tlv(0x77, tlv(0x80, "1.3.6.1.4.1.1466.20037")));
	{
		Directory d([&](int id, int tag, const std::string &request) { return tag == 0x77 ? go_ahead : usual(id, tag, request); }, false);
		auto a = ldap::check(to(d.port, "starttls"), "anna", "right");
		CHECK(a.kind == Kind::ok && a.dn == person, a.detail);
		d.finish();
		CHECK(d.in_the_clear == start && d.seen == std::string("\x77\x60\x63\x60\x42", 5), "only the request for StartTLS is readable");
	}
	// No StartTLS: refused, unavailable, the connection closed, no answer, something else behind the go-ahead,
	// and data smuggled in behind it. The names and the passwords stay here.
	for (const std::string &answer : {message(1, result(0x78, 2)), message(1, result(0x78, 52)), std::string(), bytes({0x30, 0x20, 2}),
	                                  go_ahead + "x", go_ahead + message(2, result(0x61, 0))}) {
		Directory d([&](int, int tag, const std::string &) { return tag == 0x77 ? answer : std::string(); }, false);
		CHECK(ldap::check(to(d.port, "starttls"), "anna", "right", 1500ms).kind == Kind::failed);
		d.finish();
		CHECK(d.in_the_clear == start, "no password without encryption");
	}
	// A directory without TLS at the port for LDAPS, and one whose certificate is not the one trusted.
	{
		Directory d(usual, false);
		CHECK(ldap::check(to(d.port), "anna", "right", 1500ms).kind == Kind::failed);
		d.finish();
		CHECK(d.in_the_clear.find("secret") == std::string::npos && d.in_the_clear.find("cn=lookup") == std::string::npos);
	}
	for (const char *security : {"ldaps", "starttls"}) {
		Directory d([&](int id, int tag, const std::string &request) { return tag == 0x77 ? go_ahead : usual(id, tag, request); },
		            security == std::string("ldaps"));
		auto s = to(d.port, security);
		s.ca = Identity().pem;
		auto a = ldap::check(s, "anna", "right");
		CHECK(a.kind == Kind::failed && a.detail.find("not trusted") != std::string::npos, a.detail);
		d.finish();
		CHECK(d.seen.find('\x60') == std::string::npos, security);
	}
}

// --- ID tokens -----------------------------------------------------------------------------------------------------

std::string b64(const std::string &s) { return auth::base64url(reinterpret_cast<const unsigned char *>(s.data()), s.size()); }

std::string big(EVP_PKEY *key, const char *name)
{
	BIGNUM *n = nullptr;
	EVP_PKEY_get_bn_param(key, name, &n);
	std::string out(static_cast<std::size_t>(BN_num_bytes(n)), '\0');
	BN_bn2bin(n, reinterpret_cast<unsigned char *>(out.data()));
	BN_free(n);
	return out;
}

std::string padded(std::string s, std::size_t size) { return std::string(size - s.size(), '\0') + s; }

std::string sign(EVP_PKEY *key, const std::string &header, const std::string &claims, bool pss = false)
{
	std::string text = b64(header) + "." + b64(claims);
	EVP_MD_CTX *context = EVP_MD_CTX_new();
	EVP_PKEY_CTX *options = nullptr;
	EVP_DigestSignInit(context, &options, EVP_sha256(), nullptr, key);
	if (pss) {
		EVP_PKEY_CTX_set_rsa_padding(options, RSA_PKCS1_PSS_PADDING);
		EVP_PKEY_CTX_set_rsa_pss_saltlen(options, RSA_PSS_SALTLEN_DIGEST);
	}
	std::size_t size = 0;
	EVP_DigestSign(context, nullptr, &size, reinterpret_cast<const unsigned char *>(text.data()), text.size());
	std::string signature(size, '\0');
	EVP_DigestSign(context, reinterpret_cast<unsigned char *>(signature.data()), &size, reinterpret_cast<const unsigned char *>(text.data()), text.size());
	signature.resize(size);
	EVP_MD_CTX_free(context);
	if (EVP_PKEY_is_a(key, "EC")) {
		const auto *der = reinterpret_cast<const unsigned char *>(signature.data());
		ECDSA_SIG *pair = d2i_ECDSA_SIG(nullptr, &der, static_cast<long>(signature.size()));
		std::string raw(64, '\0');
		BN_bn2binpad(ECDSA_SIG_get0_r(pair), reinterpret_cast<unsigned char *>(raw.data()), 32);
		BN_bn2binpad(ECDSA_SIG_get0_s(pair), reinterpret_cast<unsigned char *>(raw.data()) + 32, 32);
		ECDSA_SIG_free(pair);
		signature = raw;
	}
	return text + "." + b64(signature);
}

void tokens()
{
	namespace oidc = auth::oidc;
	EVP_PKEY *rsa = EVP_RSA_gen(2048), *other = EVP_RSA_gen(2048), *weak = EVP_RSA_gen(1024), *ec = EVP_EC_gen("P-256");
	auto rsa_jwk = [](EVP_PKEY *key, const std::string &id) {
		return "{\"kty\":\"RSA\",\"kid\":\"" + id + "\",\"use\":\"sig\",\"n\":\"" + b64(big(key, OSSL_PKEY_PARAM_RSA_N)) + "\",\"e\":\"AQAB\"}";
	};
	const std::string keys = "{\"keys\":[{\"kty\":\"OKP\",\"crv\":\"Ed25519\",\"x\":\"AA\"}," + rsa_jwk(rsa, "r") + "," + rsa_jwk(weak, "w") +
	                         ",{\"kty\":\"EC\",\"kid\":\"e\",\"crv\":\"P-256\",\"x\":\"" + b64(padded(big(ec, OSSL_PKEY_PARAM_EC_PUB_X), 32)) + "\",\"y\":\"" +
	                         b64(padded(big(ec, OSSL_PKEY_PARAM_EC_PUB_Y), 32)) + "\"}]}";
	const oidc::Provider provider{"https://sso.example/", "", "", "", "", false};
	oidc::Settings settings;
	settings.clientId = "kvm";
	const std::int64_t now = 1'800'000'000;
	auto claims = [&](const std::string &change = "", const std::string &with = "") {
		std::string text = R"({"iss":"https://sso.example/","aud":"kvm","sub":"42","nonce":"n1","iat":1799999990,"exp":1800000300,"groups":["a","b"],"realm_access":{"roles":["r1"]},"x.y":"direct"})";
		if (!change.empty()) {
			auto at = text.find(change);
			CHECK(at != std::string::npos, change);
			text.replace(at, change.size(), with);
		}
		return text;
	};
	oidc::TokenProblem problem{};
	std::string error;
	auto verify = [&](const std::string &token) { return oidc::verify_id_token(token, keys, provider, settings, "n1", now, problem, error); };
	const std::string rs = R"({"alg":"RS256","kid":"r"})";

	auto good = verify(sign(rsa, rs, claims()));
	CHECK(good, error);
	if (good) {
		CHECK(oidc::claim(*good, "groups") == std::vector<std::string>({"a", "b"}));
		CHECK(oidc::claim(*good, "realm_access.roles") == std::vector<std::string>{"r1"});
		CHECK(oidc::claim(*good, "x.y") == std::vector<std::string>{"direct"});
		CHECK(oidc::claim(*good, "realm_access").empty() && oidc::claim(*good, "a.b.c").empty() && oidc::claim(*good, "").empty());
	}
	CHECK(verify(sign(rsa, R"({"alg":"RS256"})", claims())), "a token that names no key");
	CHECK(verify(sign(rsa, R"({"alg":"PS256","kid":"r"})", claims(), true)), error);
	CHECK(verify(sign(ec, R"({"alg":"ES256","kid":"e"})", claims())), error);
	CHECK(verify(sign(rsa, rs, claims("\"kvm\"", "[\"kvm\"]"))), "one audience in a list");
	CHECK(verify(sign(rsa, rs, claims("\"aud\":\"kvm\"", R"("aud":["kvm","api"],"azp":"kvm")"))), error);

	CHECK(!verify(sign(other, rs, claims())), "another key under this name");
	CHECK(!verify(sign(other, R"({"alg":"RS256","kid":"new"})", claims())) && problem == oidc::TokenProblem::unknown_key);
	CHECK(!verify(sign(weak, R"({"alg":"RS256","kid":"w"})", claims())), "a short key");
	CHECK(!verify(sign(ec, R"({"alg":"RS256","kid":"e"})", claims())), "a key of another kind");
	CHECK(!verify(b64(R"({"alg":"none"})") + "." + b64(claims()) + "."), "no signature");
	CHECK(!verify(b64(R"({"alg":"HS256","kid":"r"})") + "." + b64(claims()) + "." + b64(std::string(32, 'x'))), "a shared secret");
	std::string token = sign(rsa, rs, claims()), forged = token;
	auto dot = token.find('.'), end = token.rfind('.');
	forged.replace(dot + 1, end - dot - 1, b64(claims("\"42\"", "\"43\"")));
	CHECK(!verify(forged), "claims changed after the signature");
	for (const std::string &bad : {std::string(), std::string("."), std::string(".."), token + ".x", token.substr(0, end), std::string("a.b.c")}) CHECK(!verify(bad), bad);
	struct {
		const char *change, *with;
	} refused[] = {
	    {"https://sso.example/", "https://evil.example/"}, {"\"kvm\"", "\"other\""}, {"\"aud\":\"kvm\"", R"("aud":["kvm","api"])"},
	    {"\"aud\":\"kvm\"", R"("aud":["kvm","api"],"azp":"api")"}, {"\"n1\"", "\"n2\""}, {"\"sub\":\"42\"", "\"sub\":\"\""},
	    {"\"sub\":\"42\"", "\"sub\":42"}, {"\"exp\":1800000300", "\"exp\":\"1800000300\""}, {",\"exp\":1800000300", ""},
	};
	for (const auto &r : refused) CHECK(!verify(sign(rsa, rs, claims(r.change, r.with))), r.with);
	CHECK(!verify(sign(rsa, rs, claims("1800000300", "1799990000"))) && problem == oidc::TokenProblem::clock, "expired");
	CHECK(!verify(sign(rsa, rs, claims("1799999990", "1800009990"))) && problem == oidc::TokenProblem::clock, "from the future");
	for (auto *key : {rsa, other, weak, ec}) EVP_PKEY_free(key);

	// The provider's description.
	auto described = [](const std::string &issuer, const std::string &scheme = "https") {
		return "{\"issuer\":\"" + issuer + "\",\"authorization_endpoint\":\"https://sso.example/auth?x=1\",\"token_endpoint\":\"" + scheme +
		       "://sso.example/token\",\"jwks_uri\":\"https://sso.example/keys\",\"token_endpoint_auth_methods_supported\":[\"client_secret_post\"]}";
	};
	CHECK(oidc::discovery_url("https://sso.example/a/") == "https://sso.example/a/.well-known/openid-configuration");
	auto p = oidc::parse_provider(described("https://sso.example/"), "https://sso.example", error);
	CHECK(p && p->issuer == "https://sso.example/" && p->secret_in_body, error);
	CHECK(!oidc::parse_provider(described("https://other.example"), "https://sso.example", error));
	CHECK(!oidc::parse_provider(described("https://sso.example", "http"), "https://sso.example", error));
	CHECK(!oidc::parse_provider("<html>", "https://sso.example", error) && !oidc::parse_provider("{}", "https://sso.example", error));
	if (p) {
		oidc::Attempt attempt{"s&t", "n", "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk", "https://kvm/cb"};
		auto url = oidc::authorize_url(*p, settings, attempt);
		CHECK(url.starts_with("https://sso.example/auth?x=1&response_type=code&client_id=kvm&"), url);
		CHECK(url.find("&state=s%26t&") != std::string::npos && url.find("prompt") == std::string::npos, url);
		CHECK(url.find("code_challenge=E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM&") != std::string::npos, "RFC 7636, appendix B");
		using Ask = oidc::Attempt::Ask;
		attempt.ask = Ask::sign_in;
		CHECK(oidc::authorize_url(*p, settings, attempt).ends_with("&prompt=login&max_age=0"));
		attempt.ask = Ask::account;
		CHECK(oidc::authorize_url(*p, settings, attempt).ends_with("&prompt=select_account"));
		settings.clientSecret = "a b%";
		auto body = oidc::token_request(*p, settings, attempt, "c d");
		CHECK(body.body.find("&client_secret=a%20b%25") != std::string::npos && body.body.find("code=c%20d&") != std::string::npos, body.body);
		p->secret_in_body = false;
		auto basic = oidc::token_request(*p, settings, attempt, "c");
		CHECK(basic.body.find("secret") == std::string::npos && basic.headers.back().second == "Basic a3ZtOmElMjBiJTI1", basic.headers.back().second);
	}

	CHECK(oidc::account_name("Anna.B@Corp.example") == "anna.b");
	CHECK(oidc::account_name("J\xc3\xbcrgen K") == "j_rgen_k");
	CHECK(!oidc::account_name("@corp") && !oidc::account_name("") && !oidc::account_name("_x") && !oidc::account_name(std::string(33, 'a')));
}

void accounts(const std::string &dir)
{
	auth::Store s(dir + "/pwd");
	std::string error;
	bool changed = false;
	CHECK(s.create("Boss", "a-password", "admin", error), error);
	const std::string one = std::string(auth::oidc_mark) + "one", two = std::string(auth::oidc_mark) + "two";

	auto anna = s.sign_in_external("anna", auth::ldap_mark, "user", changed, error);
	CHECK(anna && !changed && anna->origin() == "ldap" && anna->role == "user", error);
	auto olga = s.sign_in_external("olga", one, "viewer", changed, error);
	CHECK(olga && olga->origin() == "oidc", error);
	// No name of the device's own accounts, nor of another person, can be had from outside.
	for (const char *name : {"admin", "Boss", "boss"}) CHECK(!s.sign_in_external(name, auth::ldap_mark, "admin", changed, error) && error == auth::errors::name_taken, name);
	CHECK(!s.sign_in_external("olga", two, "admin", changed, error) && error == auth::errors::name_taken);
	CHECK(!s.sign_in_external("olga", auth::ldap_mark, "admin", changed, error) && error == auth::errors::name_taken);
	CHECK(!s.sign_in_external("anna", one + "x", "admin", changed, error));
	// The same person under a new name at the provider keeps the account.
	auto renamed = s.sign_in_external("helga", one, "viewer", changed, error);
	CHECK(renamed && renamed->username == "olga" && renamed->token_version == olga->token_version);
	// Another role ends the sessions made with the old one.
	auto raised = s.sign_in_external("olga", one, "admin", changed, error);
	CHECK(raised && changed && raised->role == "admin" && !s.validate_token("olga", olga->token_version, error) && s.validate_token("olga", raised->token_version, error));

	// The mark is no password, and there is nothing to change here.
	for (const std::string &password : {std::string(auth::ldap_mark), std::string(), std::string("x")}) CHECK(!s.authenticate("anna", password, error) && error != "x");
	error.clear();
	CHECK(!s.set_password("anna", "new-password", {}, {}, error) && error == auth::errors::external_account);
	auth::UserPatch patch;
	patch.role = "admin";
	CHECK(!s.update("admin", "anna", patch, changed, error) && error == auth::errors::external_account);
	patch = {};
	patch.username = "other";
	CHECK(!s.update("admin", "anna", patch, changed, error));
	patch = {};
	patch.enabled = false;
	CHECK(s.update("admin", "anna", patch, changed, error), error);
	CHECK(!s.sign_in_external("anna", auth::ldap_mark, "admin", changed, error) && error == auth::errors::account_disabled);
	auth::Store again(dir + "/pwd");
	auto kept = again.get("olga", error);
	CHECK(kept && kept->origin() == "oidc" && kept->role == "admin", error);
}

// An account of the device that its owner has linked to a person at the provider.
void links(const std::string &dir)
{
	const std::string path = dir + "/linked";
	auth::Store s(path);
	std::string error;
	bool changed = false;
	const std::string one = std::string(auth::oidc_mark) + "one", two = std::string(auth::oidc_mark) + "two";
	CHECK(s.create("oleg", "a-password", "user", error) && s.create("boss", "a-password", "admin", error), error);
	auto version = [&](const char *name) { return s.get(name, error)->token_version; };
	auto linked = [&](const char *name) { return s.get(name, error)->oidc_link.has_value(); };

	CHECK(!s.sign_in_external("oleg", one, "admin", changed, error) && error == auth::errors::name_taken, "the same name is no link");
	CHECK(!s.link_oidc("oleg", version("oleg") + 1, {one, "Oleg"}, error) && error == auth::errors::session_revoked, "another state of the account");
	CHECK(!s.link_oidc("nobody", 1, {one, "Oleg"}, error) && error == auth::errors::user_not_found);
	const auto before = version("oleg");
	CHECK(s.link_oidc("oleg", before, {one, "Oleg"}, error), error);
	CHECK(!s.link_oidc("oleg", before, {two, "Olga"}, error) && error == auth::errors::already_linked);
	CHECK(!s.link_oidc("boss", version("boss"), {one, "Oleg"}, error) && error == auth::errors::identity_used, "one account for a person");

	// The account stays the device's: its name, its role, its password and its sessions.
	auto in = s.sign_in_external("other-name", one, "viewer", changed, error);
	CHECK(in && !changed && in->username == "oleg" && in->role == "user" && in->origin().empty() && in->token_version == before, error);
	CHECK(s.sign_in_external("", one, "viewer", changed, error), "a person with an account needs no name");
	CHECK(!s.sign_in_external("", two, "viewer", changed, error) && error != auth::errors::name_taken);
	CHECK(s.authenticate("oleg", "a-password", error), "the password still works");
	CHECK(!s.sign_in_external("oleg", two, "admin", changed, error) && error == auth::errors::name_taken, "another person with the name");
	CHECK(!s.sign_in_external("oleg", auth::ldap_mark, "admin", changed, error) && error == auth::errors::name_taken);
	// One who has an account already cannot be linked to another.
	CHECK(s.sign_in_external("olga", two, "viewer", changed, error), error);
	CHECK(!s.link_oidc("boss", version("boss"), {two, "Olga"}, error) && error == auth::errors::identity_used);
	CHECK(!s.link_oidc("olga", version("olga"), {one + "x", "x"}, error) && error == auth::errors::external_account);

	// A new name and role go with it; a disabled account does not open.
	auth::UserPatch patch;
	patch.username = "oleg2", patch.role = "viewer";
	CHECK(s.update("boss", "oleg", patch, changed, error) && linked("oleg2"), error);
	patch = {};
	patch.enabled = false;
	CHECK(s.update("boss", "oleg2", patch, changed, error), error);
	CHECK(!s.sign_in_external("oleg", one, "admin", changed, error) && error == auth::errors::account_disabled);
	patch.enabled = true;
	CHECK(s.update("boss", "oleg2", patch, changed, error), error);

	// Kept in the file; a new password takes the link away, whoever sets it.
	{
		auth::Store again(path);
		auto kept = again.get("oleg2", error);
		CHECK(kept && kept->oidc_link && kept->oidc_link->mark == one && kept->oidc_link->name == "Oleg", error);
	}
	CHECK(s.set_password("oleg2", "new-password", {}, {}, error) && !linked("oleg2"), error);
	CHECK(s.sign_in_external("oleg", one, "viewer", changed, error)->username == "oleg", "the person is a new one again");

	// Links that a restored file must not have are left out, and the accounts stay.
	auto user = [](const std::string &name, const std::string &password, const std::string &rest) {
		return R"({"username":")" + name + R"(","password":")" + password + R"(","role":"admin","enabled":true,"tokenVersion":5)" + rest + "}";
	};
	auto link = [](const std::string &mark) { return R"(,"oidcLink":{"mark":")" + mark + R"(","name":"x"})"; };
	const std::string text = R"({"version":1,"users":[)" + user("a", "x", link(one)) + "," + user("b", two, "") + "," + user("c", "x", link(two)) + "," +
	                         user("d", "x", link("x")) + "," + user("e", "x", link(auth::oidc_mark)) + "," + user("f", std::string(auth::oidc_mark) + "f", link(two + "2")) + "," +
	                         user("g", "x", link(two + "3") + R"(,"mustChangePassword":true)") + "," + user("h", "x", R"(,"oidcLink":null)") + "," + user("i", "x", link(one)) + "]}";
	std::ofstream(dir + "/restored") << text;
	auth::Store restored(dir + "/restored");
	auto users = restored.list(error);
	CHECK(users && users->size() == 9, error);
	if (users)
		for (const auto &u : *users) CHECK(u.oidc_link.has_value() == (u.username == "a"), u.username);
}

void settings()
{
	using namespace auth::external;
	LdapSettings l;
	l.directory.server = "ldap.example";
	l.directory.baseDn = "dc=x";
	CHECK(problem(l), "nobody could sign in");
	l.roles.admin = {"admins"};
	CHECK(!problem(l), problem(l).value_or(""));
	for (auto change : std::initializer_list<std::function<void(LdapSettings &)>>{
	         [](auto &s) { s.directory.server = "ldap://x"; }, [](auto &s) { s.directory.port = 0; }, [](auto &s) { s.directory.security = "tls"; },
	         [](auto &s) { s.directory.baseDn.clear(); }, [](auto &s) { s.directory.userFilter = "(uid=anna)"; },
	         [](auto &s) { s.directory.userFilter = "(uid={username}"; }, [](auto &s) { s.directory.groupFilter = "{dn}"; },
	         [](auto &s) { s.directory.ca = "x"; }, [](auto &s) { s.roles.otherwise = "admin"; }}) {
		LdapSettings bad = l;
		change(bad);
		CHECK(problem(bad));
	}
	for (const char *security : {"ldaps", "starttls", "none"}) {
		l.directory.security = security;
		CHECK(!problem(l), security);
	}
	OidcSettings o;
	o.provider.issuer = "https://sso.example";
	o.provider.clientId = "kvm";
	o.roles.otherwise = "viewer";
	CHECK(!problem(o), problem(o).value_or(""));
	for (auto change : std::initializer_list<std::function<void(OidcSettings &)>>{
	         [](auto &s) { s.provider.issuer = "file:///etc/passwd"; }, [](auto &s) { s.provider.issuer += "?a"; }, [](auto &s) { s.provider.clientId.clear(); },
	         [](auto &s) { s.provider.scopes = "profile"; }, [](auto &s) { s.provider.usernameClaim.clear(); }, [](auto &s) { s.name = "a\nb"; }}) {
		OidcSettings bad = o;
		change(bad);
		CHECK(problem(bad));
	}
}

} // namespace

int main()
{
	std::string dir = std::filesystem::temp_directory_path() / "nkos-external-XXXXXX";
	if (!::mkdtemp(dir.data())) return 2;
	log::set_level("error");
	filters();
	groups();
	directory();
	tokens();
	accounts(dir);
	links(dir);
	settings();
	std::filesystem::remove_all(dir);
	return finish("external sign-in");
}
