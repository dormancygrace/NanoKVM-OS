#include "auth/jwt.hpp"

#include "config/config.hpp"

#include <glaze/glaze.hpp>
#include <openssl/crypto.h>
#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/params.h>
#include <openssl/rand.h>

#include <array>
#include <cmath>
#include <ctime>
#include <memory>
#include <stdexcept>

namespace nkos::auth {

namespace {

struct Header {
	std::string alg;
	std::optional<std::string> typ;
};

struct Claims {
	std::optional<std::string> username;
	std::optional<std::uint64_t> tokenVersion;
	std::optional<std::string> sub;
	std::optional<double> exp;
	std::optional<double> nbf;
	std::optional<double> iat;
	std::optional<std::string> jti;
	std::optional<std::uint64_t> generation;
};

constexpr glz::opts read_opts{.error_on_unknown_keys = false};

constexpr char url_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
constexpr auto url_values = [] {
	std::array<unsigned char, 256> table;
	table.fill(0xff);
	for (unsigned i = 0; i < 64; ++i) table[static_cast<unsigned char>(url_alphabet[i])] = static_cast<unsigned char>(i);
	return table;
}();

std::optional<std::string> hmac(std::string_view data)
{
	// The configured key is fixed at startup. Each thread owns its mutable MAC state.
	thread_local std::unique_ptr<EVP_MAC_CTX, decltype(&EVP_MAC_CTX_free)> ctx{nullptr, EVP_MAC_CTX_free};
	if (!ctx) {
		std::unique_ptr<EVP_MAC, decltype(&EVP_MAC_free)> mac{EVP_MAC_fetch(nullptr, "HMAC", nullptr), EVP_MAC_free};
		if (!mac) return std::nullopt;
		ctx.reset(EVP_MAC_CTX_new(mac.get()));
		const auto &key = config::get().jwt.secret_key;
		char digest[] = "SHA256";
		OSSL_PARAM params[] = {OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, digest, 0),
		                       OSSL_PARAM_construct_end()};
		if (!ctx || EVP_MAC_init(ctx.get(), reinterpret_cast<const unsigned char *>(key.data()), key.size(), params) != 1) {
			ctx.reset();
			return std::nullopt;
		}
	} else if (EVP_MAC_init(ctx.get(), nullptr, 0, nullptr) != 1) {
		ctx.reset();
		return std::nullopt;
	}
	unsigned char out[32];
	size_t len = 0;
	if (EVP_MAC_update(ctx.get(), reinterpret_cast<const unsigned char *>(data.data()), data.size()) != 1 ||
	    EVP_MAC_final(ctx.get(), out, &len, sizeof out) != 1 || len != sizeof out) {
		ctx.reset();
		return std::nullopt;
	}
	return base64url(out, len);
}

std::string json_string(std::string_view s)
{
	std::string out;
	(void)glz::write_json(std::string(s), out);
	return out;
}

} // namespace

std::string base64url(const unsigned char *data, size_t len)
{
	std::string out;
	const size_t rest = len % 3;
	const size_t tail = rest ? rest + 1 : 0;
	if (len / 3 > (out.max_size() - tail) / 4) throw std::length_error("base64url input too large");
	out.resize_and_overwrite(len / 3 * 4 + tail, [&](char *dest, size_t size) {
		char *p = dest;
		size_t i = 0;
		for (; len - i >= 3; i += 3) {
			const unsigned x = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
			*p++ = url_alphabet[x >> 18];
			*p++ = url_alphabet[(x >> 12) & 63];
			*p++ = url_alphabet[(x >> 6) & 63];
			*p++ = url_alphabet[x & 63];
		}
		if (rest) {
			const unsigned x = (data[i] << 8) | (rest == 2 ? data[i + 1] : 0);
			*p++ = url_alphabet[x >> 10];
			*p++ = url_alphabet[(x >> 4) & 63];
			if (rest == 2) *p = url_alphabet[(x << 2) & 63];
		}
		return size;
	});
	return out;
}

