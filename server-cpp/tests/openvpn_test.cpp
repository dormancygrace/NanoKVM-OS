// The log lines that tell that an OpenVPN server has no ChaCha20, and the profiles that choose their own ciphers.

#include "check.hpp"
#include "extensions/openvpn.hpp"

using namespace nkos::extensions::openvpn;

int main()
{
	Parsed parsed;
	std::string error;
	const std::string base = "client\nremote vpn.example 1194\n<ca>\nAAAA\n</ca>\n";
	CHECK(normalize(base + "cipher AES-256-GCM\n", nullptr, parsed, error) && !parsed.ciphers, error);
	CHECK(normalize(base + "data-ciphers AES-256-GCM\n", nullptr, parsed, error) && parsed.ciphers, error);

	// OpenVPN 2.7.10.
	const std::string silent = "No reply from server to push requests in 60s\n";
	CHECK(!chacha_refused("Note: --cipher is not set. OpenVPN versions before 2.5 defaulted to BF-CBC as fallback when cipher negotiation failed"));
	CHECK(!chacha_refused("Initialization Sequence Completed\n" + silent));
	CHECK(!chacha_refused("AUTH: Received control message: AUTH_FAILED\n"));
	CHECK(chacha_refused("AUTH_FAILED,Data channel cipher negotiation failed (no shared cipher)\n"));
	CHECK(chacha_refused("OPTIONS ERROR: failed to negotiate cipher with server.  Add the server's cipher ('AES-256-CBC')\n"));
	CHECK(chacha_refused("Error: negotiated cipher not allowed - AES-256-GCM not in CHACHA20-POLY1305\n") && chacha_refused(silent));
	return finish("openvpn_test");
}
