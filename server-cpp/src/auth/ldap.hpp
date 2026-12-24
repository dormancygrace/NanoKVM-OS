#pragma once

// Password checks against an LDAP directory (OpenLDAP, Active Directory, FreeIPA, lldap): an own small LDAPv3 client
// (RFC 4511) over OpenSSL, with only what a sign-in needs: StartTLS, a simple bind and searches. Blocking: called
// from loop::blocking, never from the event loop.

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::auth::ldap {

struct Settings {
	std::string server;
	int port = 636;
	std::string security = "ldaps";  // "ldaps", "starttls" or "none": in the clear, as the administrator chose
	std::string ca;                  // PEM certificates to trust instead of the system's
	bool skipVerify = false;
	// The account that looks people up. With {username} in it the person's own name and password are used at once
	// ("{username}@corp.example"); empty: an anonymous search.
	std::string bindDn, bindPassword;
	std::string baseDn;
	std::string userFilter = "(uid={username})";
	// Groups: the values of this attribute of the person's entry and, with a filter, the entries it finds
	// ({dn} and {username} in it).
	std::string groupAttribute = "memberOf";
	std::string groupBase, groupFilter;
};

struct Answer {
	enum class Kind {
		ok,
		wrong,   // no such person, or not their password; detail says which, for the log and the test
		failed,  // the directory did not answer, or not in a way that can be used
	};
	Kind kind = Kind::failed;
	std::string detail;
	std::string dn;
	std::vector<std::string> groups;  // distinguished names, or what the attribute holds
};

// Finds username, reads the groups and checks the password by binding with it. username is one the account store
// takes (validate_username), so it needs no escaping in a filter or a name.
Answer check(const Settings &settings, const std::string &username, const std::string &password,
             std::chrono::milliseconds timeout = std::chrono::seconds(10));

// The BER form of a filter in the text form of RFC 4515; nullopt when it is not one.
std::optional<std::string> encode_filter(std::string_view text);
// A value written into a filter.
std::string escape_filter(std::string_view value);
// Whether a group of the person is the one an administrator wrote: a distinguished name, or only the name in its
// first part ("kvm-admins" for "cn=kvm-admins,ou=groups,dc=example"). Letter case does not matter.
bool same_group(std::string_view group, std::string_view wanted);

} // namespace nkos::auth::ldap
