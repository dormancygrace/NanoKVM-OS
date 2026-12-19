#pragma once

#include <compare>
#include <optional>
#include <string>
#include <vector>

namespace nkos::network {

struct FirewallListener {
	std::string service, protocol, destination;
	int port, family;
	auto operator<=>(const FirewallListener &) const = default;
};

// Identify known services by the owner of their actual listening socket.
std::optional<std::vector<FirewallListener>> firewall_listeners();

} // namespace nkos::network
