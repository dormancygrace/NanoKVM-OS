#include "auth/api_tokens.hpp"

#include "auth/jwt.hpp"
#include "common/log.hpp"
#include "common/text.hpp"

#include <glaze/glaze.hpp>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <algorithm>
#include <fstream>
#include <iterator>

namespace nkos::auth {

namespace {

constexpr glz::opts read_opts{.error_on_unknown_keys = false};
constexpr std::size_t token_bytes = 32, token_text = 43, max_name = 64;
constexpr std::int64_t day = 86400, use_resolution = 3600;

std::string hex(const unsigned char *data, std::size_t size)
{
	static const char digits[] = "0123456789abcdef";
	std::string out;
	for (std::size_t i = 0; i < size; i++) out += digits[data[i] >> 4], out += digits[data[i] & 15];
	return out;
}

std::optional<std::string> sha256(std::string_view text)
{
	unsigned char digest[EVP_MAX_MD_SIZE];
	unsigned size = 0;
	if (EVP_Digest(text.data(), text.size(), digest, &size, EVP_sha256(), nullptr) != 1) return std::nullopt;
	return hex(digest, size);
}

int rank(const std::string &role) { return role == "admin" ? 2 : role == "user" ? 1 : 0; }

} // namespace

std::string lower_role(const std::string &a, const std::string &b)
{
	int r = std::min(rank(a), rank(b));
	return r == 2 ? "admin" : r == 1 ? "user" : "viewer";
}

std::optional<std::string> validate_api_token_name(const std::string &name)
{
	if (name.empty() || name.size() > max_name) return "a name of 1 to 64 bytes is required";
	if (std::ranges::any_of(name, [](unsigned char c) { return c < 0x20 || c == 0x7f; }) || !text::valid_utf8(name)) return "invalid name";
	return std::nullopt;
}

void ApiTokens::load()
{
	if (loaded_) return;
	loaded_ = true;
	std::ifstream in(file_.path());
	if (!in) return;
	std::vector<ApiToken> list;
	if (glz::read<read_opts>(list, std::string((std::istreambuf_iterator<char>(in)), {}))) {
		log::error("cannot read {}: no API token is accepted", file_.path());
		return;
	}
	for (auto &t : list) {
		std::string hash = t.hash;
		tokens_[hash] = std::move(t);
	}
}

std::optional<std::string> ApiTokens::text()
{
	std::string out;
	if (glz::write_json(list(), out)) return std::nullopt;
	return out;
}

bool ApiTokens::save()
{
	auto out = text();
	return out && file_.write(*out);
}

void ApiTokens::save_later()
{
	if (auto out = text()) file_.write_later(std::move(*out));
}

std::optional<std::string> ApiTokens::create(const std::string &username, const std::string &name, const std::string &role, int days,
                                             std::int64_t now, std::string &error)
{
	load();
	if (auto wrong = validate_api_token_name(name)) return error = *wrong, std::nullopt;
	if (role != "admin" && role != "user" && role != "viewer") return error = "invalid role", std::nullopt;
	if (days < 0 || days > max_api_token_days) return error = "invalid lifetime", std::nullopt;
	if (tokens_.size() >= max_api_tokens) return error = "too many tokens: delete one first", std::nullopt;
	if (std::ranges::any_of(tokens_, [&](const auto &t) { return t.second.username == username && t.second.name == name; }))
		return error = "a token with this name exists", std::nullopt;
	unsigned char secret[token_bytes], id[8];
	if (RAND_bytes(secret, sizeof secret) != 1 || RAND_bytes(id, sizeof id) != 1) return error = "cannot create a token", std::nullopt;
	std::string text = std::string(api_token_prefix) + base64url(secret, sizeof secret);
	auto hash = sha256(text);
	if (!hash) return error = "cannot create a token", std::nullopt;
	tokens_[*hash] = ApiToken{hex(id, sizeof id), name, username, role, *hash, now, days ? now + days * day : 0, 0, ""};
	if (!save()) {
		tokens_.erase(*hash);
		return error = "cannot save the token", std::nullopt;
	}
	return text;
}

std::optional<ApiToken> ApiTokens::find(std::string_view text, std::int64_t now)
{
	if (text.size() != api_token_prefix.size() + token_text || !text.starts_with(api_token_prefix)) return std::nullopt;
	load();
	auto hash = sha256(text);
	if (!hash) return std::nullopt;
	auto it = tokens_.find(*hash);
	if (it == tokens_.end() || (it->second.expires && it->second.expires <= now)) return std::nullopt;
	return it->second;
}

std::optional<ApiToken> ApiTokens::get(const std::string &id, std::int64_t now)
{
	load();
	for (const auto &[hash, t] : tokens_)
		if (t.id == id && !(t.expires && t.expires <= now)) return t;
	return std::nullopt;
}

bool ApiTokens::used(const std::string &id, const std::string &address, std::int64_t now)
{
	load();
	for (auto &[hash, t] : tokens_) {
		if (t.id != id) continue;
		// Not for another address alone: two programs with one token would have the file written all the time.
		bool write = now < t.used || now / use_resolution != t.used / use_resolution;
		t.used = now;
		t.address = address;
		return write;
	}
	return false;
}

std::vector<ApiToken> ApiTokens::list()
{
	load();
	std::vector<ApiToken> all;
	for (const auto &[hash, t] : tokens_) all.push_back(t);
	std::ranges::sort(all, [](const ApiToken &a, const ApiToken &b) { return a.name != b.name ? a.name < b.name : a.id < b.id; });
	return all;
}

bool ApiTokens::remove(const std::string &id, std::string &error)
{
	load();
	auto it = std::ranges::find_if(tokens_, [&](const auto &t) { return t.second.id == id; });
	if (it == tokens_.end()) return error = "token not found", false;
	tokens_.erase(it);
	if (save()) return true;
	error = "deleted, but not saved: it is valid again after a restart";
	return false;
}

bool ApiTokens::rename_user(const std::string &from, const std::string &to)
{
	load();
	bool changed = false;
	for (auto &[hash, t] : tokens_)
		if (t.username == from) t.username = to, changed = true;
	return !changed || save();
}

bool ApiTokens::remove_user(const std::string &username)
{
	load();
	return std::erase_if(tokens_, [&](const auto &t) { return t.second.username == username; }) == 0 || save();
}

} // namespace nkos::auth
