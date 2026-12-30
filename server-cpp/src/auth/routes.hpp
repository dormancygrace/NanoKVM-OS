#pragma once

#include "auth/store.hpp"
#include "http/router.hpp"

#include <functional>
#include <optional>
#include <string>

namespace nkos::auth {

// /api/auth/*: login, logout, account, password, idle sign-out and the users of the Go server's router/auth.go.
void add_routes(http::Router &router);

// Keeps the hash of root's new password for the rescue system, where there is one (docs/RESCUE.md). Waits: not for
// the loop thread.
void note_root_password();

// For a sign-in that ends outside the login form: keeps what the session needs of the request that ends it. The
// returned function opens the session of user, its cookie on response, and gives the page to go on to; that of an account
// with a second factor is the sign-in page, which asks for the code first. nullopt: there is no token. Loop thread.
std::function<std::optional<std::string>(http::Response &, const User &)> session_opener(const http::Request &request);

// Ends the sign-ins of username that wait for the code of the second factor. Loop thread.
void forget_challenges(const std::string &username);

// /api/auth/methods, /api/auth/external* and /api/auth/oidc/*: sign-in through LDAP and OpenID Connect.
void add_external_routes(http::Router &router);

} // namespace nkos::auth
