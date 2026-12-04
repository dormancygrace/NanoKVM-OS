#pragma once

#include "http/websocket.hpp"

namespace nkos::usb::printer {
std::shared_ptr<http::WsHandler> browser_receiver();
}
