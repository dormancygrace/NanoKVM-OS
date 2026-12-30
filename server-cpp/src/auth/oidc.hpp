#pragma once

// The parts of an OpenID Connect sign-in (authorization code with PKCE, OpenID Connect Core 1.0) that need no network:
// the provider's description, the address to send the browser to, the token request and the check of the ID token's
// signature and claims. The requests and the browser's way through them are in auth/external_routes.cpp.

#include <glaze/glaze.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nkos::auth::oidc {

struct Settings {
	std::string issuer;
	std::string clientId, clientSecret;
	std::string ca;  // PEM certificates to trust instead of the system's
	std::string scopes = "openid profile email";
	std::string usernameClaim = "preferred_username";
	std::string groupsClaim = "groups";
};

struct Provider {
	std::string issuer, authorize, token, keys, userinfo;
	bool secret_in_body = false;  // the token request carries the secret in its body, not as Basic
};

// The address of the provider's description.
std::string discovery_url(const std::string &issuer);
// The description read; its issuer must be the one that was asked for.
std::optional<Provider> parse_provider(std::string_view json, const std::string &issuer, std::string &error);

struct Attempt {
	std::string state, nonce, verifier, redirect_uri;
	// What the provider asks the person for although they are signed in there: nothing, to sign in again, or which of
	// their accounts it is.
	enum class Ask { nothing, sign_in, account } ask = Ask::nothing;
};
std::string authorize_url(const Provider &provider, const Settings &settings, const Attempt &attempt);

struct TokenRequest {
	std::vector<std::pair<std::string, std::string>> headers;
	std::string body;
};
TokenRequest token_request(const Provider &provider, const Settings &settings, const Attempt &attempt, const std::string &code);

using Claims = glz::generic;

enum class TokenProblem { invalid, clock, unknown_key };
// The claims of an ID token: signed with one of the provider's keys (RS, PS and ES with SHA-256, 384 or 512; never
// "none" or a shared secret), issued by it for this client and this attempt, and not expired at now (seconds).
// unknown_key: the provider has changed its keys since they were read.
std::optional<Claims> verify_id_token(std::string_view token, std::string_view keys_json, const Provider &provider,
                                      const Settings &settings, const std::string &nonce, std::int64_t now, TokenProblem &problem,
                                      std::string &error);

// A claim by its name or, for one inside others, by its path ("realm_access.roles"): one text or a list of them.
std::vector<std::string> claim(const Claims &claims, const std::string &name);
std::optional<std::int64_t> number_claim(const Claims &claims, const std::string &name);
// The account name made of a claim: lower case, an e-mail address without its domain, other characters as "_".
// nullopt: nothing the account store takes is left.
std::optional<std::string> account_name(std::string_view claim);

std::string form_encode(std::string_view s);

} // namespace nkos::auth::oidc
