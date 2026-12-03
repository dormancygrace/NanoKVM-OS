// nkos-pgo-seed DATA_DIR STATE_DIR PEER_PORT TRACKER_PORT PEER_IP: the seeder of the torrent scenario of the server's
// execution profile (pgo/README.md), built only with PGO=generate and never installed. It makes a torrent of
// DATA_DIR (256 KiB pieces, the announce URL of its own tracker on 127.0.0.1:TRACKER_PORT), seeds it on PEER_PORT
// and answers every announce with one compact peer, PEER_IP:PEER_PORT (the device's own address:
// libtransmission ignores loopback peers from a tracker). Prints "magnet LINK", then its state every 5 s, until
// SIGTERM. Its counters must not mix with nkos-torrent's (they share libtransmission's objects): run it with
// GCOV_PREFIX pointing elsewhere.

#include <libtransmission/announce-list.h>
#include <libtransmission/error.h>
#include <libtransmission/log.h>
#include <libtransmission/makemeta.h>
#include <libtransmission/quark.h>
#include <libtransmission/transmission.h>
#include <libtransmission/utils.h>
#include <libtransmission/variant.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

namespace {

std::atomic<bool> stop{false};

void tracker(int port, int peer, in_addr_t ip)
{
	int s = socket(AF_INET, SOCK_STREAM, 0);
	int one = 1;
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	sockaddr_in a{};
	a.sin_family = AF_INET;
	a.sin_port = htons(port);
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (bind(s, reinterpret_cast<sockaddr *>(&a), sizeof a) || listen(s, 8)) {
		std::perror("tracker");
		std::exit(1);
	}
	std::string body = "d8:intervali20e5:peers6:";
	body += std::string(reinterpret_cast<const char *>(&ip), 4);
	body += static_cast<char>(peer >> 8);
	body += static_cast<char>(peer & 0xff);
	body += "e";
	std::string reply = "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nContent-Length: " + std::to_string(body.size()) +
	                    "\r\n\r\n" + body;
	for (;;) {
		int c = accept(s, nullptr, nullptr);
		if (c < 0) continue;
		char buf[2048];
		(void)!read(c, buf, sizeof buf);
		(void)!write(c, reply.data(), reply.size());
		close(c);
	}
}

} // namespace

int main(int argc, char **argv)
{
	if (argc != 6) {
		std::fprintf(stderr, "usage: nkos-pgo-seed DATA_DIR STATE_DIR PEER_PORT TRACKER_PORT PEER_IP\n");
		return 2;
	}
	std::string data = argv[1], state = argv[2];
	int peer = std::atoi(argv[3]), port = std::atoi(argv[4]);
	std::signal(SIGTERM, [](int) { stop = true; });
	tr_lib_init();
	std::thread(tracker, port, peer, inet_addr(argv[5])).detach();

	tr_metainfo_builder builder{data};
	builder.set_piece_size(256 << 10);
	tr_announce_list announce;
	announce.add("http://127.0.0.1:" + std::to_string(port) + "/announce", 0);
	builder.set_announce_list(std::move(announce));
	if (auto err = builder.make_checksums().get(); err) {
		std::printf("error checksums: %s\n", std::string(err.message()).c_str());
		return 1;
	}
	std::string torrent = state + "/seed.torrent";
	if (!builder.save(torrent)) return 1;

	auto v = tr_variant::make_map();
	std::string parent = data.substr(0, data.rfind('/'));
	tr_variantDictAddStr(&v, TR_KEY_download_dir, parent);
	tr_variantDictAddBool(&v, TR_KEY_rpc_enabled, false);
	tr_variantDictAddBool(&v, TR_KEY_port_forwarding_enabled, false);
	tr_variantDictAddBool(&v, TR_KEY_lpd_enabled, false);
	tr_variantDictAddBool(&v, TR_KEY_dht_enabled, false);
	tr_variantDictAddBool(&v, TR_KEY_peer_port_random_on_start, false);
	tr_variantDictAddInt(&v, TR_KEY_peer_port, peer);
	tr_variantDictAddInt(&v, TR_KEY_message_level, TR_LOG_ERROR);
	tr_session *session = tr_sessionInit(state.c_str(), false, v);
	tr_ctor *ctor = tr_ctorNew(session);
	tr_error error;
	if (!tr_ctorSetMetainfoFromFile(ctor, torrent.c_str(), &error)) return 1;
	tr_ctorSetDownloadDir(ctor, TR_FORCE, parent.c_str());
	tr_torrent *tor = tr_torrentNew(ctor, nullptr);
	tr_ctorFree(ctor);
	if (!tor) return 1;
	tr_torrentVerify(tor);
	std::printf("magnet %s\n", tr_torrentGetMagnetLink(tor).c_str());
	std::fflush(stdout);
	while (!stop) {
		std::this_thread::sleep_for(std::chrono::seconds(5));
		const tr_stat *st = tr_torrentStat(tor);
		std::printf("seed: done %.3f peers %d up %llu\n", st->percentDone, st->peersConnected,
		            static_cast<unsigned long long>(st->uploadedEver));
		std::fflush(stdout);
	}
	tr_sessionClose(session);
	return 0;
}
