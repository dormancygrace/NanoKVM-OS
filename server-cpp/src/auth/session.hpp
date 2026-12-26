#pragma once

// Session checks of the API, as the Go server's middleware package: the token from "Authorization: Bearer" or the
// session cookie (or an API token, auth/api_tokens.hpp, from "Authorization: Bearer" or as the password of "Basic"), the account's token version, the idle sign-out, the forced password change, roles and the
// recent password confirmation; the client address and scheme behind trusted proxies; the session cookies.
// Loop thread only.

#include "auth/jwt.hpp"
#include "http/router.hpp"
#include "http/websocket.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace nkos::auth {

inline constexpr const char *cookie_name = "nano-kvm-token";
inline constexpr const char *http_cookie_name = "nano-kvm-token-http";
inline constexpr int password_change_required_code = -10;
inline constexpr int recent_auth_required_code = -11;

// Sets request.auth for a valid session. Returns false otherwise; over is set when the session was valid but is past
// its idle limit or was ended from the list of sign-ins (its cookie should then be cleared).
bool authenticate(http::Request &request, bool &over);

// Roles: "admin" changes the device, "user" also operates the host (keyboard, mouse, power, media), "viewer" only
// watches. A viewer passes only the guards that say so: a route is closed to viewers unless it is marked.
struct Guard {
	std::vector<std::string> roles;  // empty: any signed-in account but a viewer (see viewer)
	bool recent_auth = false;        // RequireRecentAuth
	bool stream = false;             // a WebSocket or stream route (idle rechecks)
	bool viewer = false;             // with empty roles: viewers pass too (watching and the own account only)
	bool no_api_token = false;       // the request itself carries the password of the person
};

// A guard for the routes a viewer needs: the picture, the host's state and the own account.
inline Guard viewer_guard() { return Guard{.viewer = true}; }
// Whether an account of role passes the guard's role check.
bool role_passes(const Guard &guard, const std::string &role);

// CheckToken (+ RequireRole, RequireRecentAuth) around a handler.
// The checks need no body: the server runs them from the request's headers too (http::CheckedHandler).
http::CheckedHandler guarded(http::Handler handler, Guard guard = {});

// The same around a WebSocket route, with the origin check of the upgrade (CheckWebSocketOrigin). The connection
// joins the session registry: it is closed (4401) when the user's sessions are revoked, the account no longer
// accepts its token, or its idle limit is over.
http::WsRoute guarded_ws(http::WsRoute route, Guard guard = {});
// The same around an upload route (http/upload.hpp): checked from the headers, before the body.
http::UploadRoute guarded_upload(http::UploadRoute route, Guard guard = {});
bool check_websocket_origin(const http::Request &request);

// Without authentication every request acts as the administrator (middleware/origin.go): the protections the Go
// server put first on its router. RequireDeviceHost: plain-HTTP requests must name the device (an address,
// localhost, its name or name.local, a host of security.allowedOrigins, or come through a trusted proxy), so a site
// rebound to the device's address is refused (421). AllowedOriginCORS: cross-origin reads and preflights only for
// security.allowedOrigins. RejectCrossOriginWrites: state-changing requests from another origin, and API reads a
// browser marks cross-site, are refused (403). Registered first when authentication is disabled.
void add_unauthenticated_protections(http::Router &router);
inline constexpr int session_revoked_close_code = 4401;

// The client address behind trusted proxies (ClientAddress), and the external host and scheme (ExternalRequestAddress).
std::string client_address(const http::Request &request);
std::pair<std::string, std::string> external_address(const http::Request &request);

// The session cookie name for this request's scheme, and setting or clearing the cookies.
std::string session_cookie_name(const http::Request &request);
void set_session_cookie(const http::Request &request, http::Response &response, const std::string &token);
void clear_session_cookie(const http::Request &request, http::Response &response);

// The value of a cookie of the request.
std::optional<std::string> request_cookie(const http::Request &request, const std::string &name);

// Idle sign-out (/etc/nkos/idle-signout).
inline const std::vector<int> idle_limits{0, 300, 900, 1800, 3600, 14400};
int idle_limit_seconds();
std::optional<std::string> set_idle_limit(int seconds);
// limit and seconds left for the request's session; touch counts as activity.
std::pair<int, int> idle_status(const http::Request &request, bool touch);

// Recent password confirmation (5 minutes).
void mark_recent_auth(const http::Request &request);
void mark_recent_auth_key(const std::string &session_key);
bool recent_auth(const http::Request &request);

// A streamed HTTP response of an authenticated request joins the session registry like a guarded WebSocket: end()
// runs when the user's sessions are revoked, the account no longer accepts the token, the token expires or the idle
// limit is over. end() must close the response; its close path calls leave_session with the returned id. Loop thread.
std::uint64_t join_session(const http::Request &request, std::function<void()> end);
void leave_session(std::uint64_t id);

// The list of sign-ins (auth/sign_ins.hpp). A sign-in enters it when it is made and, for those made before the list
// existed, with its first request.
struct SignInInfo {
	std::string id, username, address, userAgent;
	std::int64_t signedIn = 0, seen = 0, expires = 0;  // seconds
	int connections = 0;                               // open streams and sockets
	bool current = false;                              // the request's own
};
void note_sign_in(const std::string &jwt, const std::string &address, const std::string &user_agent);
// Those of the request's account, or of every account for an administrator.
std::vector<SignInInfo> list_sign_ins(const http::Request &request);
// Whether the account is signed in from client (login_key of an address), by the last address of each sign-in.
bool signed_in_from(const std::string &username, std::uint64_t token_version, const std::string &client);
// Ends one of the listed sign-ins: its token is refused and its connections close. Returns the error's text.
std::optional<std::string> end_sign_in(const http::Request &request, const std::string &id);
// The same for every sign-in of the request's account but the request's own, listed or not.
std::optional<std::string> end_other_sign_ins(const http::Request &request);
// What generate() puts into a new token of the account.
std::uint64_t sign_in_generation(const std::string &username, std::uint64_t token_version);

// The API tokens of the request's account, or of every account for an administrator.
struct ApiToken;
std::vector<ApiToken> list_api_tokens(const http::Request &request);
// Makes one for the request's account; the text is given once. Its role is at most the account's.
std::optional<std::string> create_api_token(const http::Request &request, const std::string &name, const std::string &role, int days, std::string &error);
// Deletes a listed one and closes what it has open. Returns the error's text.
std::optional<std::string> delete_api_token(const http::Request &request, const std::string &id);
// The account has another name now, or (to empty) is gone: its tokens follow it.
void move_api_tokens(const std::string &from, const std::string &to);

// Ends every open session of username (streams, sockets) and runs the revoke hooks.
void revoke_user_sessions(const std::string &username);
void on_user_revoked(std::function<void(const std::string &)> hook);

} // namespace nkos::auth
