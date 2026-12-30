#include "auth/oidc.hpp"

#include "auth/jwt.hpp"
#include "auth/store.hpp"
#include "common/base64.hpp"
#include "common/json_read.hpp"

#include <openssl/bn.h>
#include <openssl/core_names.h>
#include <openssl/ecdsa.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/param_build.h>
#include <openssl/rsa.h>

#include <memory>

namespace nkos::auth::oidc {

namespace {

// Clocks may differ by this much.
constexpr std::int64_t leeway = 120;

template <auto fn> struct Free {
	template <class T> void operator()(T *p) const { fn(p); }
};
using Key = std::unique_ptr<EVP_PKEY, Free<EVP_PKEY_free>>;
using Number = std::unique_ptr<BIGNUM, Free<BN_free>>;

struct Description {
	std::string issuer, authorization_endpoint, token_endpoint, jwks_uri;
	std::optional<std::string> userinfo_endpoint;
	std::optional<std::vector<std::string>> token_endpoint_auth_methods_supported;
};

struct Jwk {
	std::string kty;
	std::optional<std::string> kid, use, n, e, crv, x, y;
};
struct Jwks {
	std::vector<Jwk> keys;
};

struct Header {
	std::string alg;
	std::optional<std::string> kid;
};

std::string without_slash(std::string s)
{
	while (!s.empty() && s.back() == '/') s.pop_back();
	return s;
}

Number number(const std::optional<std::string> &text)
{
	auto raw = text ? base64url_decode(*text) : std::nullopt;
	if (!raw || raw->empty() || raw->size() > 2048) return nullptr;
	return Number(BN_bin2bn(reinterpret_cast<const unsigned char *>(raw->data()), static_cast<int>(raw->size()), nullptr));
}

Key build(const char *type, OSSL_PARAM_BLD *builder)
{
	std::unique_ptr<OSSL_PARAM, Free<OSSL_PARAM_free>> params(OSSL_PARAM_BLD_to_param(builder));
	std::unique_ptr<EVP_PKEY_CTX, Free<EVP_PKEY_CTX_free>> context(EVP_PKEY_CTX_new_from_name(nullptr, type, nullptr));
	EVP_PKEY *key = nullptr;
	if (!params || !context || EVP_PKEY_fromdata_init(context.get()) != 1 ||
	    EVP_PKEY_fromdata(context.get(), &key, EVP_PKEY_PUBLIC_KEY, params.get()) != 1)
		return nullptr;
	return Key(key);
}

struct Curve {
	const char *name, *group;
	std::size_t bytes;
};
constexpr Curve curves[] = {{"P-256", "prime256v1", 32}, {"P-384", "secp384r1", 48}, {"P-521", "secp521r1", 66}};

// The public key of jwk, or null when it is not one for alg ("RS256").
Key public_key(const Jwk &jwk, const std::string &alg)
{
	std::unique_ptr<OSSL_PARAM_BLD, Free<OSSL_PARAM_BLD_free>> builder(OSSL_PARAM_BLD_new());
	if (!builder || (jwk.use && *jwk.use != "sig")) return nullptr;
	if (alg[0] == 'E') {
		const Curve &curve = curves[alg == "ES256" ? 0 : alg == "ES384" ? 1 : 2];
		auto x = jwk.x ? base64url_decode(*jwk.x) : std::nullopt, y = jwk.y ? base64url_decode(*jwk.y) : std::nullopt;
		if (jwk.kty != "EC" || jwk.crv != curve.name || !x || !y || x->size() != curve.bytes || y->size() != curve.bytes) return nullptr;
		std::string point = "\x04" + *x + *y;
		OSSL_PARAM_BLD_push_utf8_string(builder.get(), OSSL_PKEY_PARAM_GROUP_NAME, curve.group, 0);
		OSSL_PARAM_BLD_push_octet_string(builder.get(), OSSL_PKEY_PARAM_PUB_KEY, point.data(), point.size());
		return build("EC", builder.get());
	}
	Number n = number(jwk.n), e = number(jwk.e);
	if (jwk.kty != "RSA" || !n || !e || BN_num_bits(n.get()) < 2048) return nullptr;
	OSSL_PARAM_BLD_push_BN(builder.get(), OSSL_PKEY_PARAM_RSA_N, n.get());
	OSSL_PARAM_BLD_push_BN(builder.get(), OSSL_PKEY_PARAM_RSA_E, e.get());
	return build("RSA", builder.get());
}

bool supported(const std::string &alg)
{
	return alg.size() == 5 && (alg.starts_with("RS") || alg.starts_with("PS") || alg.starts_with("ES")) &&
	       (alg.ends_with("256") || alg.ends_with("384") || alg.ends_with("512"));
}

bool signature_matches(EVP_PKEY *key, const std::string &alg, std::string_view signed_text, std::string signature)
{
	const EVP_MD *digest = alg.ends_with("256") ? EVP_sha256() : alg.ends_with("384") ? EVP_sha384() : EVP_sha512();
	if (alg[0] == 'E') {
		// The two numbers side by side (RFC 7518, 3.4); OpenSSL takes them as DER.
		std::size_t half = curves[alg == "ES256" ? 0 : alg == "ES384" ? 1 : 2].bytes;
		if (signature.size() != 2 * half) return false;
		const auto *raw = reinterpret_cast<const unsigned char *>(signature.data());
		std::unique_ptr<ECDSA_SIG, Free<ECDSA_SIG_free>> pair(ECDSA_SIG_new());
		Number r(BN_bin2bn(raw, static_cast<int>(half), nullptr)), s(BN_bin2bn(raw + half, static_cast<int>(half), nullptr));
		if (!pair || !r || !s || ECDSA_SIG_set0(pair.get(), r.get(), s.get()) != 1) return false;
		(void)r.release();
		(void)s.release();
		unsigned char *der = nullptr;
		int size = i2d_ECDSA_SIG(pair.get(), &der);
		if (size <= 0) return false;
		signature.assign(reinterpret_cast<char *>(der), static_cast<std::size_t>(size));
		OPENSSL_free(der);
	}
	std::unique_ptr<EVP_MD_CTX, Free<EVP_MD_CTX_free>> context(EVP_MD_CTX_new());
	EVP_PKEY_CTX *options = nullptr;
	if (!context || EVP_DigestVerifyInit(context.get(), &options, digest, nullptr, key) != 1) return false;
	if (alg[0] == 'P' && (EVP_PKEY_CTX_set_rsa_padding(options, RSA_PKCS1_PSS_PADDING) != 1 ||
	                      EVP_PKEY_CTX_set_rsa_pss_saltlen(options, RSA_PSS_SALTLEN_DIGEST) != 1))
		return false;
	return EVP_DigestVerify(context.get(), reinterpret_cast<const unsigned char *>(signature.data()), signature.size(),
	                        reinterpret_cast<const unsigned char *>(signed_text.data()), signed_text.size()) == 1;
}

const glz::generic *member(const glz::generic &value, std::string_view name)
{
	auto *object = value.get_if<glz::generic::object_t>();
	if (!object) return nullptr;
	auto it = object->find(name);
	return it == object->end() ? nullptr : &it->second;
}

const glz::generic *find(const Claims &claims, std::string_view name)
{
	if (auto *direct = member(claims, name)) return direct;
	const glz::generic *at = &claims;
	while (at && !name.empty()) {
		auto dot = name.find('.');
		at = member(*at, name.substr(0, dot));
		name = dot == std::string_view::npos ? std::string_view{} : name.substr(dot + 1);
	}
	return at == &claims ? nullptr : at;
}

bool secure(const std::string &url, bool https) { return url.starts_with("https://") || (!https && url.starts_with("http://")); }

} // namespace

std::string form_encode(std::string_view s)
{
	static constexpr char digits[] = "0123456789ABCDEF";
	std::string out;
	for (unsigned char c : s) {
		if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '.' || c == '_' || c == '~') {
			out += static_cast<char>(c);
		} else {
			out += '%';
			out += digits[c >> 4];
			out += digits[c & 15];
		}
	}
	return out;
}

