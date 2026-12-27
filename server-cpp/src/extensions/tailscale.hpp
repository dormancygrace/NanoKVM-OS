#pragma once

// Tailscale, as the Go server's service/extensions/tailscale: the Alpine community packages installed and removed
// on request, tailscaled run through OpenRC (never beside NetBird), the CLI's up/down/login/logout one at a time with
// time limits and at most one waiting login, status from tailscaled's local API (the CLI only when it gives no
// usable answer).

#include "extensions/common.hpp"
#include "network/util.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace nkos::extensions::tailscale {

Reply install();
Reply uninstall(const std::string &body);
// local: the address the request's connection arrived at (thisConnection); nullopt when unknown.
Reply get_status(const std::optional<network::IP16> &local);
Reply up();
Reply down();
Reply login();
Reply logout();
Reply start();
Reply stop();
Reply restart();

// Whether the node can have an HTTPS certificate: its state as get_status words it, and the name the certificate is
// for, "" unless it runs in a tailnet with HTTPS certificates on.
struct CertName {
	std::string state, domain;
};
CertName cert_name();
// tailscale cert: the chain and the private key (PEM) for the name, from tailscaled's store or a new one from the CA,
// which can take minutes. With min_validity (seconds) a pair that expires sooner is renewed before the answer;
// otherwise tailscaled renews it in the background when it is due. "" or the error.
std::string fetch_certificate(const std::string &domain, std::int64_t min_validity, std::string &pem);

// After a migration from stock firmware that carried a connected Tailscale node (the marker below): install and start it
// again in the background, retrying until the network and the repository answer. The node's state came with the
// migration, so it rejoins its tailnet as the same node. Stop and Uninstall end the retries.
void restore_after_migration();

// For checks: the marker the migration leaves.
extern std::string restore_marker;

// For checks: tailscaled's local API socket.
extern std::string local_api_socket;

} // namespace nkos::extensions::tailscale
