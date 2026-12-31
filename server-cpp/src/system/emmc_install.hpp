#pragma once

// A NanoKVM Pro that runs from an SD card (soc/ax630c/sd-card.md): putting this system on its eMMC, and starting from
// there. nkos-install-emmc does the work in a process of its own and reports through /run/nkos-install.
//
//   GET  /api/system/emmc          whether there is an eMMC this system does not run from, what it holds, the progress
//   POST /api/system/emmc/install  replaces the system there; wipe=1: the files in its /data too
//   POST /api/system/emmc/start    restarts the NanoKVM from the eMMC

#include "http/router.hpp"

namespace nkos::system::emmc_install {

void add_routes(http::Router &router);

} // namespace nkos::system::emmc_install
