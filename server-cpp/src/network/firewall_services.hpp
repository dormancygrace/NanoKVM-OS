#pragma once

#include <compare>
#include <optional>
#include <string>
#include <vector>

namespace nkos::network {

struct FirewallListener {
	std::string service, protocol, destination;
	int port, family;
	// Who may reach it, when it has a list of its own and not the one of the automatic rules: addresses, networks, "usb0".
	std::vector<std::string> sources = {};
	auto operator<=>(const FirewallListener &) const = default;
};

// Identify known services by the owner of their actual listening socket.
std::optional<std::vector<FirewallListener>> firewall_listeners();

} // namespace nkos::network