std::optional<std::string> base64url_decode(std::string_view s)
{
	const size_t rest = s.size() % 4;
	if (rest == 1) return std::nullopt;
	const auto *in = reinterpret_cast<const unsigned char *>(s.data());
	std::string out;
	bool valid = false;
	out.resize_and_overwrite(s.size() / 4 * 3 + (rest ? rest - 1 : 0), [&](char *dest, size_t size) -> size_t {
		char *p = dest;
		size_t i = 0;
		for (; s.size() - i >= 4; i += 4) {
			unsigned a = url_values[in[i]], b = url_values[in[i + 1]], c = url_values[in[i + 2]], d = url_values[in[i + 3]];
			if ((a | b | c | d) >= 64) return 0;
			*p++ = static_cast<char>((a << 2) | (b >> 4));
			*p++ = static_cast<char>((b << 4) | (c >> 2));
			*p++ = static_cast<char>((c << 6) | d);
		}
		if (rest) {
			unsigned a = url_values[in[i]], b = url_values[in[i + 1]], c = rest == 3 ? url_values[in[i + 2]] : 0;
			// An unpadded final group must leave zero unused bits.
			if ((a | b | c) >= 64 || (rest == 2 ? (b & 15) : (c & 3))) return 0;
			*p++ = static_cast<char>((a << 2) | (b >> 4));
			if (rest == 3) *p = static_cast<char>((b << 4) | (c >> 2));
		}
		valid = true;
		return size;
	});
	if (!valid) return std::nullopt;
	return out;
}

std::optional<std::string> generate(const std::string &username, std::uint64_t token_version, std::uint64_t generation)
{
	const auto &conf = config::get();
	std::int64_t now = std::time(nullptr);
	unsigned char raw[16];
	std::string jti;
	if (RAND_bytes(raw, sizeof raw) == 1) {
		static const char hex[] = "0123456789abcdef";
		for (unsigned char b : raw) {
			jti += hex[b >> 4];
			jti += hex[b & 15];
		}
	}
	// The field order of the Go token: username, tokenVersion, sub, exp, iat, jti (empty ones omitted).
	std::string payload = "{\"username\":" + json_string(username) + ",\"tokenVersion\":" + std::to_string(token_version) +
	                      ",\"sub\":" + json_string(username) +
	                      ",\"exp\":" + std::to_string(now + static_cast<std::int64_t>(conf.jwt.refresh_token_duration)) +
	                      ",\"iat\":" + std::to_string(now);
	if (!jti.empty()) payload += ",\"jti\":" + json_string(jti);
	if (generation) payload += ",\"generation\":" + std::to_string(generation);
	payload += "}";
	static const std::string header = "{\"alg\":\"HS256\",\"typ\":\"JWT\"}";
	std::string signing = base64url(reinterpret_cast<const unsigned char *>(header.data()), header.size()) + "." +
	                      base64url(reinterpret_cast<const unsigned char *>(payload.data()), payload.size());
	auto signature = hmac(signing);
	if (!signature) return std::nullopt;
	return signing + "." + *signature;
}

std::optional<Token> parse(const std::string &jwt)
{
	auto first = jwt.find('.');
	auto second = first == std::string::npos ? std::string::npos : jwt.find('.', first + 1);
	if (second == std::string::npos || jwt.find('.', second + 1) != std::string::npos) return std::nullopt;
	std::string_view signing(jwt.data(), second);
	auto expected = hmac(signing);
	std::string_view given(jwt.data() + second + 1, jwt.size() - second - 1);
	if (!expected || expected->size() != given.size() || CRYPTO_memcmp(expected->data(), given.data(), given.size()) != 0)
		return std::nullopt;

	auto header_json = base64url_decode(std::string_view(jwt.data(), first));
	auto payload_json = base64url_decode(std::string_view(jwt.data() + first + 1, second - first - 1));
	if (!header_json || !payload_json) return std::nullopt;
	Header header;
	if (glz::read<read_opts>(header, *header_json) || header.alg != "HS256") return std::nullopt;
	Claims claims;
	if (glz::read<read_opts>(claims, *payload_json)) return std::nullopt;

	double now = static_cast<double>(std::time(nullptr));
	if (!claims.exp || !std::isfinite(*claims.exp) || now >= *claims.exp) return std::nullopt;  // WithExpirationRequired
	if (claims.nbf && now < *claims.nbf) return std::nullopt;
	if (!claims.username || claims.username->empty() || !claims.sub || *claims.sub != *claims.username ||
	    !claims.tokenVersion || *claims.tokenVersion == 0)
		return std::nullopt;
	Token t;
	t.username = *claims.username;
	t.token_version = *claims.tokenVersion;
	t.id = claims.jti.value_or("");
	t.generation = claims.generation.value_or(0);
	t.issued = claims.iat ? static_cast<std::int64_t>(*claims.iat) : 0;
	t.expires = static_cast<std::int64_t>(*claims.exp);
	return t;
}

std::string session_key(const Token &token)
{
	std::string key = token.username + '\0' + std::to_string(token.token_version) + '\0';
	if (!token.id.empty()) return key + "id:" + token.id;
	// Go: IssuedAt in nanoseconds.
	return key + std::to_string(token.issued * 1000000000LL);
}

} // namespace nkos::auth