std::string discovery_url(const std::string &issuer) { return without_slash(issuer) + "/.well-known/openid-configuration"; }

std::optional<Provider> parse_provider(std::string_view json, const std::string &issuer, std::string &error)
{
	Description d;
	if (!json::read_bounded(d, json) || d.issuer.empty() || d.authorization_endpoint.empty() || d.token_endpoint.empty() || d.jwks_uri.empty())
		return error = "the address does not answer with a description of an OpenID Connect provider", std::nullopt;
	// The final slash is what people leave out; the description's own form is what its tokens name.
	if (without_slash(d.issuer) != without_slash(issuer))
		return error = "the provider calls itself " + d.issuer.substr(0, 300) + ", not " + issuer, std::nullopt;
	const bool https = issuer.starts_with("https://");
	std::string userinfo = d.userinfo_endpoint.value_or("");
	for (const auto &url : {d.authorization_endpoint, d.token_endpoint, d.jwks_uri})
		if (!secure(url, https)) return error = "the provider names an address without HTTPS", std::nullopt;
	if (!secure(userinfo, https)) userinfo.clear();
	Provider p{d.issuer, d.authorization_endpoint, d.token_endpoint, d.jwks_uri, userinfo, false};
	if (d.token_endpoint_auth_methods_supported) {
		bool basic = false, post = false;
		for (const auto &method : *d.token_endpoint_auth_methods_supported) {
			basic = basic || method == "client_secret_basic";
			post = post || method == "client_secret_post";
		}
		p.secret_in_body = post && !basic;
	}
	return p;
}

