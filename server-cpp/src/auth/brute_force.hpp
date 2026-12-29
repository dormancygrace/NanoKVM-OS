#pragma once

// Login rate limiting, as the Go server's service/auth/brute_force.go: per client (an IPv6 /64 counts as one), a
// lockout after security.loginMaxFailures failures within security.loginLockoutDuration, one login at a time per
// client (a second one waits up to 10 s), at most 3000 records. Loop thread only.

#include <chrono>
#include <functional>
#include <optional>
#include <string>

namespace nkos::auth {

struct Refusal {
	int code;
	std::string message;
	// When a locked client may try again; nullopt for the other refusals.
	std::optional<std::chrono::steady_clock::time_point> until = std::nullopt;
};

// The client's key: its address, or the /64 prefix of an IPv6 address.
std::string login_key(const std::string &address);

// A locked or saturated client is refused.
std::optional<Refusal> check_login_attempt(const std::string &key);

// Admits one login of key at a time: done(nullopt) once admitted (call release_login(key) at the end), or
// done(refusal) after waiting 10 s or when locked.
void begin_login_attempt(const std::string &key, std::function<void(std::optional<Refusal>)> done);
void release_login(const std::string &key);

// A failed login; a refusal when the record table is full of active lockouts.
std::optional<Refusal> record_login_failure(const std::string &key, const std::string &username);
// A successful login of username clears the record, unless other accounts failed from that client.
void clear_login_attempt(const std::string &key, const std::string &username);

// Wrong codes from an authenticator app, counted for the account over all clients: somebody with the password and many
// addresses would otherwise have as many tries. Ten in an hour are too many. It takes the password to count here.
void record_wrong_app_code(const std::string &username);
bool too_many_wrong_app_codes(const std::string &username);
// The clients that finished a sign-in of username with a second factor, the last 16 since the start of the server. They
// stay known after a sign-out or a change of the password, which end the sign-ins themselves.
void note_second_factor(const std::string &username, const std::string &key);
bool gave_second_factor(const std::string &username, const std::string &key);

} // namespace nkos::auth
