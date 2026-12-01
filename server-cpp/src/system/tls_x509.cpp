#include "system/tls_x509.hpp"

#include "common/fs.hpp"
#include "common/gojson.hpp"
#include "config/config.hpp"

#include <openssl/core_names.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/x509v3.h>

#include <arpa/inet.h>
#include <array>
#include <cerrno>
#include <climits>
#include <ctime>
#include <format>
#include <memory>
#include <set>

namespace nkos::system::tls {

namespace {

using Bio = std::unique_ptr<BIO, decltype(&BIO_free)>;
using Cert = std::unique_ptr<X509, decltype(&X509_free)>;
using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;

struct OpenSslFree {
	void operator()(void *ptr) const { OPENSSL_free(ptr); }
};

struct PemBlock {
	std::unique_ptr<char, OpenSslFree> name, headers;
	std::unique_ptr<unsigned char, OpenSslFree> bytes;
	long size;
};

// OpenSSL treats a blank line as the end of the optional PEM headers.
std::string_view normalize_pem(std::string_view pem, std::string &normalized)
{
	bool in_block = false, headers = false, body = false;
	std::size_t copied = 0;
	for (std::size_t start = 0; start < pem.size();) {
		auto newline = pem.find('\n', start);
		auto end = newline == std::string_view::npos ? pem.size() : newline + 1;
		auto line = pem.substr(start, end - start);
		if (line.starts_with("-----BEGIN ")) {
			in_block = true;
			headers = body = false;
		} else if (line.starts_with("-----END ")) {
			in_block = false;
		} else if (in_block) {
			if (line.find_first_not_of(" \t\r\n") == std::string_view::npos) {
				if (headers && !body) {
					body = true;  // Retain the separator in PEM with headers.
				} else {
					normalized.append(pem.substr(copied, start - copied));
					copied = end;
				}
			} else if (!body && line.find(':') != std::string_view::npos) {
				headers = true;
			} else {
				body = true;
			}
		}
		start = end;
	}
	if (!copied) return pem;
	normalized.append(pem.substr(copied));
	return normalized;
}

Bio input_bio(std::string_view pem)
{
	if (pem.size() > INT_MAX) return {nullptr, BIO_free};
	return {BIO_new_mem_buf(pem.empty() ? "" : pem.data(), static_cast<int>(pem.size())), BIO_free};
}

std::expected<std::optional<PemBlock>, std::string> read_pem(BIO *bio)
{
	char *name = nullptr, *headers = nullptr;
	unsigned char *bytes = nullptr;
	long size = 0;
	ERR_clear_error();
	int ok = PEM_read_bio(bio, &name, &headers, &bytes, &size);
	PemBlock block{std::unique_ptr<char, OpenSslFree>(name), std::unique_ptr<char, OpenSslFree>(headers),
	               std::unique_ptr<unsigned char, OpenSslFree>(bytes), size};
	if (ok == 1) return std::optional(std::move(block));
	auto err = ERR_peek_last_error();
	ERR_clear_error();
	if (ERR_GET_LIB(err) == ERR_LIB_PEM && ERR_GET_REASON(err) == PEM_R_NO_START_LINE) return std::nullopt;
	return std::unexpected("invalid PEM data");
}

std::string bio_contents(BIO *bio)
{
	char *data = nullptr;
	long size = BIO_get_mem_data(bio, &data);
	return size > 0 ? std::string(data, static_cast<std::size_t>(size)) : std::string();
}

bool encrypted_key(const PemBlock &block)
{
	std::string_view headers = block.headers ? block.headers.get() : "";
	auto proc = headers.find("Proc-Type:");
	return std::string_view(block.name.get()) == "ENCRYPTED PRIVATE KEY" ||
	       (proc != std::string_view::npos && headers.substr(proc, headers.find('\n', proc) - proc).find("ENCRYPTED") != std::string_view::npos);
}

struct OidLess {
	bool operator()(const ASN1_OBJECT *a, const ASN1_OBJECT *b) const { return OBJ_cmp(a, b) < 0; }
};

template <typename T, const ASN1_ITEM *(*Item)()>
auto decode_extension(X509_EXTENSION *extension)
{
	const auto release = [](T *value) { ASN1_item_free(reinterpret_cast<ASN1_VALUE *>(value), Item()); };
	std::unique_ptr<T, decltype(release)> decoded(nullptr, release);
	const ASN1_OCTET_STRING *encoded = X509_EXTENSION_get_data(extension);
	const int size = ASN1_STRING_length(encoded);
	if (size <= 0) return decoded;
	const unsigned char *start = ASN1_STRING_get0_data(encoded), *next = start;
	decoded.reset(reinterpret_cast<T *>(ASN1_item_d2i(nullptr, &next, size, Item())));
	if (next != start + size) decoded.reset();
	return decoded;
}

bool valid_certificate_policies(X509_EXTENSION *extension)
{
	auto policies = decode_extension<CERTIFICATEPOLICIES, CERTIFICATEPOLICIES_it>(extension);
	if (!policies) return false;
	std::set<const ASN1_OBJECT *, OidLess> seen;
	for (int i = 0; i < sk_POLICYINFO_num(policies.get()); ++i)
		if (!seen.insert(sk_POLICYINFO_value(policies.get(), i)->policyid).second) return false;
	return true;
}

bool fits_signed_policy_skip_count(const ASN1_INTEGER *value)
{
	std::int64_t count;
	return ASN1_INTEGER_get_int64(&count, value) == 1;
}

bool valid_extensions(X509 *cert)
{
	std::set<const ASN1_OBJECT *, OidLess> seen;
	for (int i = 0, count = X509_get_ext_count(cert); i < count; ++i) {
		X509_EXTENSION *extension = X509_get_ext(cert, i);
		const ASN1_OBJECT *oid = X509_EXTENSION_get_object(extension);
		if (!seen.insert(oid).second) return false;
		const bool critical = X509_EXTENSION_get_critical(extension);
		switch (OBJ_obj2nid(oid)) {
		case NID_subject_key_identifier:
			if (critical || !decode_extension<ASN1_OCTET_STRING, ASN1_OCTET_STRING_it>(extension)) return false;
			break;
		case NID_authority_key_identifier:
			if (critical || !decode_extension<AUTHORITY_KEYID, AUTHORITY_KEYID_it>(extension)) return false;
			break;
		case NID_info_access:
			if (critical || !decode_extension<AUTHORITY_INFO_ACCESS, AUTHORITY_INFO_ACCESS_it>(extension)) return false;
			break;
		case NID_certificate_policies:
			if (!valid_certificate_policies(extension)) return false;
			break;
		case NID_policy_mappings:
			if (!decode_extension<POLICY_MAPPINGS, POLICY_MAPPINGS_it>(extension)) return false;
			break;
		case NID_policy_constraints: {
			auto constraints = decode_extension<POLICY_CONSTRAINTS, POLICY_CONSTRAINTS_it>(extension);
			if (!constraints ||
			    (constraints->requireExplicitPolicy && !fits_signed_policy_skip_count(constraints->requireExplicitPolicy)) ||
			    (constraints->inhibitPolicyMapping && !fits_signed_policy_skip_count(constraints->inhibitPolicyMapping)))
				return false;
			break;
		}
		case NID_inhibit_any_policy: {
			auto count = decode_extension<ASN1_INTEGER, ASN1_INTEGER_it>(extension);
			if (!count || !fits_signed_policy_skip_count(count.get())) return false;
			break;
		}
		}
	}
	return !(X509_get_extension_flags(cert) & EXFLAG_INVALID);
}

std::string key_type(EVP_PKEY *key)
{
	switch (EVP_PKEY_get_base_id(key)) {
	case EVP_PKEY_RSA: return std::format("RSA {}", EVP_PKEY_get_bits(key));
	case EVP_PKEY_ED25519: return "Ed25519";
	case EVP_PKEY_EC: {
		char group[80];
		if (EVP_PKEY_get_group_name(key, group, sizeof group, nullptr) != 1) return {};
		switch (OBJ_txt2nid(group)) {
		case NID_secp224r1: return "ECDSA P-224";
		case NID_X9_62_prime256v1: return "ECDSA P-256";
		case NID_secp384r1: return "ECDSA P-384";
		case NID_secp521r1: return "ECDSA P-521";
		default: return {};
		}
	}
	default: return {};
	}
}

bool named_ec_parameters(EVP_PKEY *key)
{
	if (!key) return false;
	if (EVP_PKEY_get_base_id(key) != EVP_PKEY_EC) return true;
	int explicit_parameters = 0;
	return EVP_PKEY_get_int_param(key, OSSL_PKEY_PARAM_EC_DECODED_FROM_EXPLICIT_PARAMS, &explicit_parameters) == 1 &&
	       explicit_parameters == 0;
}

struct ClearBn {
	void operator()(BIGNUM *n) const { BN_clear_free(n); }
};

// Match the old RSA consistency checks without repeating primality tests on
// every load, including TLS status and ACME comparisons.
bool rsa_consistent(EVP_PKEY *key)
{
	constexpr std::array names{OSSL_PKEY_PARAM_RSA_N, OSSL_PKEY_PARAM_RSA_E, OSSL_PKEY_PARAM_RSA_D,
	                           OSSL_PKEY_PARAM_RSA_FACTOR1, OSSL_PKEY_PARAM_RSA_FACTOR2,
	                           OSSL_PKEY_PARAM_RSA_EXPONENT1, OSSL_PKEY_PARAM_RSA_EXPONENT2,
	                           OSSL_PKEY_PARAM_RSA_COEFFICIENT1};
	std::array<std::unique_ptr<BIGNUM, ClearBn>, names.size()> values;
	for (std::size_t i = 0; i < names.size(); ++i) {
		BIGNUM *raw = nullptr;
		int ok = EVP_PKEY_get_bn_param(key, names[i], &raw);
		values[i].reset(raw);
		if (ok != 1 || !raw || BN_is_negative(raw)) return false;
	}
	const auto &[n, e, d, p, q, dp, dq, qinv] = values;
	int half = BN_num_bits(n.get()) / 2;
	if (!BN_is_odd(e.get()) || BN_is_one(e.get()) || BN_num_bits(e.get()) > 31 ||
	    !BN_is_odd(p.get()) || BN_is_one(p.get()) || !BN_is_odd(q.get()) || BN_is_one(q.get()) ||
	    BN_num_bits(d.get()) <= half || BN_cmp(d.get(), n.get()) >= 0 || BN_cmp(qinv.get(), p.get()) >= 0)
		return false;

	std::unique_ptr<BN_CTX, decltype(&BN_CTX_free)> ctx(BN_CTX_new(), BN_CTX_free);
	if (!ctx) return false;
	BN_CTX_start(ctx.get());
	BIGNUM *tmp = BN_CTX_get(ctx.get()), *mod = BN_CTX_get(ctx.get());
	if (!mod) return false;
	auto exponent_matches = [&](const BIGNUM *factor, const BIGNUM *crt) {
		return BN_copy(mod, factor) && BN_sub_word(mod, 1) == 1 &&
		       BN_nnmod(tmp, d.get(), mod, ctx.get()) == 1 && BN_cmp(tmp, crt) == 0 &&
		       BN_mod_mul(tmp, e.get(), crt, mod, ctx.get()) == 1 && BN_is_one(tmp);
	};
	return BN_sub(tmp, p.get(), q.get()) == 1 && !BN_is_zero(tmp) && BN_num_bits(tmp) > half - 100 &&
	       BN_mul(tmp, p.get(), q.get(), ctx.get()) == 1 && BN_cmp(tmp, n.get()) == 0 &&
	       exponent_matches(p.get(), dp.get()) && exponent_matches(q.get(), dq.get()) &&
	       BN_mod_mul(tmp, q.get(), qinv.get(), p.get(), ctx.get()) == 1 && BN_is_one(tmp);
}

std::string check_key(X509 *cert, EVP_PKEY *key, const std::string &type)
{
	if (type.empty()) return "unsupported TLS private key type";
	if (!named_ec_parameters(key) || !named_ec_parameters(X509_get0_pubkey(cert)))
		return "the TLS certificate and key must use named EC parameters";
	if (X509_check_private_key(cert, key) != 1) {
		ERR_clear_error();
		return "private key does not match the certificate";
	}
	if (EVP_PKEY_get_base_id(key) == EVP_PKEY_RSA) {
		if (EVP_PKEY_get_bits(key) > OPENSSL_RSA_MAX_MODULUS_BITS) return "RSA private key is too large";
		BIGNUM *factor = nullptr;
		int multi_prime = EVP_PKEY_get_bn_param(key, OSSL_PKEY_PARAM_RSA_FACTOR3, &factor);
		BN_clear_free(factor);
		if (multi_prime == 1) return "multi-prime RSA keys are not supported";
		if (rsa_consistent(key)) return {};
		ERR_clear_error();
		return "invalid TLS private key";
	}
	std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> ctx(EVP_PKEY_CTX_new_from_pkey(nullptr, key, nullptr), EVP_PKEY_CTX_free);
	if (ctx && EVP_PKEY_pairwise_check(ctx.get()) == 1) return {};
	ERR_clear_error();
	return "invalid TLS private key";
}

std::string common_name(X509_NAME *name)
{
	int index = -1, next;
	while ((next = X509_NAME_get_index_by_NID(name, NID_commonName, index)) >= 0) index = next;
	if (index < 0) return {};
	unsigned char *utf8 = nullptr;
	int size = ASN1_STRING_to_UTF8(&utf8, X509_NAME_ENTRY_get_data(X509_NAME_get_entry(name, index)));
	std::unique_ptr<unsigned char, OpenSslFree> owned(utf8);
	return size > 0 ? std::string(reinterpret_cast<char *>(utf8), static_cast<std::size_t>(size)) : std::string();
}

std::string display_name(X509_NAME *name, const std::string &cn)
{
	if (!cn.empty()) return cn;
	Bio bio(BIO_new(BIO_s_mem()), BIO_free);
	if (!bio || X509_NAME_print_ex(bio.get(), name, 0, XN_FLAG_RFC2253 & ~ASN1_STRFLGS_ESC_MSB) < 0) return {};
	return bio_contents(bio.get());
}

bool subject_alt_names(X509 *cert, Certificate &out)
{
	int critical = -1;
	std::unique_ptr<GENERAL_NAMES, decltype(&GENERAL_NAMES_free)> names(
	    static_cast<GENERAL_NAMES *>(X509_get_ext_d2i(cert, NID_subject_alt_name, &critical, nullptr)), GENERAL_NAMES_free);
	if (!names) return critical == -1;
	for (int i = 0; i < sk_GENERAL_NAME_num(names.get()); ++i) {
		const GENERAL_NAME *name = sk_GENERAL_NAME_value(names.get(), i);
		if (name->type == GEN_DNS) {
			const auto *dns = name->d.dNSName;
			std::string_view host(reinterpret_cast<const char *>(ASN1_STRING_get0_data(dns)), ASN1_STRING_length(dns));
			for (unsigned char c : host)
				if (c > 0x7f) return false;
			out.dns_names.emplace_back(host);
		} else if (name->type == GEN_IPADD) {
			const auto *ip = name->d.iPAddress;
			int size = ASN1_STRING_length(ip);
			char text[INET6_ADDRSTRLEN];
			if ((size != 4 && size != 16) || !inet_ntop(size == 4 ? AF_INET : AF_INET6, ASN1_STRING_get0_data(ip), text, sizeof text))
				return false;
			out.ip_addresses.emplace_back(text);
		}
	}
	return true;
}

bool certificate_info(X509 *cert, Certificate &out)
{
	std::tm before{}, after{};
	if (ASN1_TIME_to_tm(X509_get0_notBefore(cert), &before) != 1 || ASN1_TIME_to_tm(X509_get0_notAfter(cert), &after) != 1)
		return false;
	out.not_before = timegm(&before);
	out.not_after = timegm(&after);
	X509_NAME *subject = X509_get_subject_name(cert), *issuer = X509_get_issuer_name(cert);
	out.subject_cn = common_name(subject);
	out.subject = display_name(subject, out.subject_cn);
	out.issuer = display_name(issuer, common_name(issuer));
	out.self_signed = X509_NAME_cmp(subject, issuer) == 0 && X509_verify(cert, X509_get0_pubkey(cert)) == 1;
	ERR_clear_error();
	return subject_alt_names(cert, out);
}

std::string fingerprint(X509 *cert)
{
	unsigned char hash[EVP_MAX_MD_SIZE];
	unsigned len = 0;
	if (X509_digest(cert, EVP_sha256(), hash, &len) != 1) return {};
	std::string out;
	constexpr char hex[] = "0123456789ABCDEF";
	for (unsigned i = 0; i < len; ++i) {
		if (i) out += ':';
		out += hex[hash[i] >> 4];
		out += hex[hash[i] & 15];
	}
	return out;
}

std::tm utc(std::int64_t seconds)
{
	time_t t = seconds;
	std::tm tm{};
	gmtime_r(&t, &tm);
	return tm;
}

std::string format_date(const std::tm &tm)
{
	return std::format("{:04}-{:02}-{:02}", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}

std::string format_rfc3339(std::int64_t seconds)
{
	auto tm = utc(seconds);
	return std::format("{}T{:02}:{:02}:{:02}Z", format_date(tm), tm.tm_hour, tm.tm_min, tm.tm_sec);
}

} // namespace

Instant now()
{
	timespec ts{};
	clock_gettime(CLOCK_REALTIME, &ts);
	return {ts.tv_sec, ts.tv_nsec};
}

std::optional<std::string> read_file(const std::string &path, std::string &error)
{
	std::string data;
	const char *op = nullptr;
	if (int e = fs::read_file(path, data, &op)) {
		error = path_error(op, path, e);
		return std::nullopt;
	}
	return data;
}

std::string format_date(std::int64_t seconds) { return format_date(utc(seconds)); }

std::expected<Parsed, std::string> parse_certificate_pair(std::string_view cert_pem, std::string_view key_pem)
{
	Parsed out;
	std::string normalized_cert, normalized_key;
	Bio cert_in = input_bio(normalize_pem(cert_pem, normalized_cert)), key_in = input_bio(normalize_pem(key_pem, normalized_key));
	Bio cert_out(BIO_new(BIO_s_mem()), BIO_free), key_out(BIO_new(BIO_s_mem()), BIO_free);
	if (!cert_in || !key_in || !cert_out || !key_out) return std::unexpected("cannot read the TLS certificate or key");
	Cert leaf(nullptr, X509_free);
	for (;;) {
		auto block = read_pem(cert_in.get());
		if (!block) return std::unexpected(block.error());
		if (!*block) break;
		const auto &pem = **block;
		if (std::string_view(pem.name.get()) != "CERTIFICATE") continue;
		if (++out.pair.chain_length > 8) return std::unexpected("more than 8 certificates in the upload");
		const unsigned char *der = pem.bytes.get();
		Cert cert(d2i_X509(nullptr, &der, pem.size), X509_free);
		if (!cert || der != pem.bytes.get() + pem.size) return std::unexpected("invalid X.509 certificate");
		const long version = X509_get_version(cert.get());
		if (version < X509_VERSION_1 || version > X509_VERSION_3) return std::unexpected("invalid X.509 certificate version");
		if (ASN1_STRING_type(X509_get0_serialNumber(cert.get())) == V_ASN1_NEG_INTEGER)
			return std::unexpected("negative X.509 certificate serial number");
		const X509_ALGOR *signature_algorithm = nullptr;
		X509_get0_signature(nullptr, &signature_algorithm, cert.get());
		if (X509_ALGOR_cmp(signature_algorithm, X509_get0_tbs_sigalg(cert.get())) != 0)
			return std::unexpected("certificate signature algorithms do not match");
		if (!valid_extensions(cert.get())) return std::unexpected("invalid X.509 certificate extensions");
		if (PEM_write_bio_X509(cert_out.get(), cert.get()) != 1) return std::unexpected("cannot encode the TLS certificate");
		if (!leaf) {
			out.pair.leaf.der.assign(reinterpret_cast<const char *>(pem.bytes.get()), static_cast<std::size_t>(pem.size));
			leaf = std::move(cert);
		}
	}
	if (!leaf) return std::unexpected("no certificate found: upload a PEM file with a CERTIFICATE block");

	Key key(nullptr, EVP_PKEY_free);
	for (;;) {
		auto block = read_pem(key_in.get());
		if (!block) return std::unexpected(block.error());
		if (!*block) return std::unexpected("no private key found: upload a PEM file with a PRIVATE KEY block");
		const auto &pem = **block;
		if (encrypted_key(pem)) return std::unexpected("the private key is password-protected: upload an unencrypted key");
		std::string_view name = pem.name.get();
		if (name != "PRIVATE KEY" && !name.ends_with(" PRIVATE KEY")) continue;
		const unsigned char *der = pem.bytes.get();
		key.reset(d2i_AutoPrivateKey(nullptr, &der, pem.size));
		if (!key || der != pem.bytes.get() + pem.size) return std::unexpected("failed to parse private key");
		break;
	}
	out.pair.leaf.key_type = key_type(key.get());
	if (auto error = check_key(leaf.get(), key.get(), out.pair.leaf.key_type); !error.empty()) return std::unexpected(error);
	if (!certificate_info(leaf.get(), out.pair.leaf)) return std::unexpected("invalid X.509 certificate metadata");
	out.pair.fingerprint = fingerprint(leaf.get());
	if (out.pair.fingerprint.empty()) return std::unexpected("cannot calculate the certificate fingerprint");
	if (PEM_write_bio_PKCS8PrivateKey(key_out.get(), key.get(), nullptr, nullptr, 0, nullptr, nullptr) != 1)
		return std::unexpected("cannot encode the private key");
	out.cert_out = bio_contents(cert_out.get());
	out.key_out = bio_contents(key_out.get());
	return out;
}

std::expected<Parsed, std::string> load_certificate_pair(const std::string &crt, const std::string &key)
{
	std::string error;
	auto c = read_file(crt, error);
	if (!c) return std::unexpected("read certificate: " + error);
	auto k = read_file(key, error);
	if (!k) return std::unexpected("read private key: " + error);
	return parse_certificate_pair(*c, *k);
}

std::string describe(const Pair &pair, Instant at)
{
	const auto &leaf = pair.leaf;
	auto array = [](const std::vector<std::string> &values) {
		std::string out = "[";
		for (const auto &value : values) out += (out.size() == 1 ? "" : ",") + gojson::quote(value);
		return out + "]";
	};
	bool expired = at.sec > leaf.not_after || (at.sec == leaf.not_after && at.nsec > 0);
	return "{\"subject\":" + gojson::quote(leaf.subject) + ",\"issuer\":" + gojson::quote(leaf.issuer) + ",\"dnsNames\":" +
	       array(leaf.dns_names) + ",\"ipAddresses\":" + array(leaf.ip_addresses) + ",\"notBefore\":\"" + format_rfc3339(leaf.not_before) +
	       "\",\"notAfter\":\"" + format_rfc3339(leaf.not_after) + "\",\"expired\":" + (expired ? "true" : "false") +
	       ",\"fingerprint\":\"" + pair.fingerprint + "\",\"keyType\":" + gojson::quote(leaf.key_type) +
	       ",\"selfSigned\":" + (leaf.self_signed ? "true" : "false") + ",\"chain\":" + std::to_string(pair.chain_length) + "}";
}

std::string generate_certificate_files(const std::string &crt, const std::string &key, Instant at)
{
	// P-256 keeps key generation and the full handshake cheap on the C906.
	Key pkey(EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "P-256"), EVP_PKEY_free);
	if (!pkey) return "failed to generate ECDSA private key";
	Cert cert(X509_new(), X509_free);
	std::unique_ptr<BIGNUM, decltype(&BN_free)> serial(BN_new(), BN_free);
	if (!serial || BN_rand(serial.get(), 128, BN_RAND_TOP_ANY, BN_RAND_BOTTOM_ANY) != 1) return "failed to generate serial number";
	std::unique_ptr<ASN1_INTEGER, decltype(&ASN1_INTEGER_free)> sn(BN_to_ASN1_INTEGER(serial.get(), nullptr), ASN1_INTEGER_free);
	std::unique_ptr<X509_NAME, decltype(&X509_NAME_free)> name(X509_NAME_new(), X509_NAME_free);
	time_t not_before = at.sec, not_after = at.sec + 315360000;
	if (!cert || !sn || !name ||
	    X509_NAME_add_entry_by_NID(name.get(), NID_commonName, V_ASN1_PRINTABLESTRING,
	                              reinterpret_cast<const unsigned char *>("localhost"), -1, -1, 0) != 1 ||
	    X509_set_version(cert.get(), X509_VERSION_3) != 1 || X509_set_serialNumber(cert.get(), sn.get()) != 1 ||
	    X509_set_subject_name(cert.get(), name.get()) != 1 || X509_set_issuer_name(cert.get(), name.get()) != 1 ||
	    !X509_time_adj_ex(X509_getm_notBefore(cert.get()), 0, 0, &not_before) ||
	    !X509_time_adj_ex(X509_getm_notAfter(cert.get()), 0, 0, &not_after) || X509_set_pubkey(cert.get(), pkey.get()) != 1)
		return "failed to create certificate";

