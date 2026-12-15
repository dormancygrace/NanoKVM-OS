#pragma once

// Hostname, mDNS, SSH and reboot: GET/POST /api/vm/hostname, /api/vm/mdns (+enable/disable), /api/vm/ssh
// (+enable with a recent sign-in, and a new root password while root still has a default one, +disable),
// POST /api/vm/system/reboot.

#include "http/router.hpp"

namespace nkos::system {

// 30 s after the start the mDNS choice and the service's runlevel agree again (ReconcileMdnsAfterBoot).
void start_device_settings();
void add_device_settings_routes(http::Router &router);

} // namespace nkos::system
