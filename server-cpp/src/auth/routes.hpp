#pragma once

#include "http/router.hpp"

namespace nkos::auth {

// /api/auth/*: login, logout, account, password, idle sign-out and the users of the Go server's router/auth.go.
void add_routes(http::Router &router);

// Keeps the hash of root's new password for the rescue system, where there is one (docs/RESCUE.md). Waits: not for
// the loop thread.
void note_root_password();

} // namespace nkos::auth
