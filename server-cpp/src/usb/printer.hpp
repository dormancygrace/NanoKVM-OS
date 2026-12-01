#pragma once

#include "http/router.hpp"

namespace nkos::usb::printer {

void start();
void stop();
void add_routes(http::Router &router);

} // namespace nkos::usb::printer
