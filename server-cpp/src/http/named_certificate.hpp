#pragma once

// A second certificate of the HTTPS listeners, presented only to clients that ask (SNI) for a name it covers. Every
// other name and address gets the listener's own pair. Loop thread, or before the loop runs.

#include <string>

using SSL_CTX = struct ssl_ctx_st;

namespace nkos::http {

// Takes the pair (PEM, the chain leaf first) for new connections: "" or why it cannot be used (the previous one stays).
std::string set_named_certificate(const std::string &cert_pem, const std::string &key_pem);
void clear_named_certificate();

// Lets the connections of a listener's TLS context choose the pair.
void offer_named_certificate(SSL_CTX *ctx);

} // namespace nkos::http
