#pragma once

// Accounts kept outside the device: an LDAP directory that checks the passwords typed on the sign-in page, and an
// OpenID Connect provider the sign-in page sends the browser to. People get an account on the device at their first
// sign-in, and their role from their groups at each one. The device's own accounts are asked first and need neither.
// Settings: /etc/nkos/external-sign-in.json (0600).

#include "auth/brute_force.hpp"
#include "auth/ldap.hpp"
#include "auth/oidc.hpp"
#include "auth/store.hpp"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace nkos::auth::external {

inline constexpr const char *settings_file = "/etc/nkos/external-sign-in.json";

// The groups that give each role; the highest one counts.
struct Roles {
	std::vector<std::string> admin, user, viewer;
	std::string otherwise;  // the role of everyone else, empty: they may not sign in
};

struct LdapSettings {
	bool enabled = false;
	ldap::Settings directory;
	Roles roles;
};

struct OidcSettings {
	bool enabled = false;
	std::string name;  // on the sign-in button
	oidc::Settings provider;
	Roles roles;
};

struct Settings {
	LdapSettings ldap;
	OidcSettings oidc;
};

// Any thread.
Settings settings();
bool save(const Settings &settings);
// What keeps settings from being used, in the words of the API; nullopt: nothing. Only what is enabled is checked.
std::optional<std::string> problem(const LdapSettings &settings);
std::optional<std::string> problem(const OidcSettings &settings);

// The role of a person in groups; empty: none.
std::string role_of(const Roles &roles, const std::vector<std::string> &groups);

// A sign-in that was turned away, for the event log: a message of it with its values (empty: not for the log).
struct Denial {
	std::string message;
	std::map<std::string, std::string> vars;
	std::string cause;  // of one that takes no account: each has its own hour in record()
};
// Of username, who proved who they are and may not come in: "no-role" with the groups they are in, "name-taken",
// "account-disabled".
Denial denied(const std::string &what, const std::string &username, const std::vector<std::string> &groups = {});
// Of nobody in particular: the directory or the provider could not be asked.
Denial sign_in_failed(const std::string &why, const std::string &cause = "");
// Records a denial of a sign-in through via ("LDAP", "OpenID Connect") from address. The same one is held back for ten
// minutes, one that takes no account to cause for an hour. Loop thread. (external_routes.cpp)
void record(Denial denial, const std::string &via, const std::string &address);

struct Check {
	enum class Refusal {
		none,
		unavailable,  // the directory does not answer
		no_access,    // the password is right, but the device has no role or account for the person
	};
	std::optional<User> user;
	Refusal refusal = Refusal::none;
	std::string error;  // the account file cannot be used
	Denial denial;
};

// Checks a password where the account is kept: the device's own accounts here, everyone else in the directory when
// there is one. Blocking (up to about 10 s); off the event loop.
Check check_password(const std::string &username, const std::string &password);
// The same from the event loop, which done runs on again.
void check_password(const std::string &username, const std::string &password, std::function<void(Check)> done);

// For a request that carries the password of the administrator who sends it: done gets nullopt when it is right, or the
// refusal to answer with (-3: wrong). Wrong ones count and wait like those of the sign-in page, for client (login_key).
// Loop thread.
void confirm_password(const std::string &username, const std::string &client, const std::string &password,
                      std::function<void(std::optional<Refusal>)> done);

// Ends the sessions of username, whom the directory or the provider no longer lets in, if that is where the account is
// from (mark as in the store). Off the event loop or on it.
void lost_access(const std::string &username, const std::string &mark);
// The same for an account of the device that is linked to the person of mark. Its API tokens stay: the account still has
// its password.
void link_lost_access(const std::string &username, const std::string &mark);
void end_sessions(const std::string &username);

} // namespace nkos::auth::external