std::string authorize_url(const Provider &provider, const Settings &settings, const Attempt &attempt)
{
	unsigned char hash[EVP_MAX_MD_SIZE];
	unsigned size = 0;
	EVP_Digest(attempt.verifier.data(), attempt.verifier.size(), hash, &size, EVP_sha256(), nullptr);
	std::string url = provider.authorize + (provider.authorize.find('?') == std::string::npos ? "?" : "&");
	url += "response_type=code&client_id=" + form_encode(settings.clientId) + "&redirect_uri=" + form_encode(attempt.redirect_uri) +
	       "&scope=" + form_encode(settings.scopes) + "&state=" + form_encode(attempt.state) + "&nonce=" + form_encode(attempt.nonce) +
	       "&code_challenge=" + base64url(hash, size) + "&code_challenge_method=S256";
	if (attempt.ask == Attempt::Ask::sign_in) url += "&prompt=login&max_age=0";
	if (attempt.ask == Attempt::Ask::account) url += "&prompt=select_account";
	return url;
}

TokenRequest token_request(const Provider &provider, const Settings &settings, const Attempt &attempt, const std::string &code)
{
	TokenRequest out;
	out.headers = {{"Content-Type", "application/x-www-form-urlencoded"}, {"Accept", "application/json"}};
	out.body = "grant_type=authorization_code&code=" + form_encode(code) + "&redirect_uri=" + form_encode(attempt.redirect_uri) +
	           "&code_verifier=" + form_encode(attempt.verifier);
	if (settings.clientSecret.empty() || provider.secret_in_body) {
		out.body += "&client_id=" + form_encode(settings.clientId);
		if (!settings.clientSecret.empty()) out.body += "&client_secret=" + form_encode(settings.clientSecret);
	} else {
		out.headers.emplace_back("Authorization",
		                         "Basic " + base64::encode(form_encode(settings.clientId) + ":" + form_encode(settings.clientSecret)));
	}
	return out;
}

