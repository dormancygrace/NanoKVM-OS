// Which ciphers an OpenVPN profile is offered: ChaCha20 alone at first, unless the profile names its own, and the
// log lines that tell that the server has none.

#include "check.hpp"
#include "extensions/openvpn.hpp"

using namespace nkos::extensions::openvpn;

int main()
{
	const std::string base = "client\nremote vpn.example 1194\n<ca>\nAAAA\n</ca>\n";
	for (auto [line, own] : {std::pair{"", false}, {"cipher AES-256-GCM", false}, {"data-ciphers AES-256-GCM", true},
	                         {"data-ciphers-fallback AES-256-CBC", true}}) {
		Parsed parsed;
		std::string error;
		CHECK(normalize(base + line + "\n", nullptr, parsed, error), error);
		CHECK(parsed.ciphers == own, line);
	}

	// OpenVPN 2.7.10, --verb 1.
	const std::string start = "2026-12-25 08:08:52 Note: --cipher is not set. OpenVPN versions before 2.5 defaulted to BF-CBC as "
	                          "fallback when cipher negotiation failed in this case.\n"
	                          "2026-12-25 08:08:53 [server] Peer Connection Initiated with [AF_INET]192.0.2.1:1194\n";
	const std::string connected = start + "2026-12-25 08:08:54 Initialization Sequence Completed\n";
	const std::string silent = "2026-12-25 08:09:53 No reply from server to push requests in 60s\n";
	CHECK(!chacha_refused(""));
	CHECK(!chacha_refused(start));
	CHECK(!chacha_refused(connected));
	CHECK(!chacha_refused(connected + silent));
	CHECK(!chacha_refused(start + "2026-12-25 08:08:53 AUTH: Received control message: AUTH_FAILED\n"));
	CHECK(chacha_refused(start + "2026-12-25 08:08:53 AUTH: Received control message: AUTH_FAILED,Data channel cipher "
	                             "negotiation failed (no shared cipher)\n"));
	CHECK(chacha_refused(start + "2026-12-25 08:08:53 OPTIONS ERROR: failed to negotiate cipher with server.  Add the "
	                             "server's cipher ('AES-256-CBC') to --data-ciphers\n"));
	CHECK(chacha_refused(start + "2026-12-25 08:08:53 Error: negotiated cipher not allowed - AES-256-GCM not in CHACHA20-POLY1305\n"));
	CHECK(chacha_refused(start + silent));
	return finish("openvpn_test");
}