	X509V3_CTX ctx;
	X509V3_set_ctx_nodb(&ctx);
	X509V3_set_ctx(&ctx, cert.get(), cert.get(), nullptr, nullptr, 0);
	const std::pair<int, const char *> extensions[] = {{NID_key_usage, "critical,digitalSignature"},
	                                                   {NID_ext_key_usage, "serverAuth"},
	                                                   {NID_basic_constraints, "critical,CA:FALSE"},
	                                                   {NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1,IP:::1"}};
	for (const auto &[nid, value] : extensions) {
		std::unique_ptr<X509_EXTENSION, decltype(&X509_EXTENSION_free)> ext(X509V3_EXT_conf_nid(nullptr, &ctx, nid, value), X509_EXTENSION_free);
		if (!ext || X509_add_ext(cert.get(), ext.get(), -1) != 1) return "failed to create certificate";
	}
	if (X509_sign(cert.get(), pkey.get(), EVP_sha256()) <= 0) return "failed to create certificate";

	Bio kb(BIO_new(BIO_s_mem()), BIO_free), cb(BIO_new(BIO_s_mem()), BIO_free);
	if (!kb || PEM_write_bio_PKCS8PrivateKey(kb.get(), pkey.get(), nullptr, nullptr, 0, nullptr, nullptr) != 1)
		return "failed to marshal private key";
	if (!cb || PEM_write_bio_X509(cb.get(), cert.get()) != 1) return "failed to marshal certificate";
	if (!config::atomic_write(key, bio_contents(kb.get()), 0600)) return "write " + key + ": " + errno_text(errno);
	if (!config::atomic_write(crt, bio_contents(cb.get()), 0644)) return "write " + crt + ": " + errno_text(errno);
	return "";
}

} // namespace nkos::system::tls