std::optional<Claims> verify_id_token(std::string_view token, std::string_view keys_json, const Provider &provider, const Settings &settings,
                                      const std::string &nonce, std::int64_t now, TokenProblem &problem, std::string &error)
{
	problem = TokenProblem::invalid;
	auto refuse = [&](std::string why) {
		error = std::move(why);
		return std::nullopt;
	};
	auto first = token.find('.'), second = first == std::string_view::npos ? first : token.find('.', first + 1);
	if (second == std::string_view::npos || token.find('.', second + 1) != std::string_view::npos) return refuse("the ID token is not a signed token");
	auto header_text = base64url_decode(token.substr(0, first)), payload = base64url_decode(token.substr(first + 1, second - first - 1)),
	     signature = base64url_decode(token.substr(second + 1));
	Header header;
	if (!header_text || !payload || !signature || !json::read_bounded(header, *header_text)) return refuse("the ID token cannot be read");
	if (!supported(header.alg)) return refuse("the ID token is signed in a way that is not supported: " + header.alg.substr(0, 20));

	Jwks keys;
	if (!json::read_bounded(keys, keys_json)) return refuse("the provider's keys cannot be read");
	bool known = false, valid = false;
	for (const auto &jwk : keys.keys) {
		if (header.kid && jwk.kid && *jwk.kid != *header.kid) continue;
		Key key = public_key(jwk, header.alg);
		if (!key) continue;
		known = true;
		if (signature_matches(key.get(), header.alg, token.substr(0, second), *signature)) {
			valid = true;
			break;
		}
	}
	ERR_clear_error();
	if (!known) return problem = TokenProblem::unknown_key, refuse("the ID token is signed with a key the provider does not list");
	if (!valid) return refuse("the ID token's signature does not match");

	Claims claims;
	if (!json::read_bounded(claims, *payload)) return refuse("the ID token cannot be read");
	auto text = [&](const char *name) {
		auto *value = member(claims, name);
		auto *s = value ? value->get_if<std::string>() : nullptr;
		return s ? *s : std::string();
	};
	if (text("iss") != provider.issuer) return refuse("the ID token is from another issuer");
	bool for_us = false;
	auto audience = claim(claims, "aud");
	for (const auto &a : audience) for_us = for_us || a == settings.clientId;
	if (!for_us || (audience.size() > 1 && text("azp") != settings.clientId)) return refuse("the ID token is for another client");
	if (text("sub").empty()) return refuse("the ID token names nobody");
	if (text("nonce") != nonce) return refuse("the ID token is for another sign-in");
	auto expires = number_claim(claims, "exp"), issued = number_claim(claims, "iat");
	if (!expires || !issued) return refuse("the ID token has no times");
	if (*expires + leeway <= now || *issued - leeway > now) {
		problem = TokenProblem::clock;
		return refuse("the ID token is not valid at the device's time");
	}
	return claims;
}

std::vector<std::string> claim(const Claims &claims, const std::string &name)
{
	std::vector<std::string> out;
	const glz::generic *value = find(claims, name);
	if (!value) return out;
	if (auto *s = value->get_if<std::string>()) out.push_back(*s);
	if (auto *list = value->get_if<glz::generic::array_t>())
		for (const auto &item : *list)
			if (auto *s = item.get_if<std::string>()) out.push_back(*s);
	return out;
}

std::optional<std::int64_t> number_claim(const Claims &claims, const std::string &name)
{
	const glz::generic *value = member(claims, name);
	auto *n = value ? value->get_if<double>() : nullptr;
	if (!n || !(*n >= 0 && *n < 1e15)) return std::nullopt;
	return static_cast<std::int64_t>(*n);
}

std::optional<std::string> account_name(std::string_view claim)
{
	claim = claim.substr(0, claim.find('@'));
	std::string out;
	for (std::size_t i = 0; i < claim.size(); i++) {
		unsigned char c = static_cast<unsigned char>(claim[i]);
		if (c >= 'A' && c <= 'Z') out += static_cast<char>(c + 32);
		else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_') out += static_cast<char>(c);
		else if (c < 0x80 || c >= 0xc0) out += '_';  // one for a character, however many bytes it has
	}
	if (validate_username(out)) return std::nullopt;
	return out;
}

} // namespace nkos::auth::oidc
