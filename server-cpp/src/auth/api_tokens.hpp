#pragma once

// API tokens for programs: made by an account, with a name, a role no higher than the account's and an optional last
// day. A token is "nkt_" and 43 characters; /etc/nkos/api-tokens.json (0600) keeps its SHA-256 only. Loop thread only.

#include "auth/record_file.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::auth {

inline constexpr const char *api_tokens_file = "/etc/nkos/api-tokens.json";
inline constexpr std::string_view api_token_prefix = "nkt_";
inline constexpr size_t max_api_tokens = 64;
inline constexpr int max_api_token_days = 3650;

struct ApiToken {
	std::string id;    // shown and used to delete it; says nothing about the token
	std::string name;
	std::string username;  // the account it belongs to
	std::string role;
	std::string hash;  // SHA-256, hexadecimal
	std::int64_t created = 0, expires = 0, used = 0;  // seconds; expires 0: never, used 0: not yet
	std::string address;  // of the last use
};

// The lower of two roles; an unknown one counts as the lowest.
std::string lower_role(const std::string &a, const std::string &b);
std::optional<std::string> validate_api_token_name(const std::string &name);  // nullopt: valid, else the message

class ApiTokens {
public:
	explicit ApiTokens(std::string path) : file_(std::move(path)) {}

	// The new token's text, given once. days 0: no last day. nullopt with error on failure.
	std::optional<std::string> create(const std::string &username, const std::string &name, const std::string &role, int days,
	                                  std::int64_t now, std::string &error);
	// The token of this text, not expired. used() marks its use and returns true when the file should be written: the
	// time of use is kept to the hour, and the address is written with it.
	std::optional<ApiToken> find(std::string_view text, std::int64_t now);
	std::optional<ApiToken> get(const std::string &id, std::int64_t now);
	bool used(const std::string &id, const std::string &address, std::int64_t now);
	// By name; expired ones too.
	std::vector<ApiToken> list();
	bool remove(const std::string &id, std::string &error);
	// The account was renamed or deleted.
	bool rename_user(const std::string &from, const std::string &to);
	bool remove_user(const std::string &username);
	bool save();
	// The same off the loop thread, for what a power loss may take.
	void save_later();

private:
	void load();
	std::optional<std::string> text();

	RecordFile file_;
	bool loaded_ = false;
	std::map<std::string, ApiToken> tokens_;  // by hash
};

} // namespace nkos::auth
