#pragma once

// The sign-ins of the web interface: which session tokens were given out, from where they were last used, and those
// ended one by one. A token carries its own proof, so ending it means remembering its id until it expires.
// The list is only what is known of the sign-ins. Ending all others of an account does not go by it, but by the
// generation in the token.
// /etc/nkos/sign-ins.json (0600). Loop thread only.

#include "auth/jwt.hpp"
#include "auth/record_file.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace nkos::auth {

inline constexpr const char *sign_ins_file = "/etc/nkos/sign-ins.json";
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

// The account's other sign-ins were ended: of the tokens with this token version those of an older generation are
// refused, listed or not, but the one that was kept.
struct OthersEnded {
	std::uint64_t token_version = 0;
	std::uint64_t generation = 0;
	std::string kept;  // its id
};

class SignIns {
public:
	explicit SignIns(std::string path) : file_(std::move(path)) {}

	// The token was used. Returns true when the file should be written soon: the sign-in is new, or an address changed
	// and the last writing is an hour ago. A token without an id is not listed.
	bool used(const Token &token, const std::string &address, const std::function<std::string()> &user_agent, std::int64_t now);
	bool ended(const Token &token);
	std::optional<SignIn> get(const std::string &id);
	// The latest used first.
	std::vector<SignIn> list();

	// Ends sign-ins: their tokens are refused from now on. False when that could not be written: it then holds only
	// until the server restarts.
	bool end(const std::vector<std::string> &ids, std::int64_t now);
	// Ends every sign-in of the account but current, which has an id: those not in the list too. As end().
	bool end_others(const Token &current, std::int64_t now);
	// The generation of a new token of the account.
	std::uint64_t generation(const std::string &username, std::uint64_t token_version);
	// The account's tokens were revoked together (its token version changed). Returns true when something was stored.
	bool forget_user(const std::string &username);
	bool save(std::int64_t now);
	// The same off the loop thread, for what a power loss may take.
	void save_later(std::int64_t now);

private:
	void load();
	std::optional<std::string> text(std::int64_t now);
	void prune(std::int64_t now);

	RecordFile file_;
	bool loaded_ = false;
	bool moved_ = false;        // an address changed since the last writing
	std::int64_t written_ = 0;  // seconds
	std::map<std::string, SignIn> sign_ins_;
	std::map<std::string, std::int64_t> ended_;  // id, when its token expires
	std::map<std::string, OthersEnded> others_ended_;  // by account
};

} // namespace nkos::auth
