#pragma once

// The HTTPS certificate for the node's Tailscale name (kvm.example.ts.net) with "tailscale cert": asked for on
// request, because the name then stands in the public certificate transparency logs, kept in one file and renewed by
// itself. HTTPS presents it for that name only (http/named_certificate); every other name and address keeps the
// certificate of the TLS settings. The file's presence is what switches the renewals on.

#include "extensions/common.hpp"
#include "extensions/tailscale.hpp"
#include "system/tls_x509.hpp"

#include <functional>
#include <string>

namespace nkos::extensions::tailscale_cert {

// What the service uses, replaceable by checks.
struct Env {
	std::string file = "/etc/nkos/tls/tailscale.pem";  // the chain and the key
	std::function<tailscale::CertName()> name = tailscale::cert_name;
	std::function<std::string(const std::string &domain, std::int64_t min_validity, std::string &pem)> fetch = tailscale::fetch_certificate;
	// Hands the pair to the HTTPS listener; null takes it away. Off the event loop.
	std::function<void(const system::tls::Parsed *)> serve;
	std::function<system::tls::Instant()> now = system::tls::now;
};
Env &env();

// The routes (/api/extensions/tailscale/certificate...).
Reply get_status();
Reply issue();   // starts getting or renewing it; the page polls the status
Reply remove();
// remove for an uninstall that deletes the login: "" or the error.
std::string forget();

// Serves the stored pair (before the event loop runs) and renews it when due (a thread).
void start();

// For checks.
namespace check {
bool renew();    // one turn of the renewal thread: false when it should be tried again soon
void wait_job();
} // namespace check

} // namespace nkos::extensions::tailscale_cert
