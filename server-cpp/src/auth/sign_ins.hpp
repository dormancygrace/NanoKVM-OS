#pragma once

// The sign-ins of the web interface: which session tokens were given out, from where they were last used, and those
// ended one by one. A token carries its own proof, so ending it means remembering its id until it expires.
// /etc/kvm/sign-ins.json (0600). Loop thread only.

#include "auth/jwt.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace nkos::auth {

inline constexpr const char *sign_ins_file = "/etc/kvm/sign-ins.json";
// Beyond this many the one unused for longest leaves the list; its token stays valid.
inline constexpr size_t max_sign_ins = 128;

struct SignIn {
	std::string id;  // the token's jti
	std::string username;
	std::uint64_t token_version = 0;
	std::int64_t issued = 0, expires = 0, seen = 0;  // seconds
	std::string address;
	std::string user_agent;

	Token token() const { return {username, token_version, id, issued, expires}; }
};

class SignIns {
public:
	explicit SignIns(std::string path) : path_(std::move(path)) {}

	// The token was used. Returns true when the file should be written soon: the sign-in is new or its address
	// changed. A token without an id is not listed.
	bool used(const Token &token, const std::string &address, const std::function<std::string()> &user_agent, std::int64_t now);
	bool ended(const Token &token);
	std::optional<SignIn> get(const std::string &id);
	// The latest used first.
	std::vector<SignIn> list();

	// Ends sign-ins: their tokens are refused from now on. False when that could not be written: it then holds only
	// until the server restarts.
	bool end(const std::vector<std::string> &ids, std::int64_t now);
	// The account's tokens were revoked together (its token version changed). Returns true when something was listed.
	bool forget_user(const std::string &username);
	bool save(std::int64_t now);

private:
	void load();
	void prune(std::int64_t now);

	std::string path_;
	bool loaded_ = false;
	std::map<std::string, SignIn> sign_ins_;
	std::map<std::string, std::int64_t> ended_;  // id, when its token expires
};

} // namespace nkos::auth
