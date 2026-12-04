// nkos-torrent STATE_DIR WORK_DIR UPLOAD_KBPS SOURCE: one BitTorrent download for the server's image transfers, on
// libtransmission. SOURCE is a magnet link or the path of a .torrent file. The server runs it as a child (nice 10,
// killed with the server) and talks to it over stdin and stdout, one line per message:
//
//   metadata PERCENT                  a magnet link's metadata, while it arrives
//   pieces SIZE                       the piece size (a piece at a file's edge is written into its neighbour too:
//                                     files not chosen lie in STATE_DIR/unwanted, on the server's tmpfs)
//   file INDEX LENGTH PATH            the torrent's files in order (PATH: the subpath in the torrent, control
//                                     characters as ?)
//   files                             end of the list; then the server answers on stdin:
//   < start INDEX...                  download these files only
//   < resume INDEX...                 first verify existing pieces on disk, then fetch what is missing
//   progress HAVE TOTAL DOWN UP PEERS  every second: verified bytes of those files, their length, B/s, connected peers
//                                     with a trailing "checking" while verifying the saved pieces on resume
//   peers CONNECTED SENDING SEEDS     when they change, from the metadata on: connected peers, those (and web seeds)
//                                     sending to us, the most seeders a tracker knows of (-1: none knows)
//   done INDEX PATH                   for each file once all are complete and every piece verified: where it lies
//   error TEXT                        a terminal error; exit status 1
//   retry TEXT                        a temporary failure; keep the checkpoint and exit with status 1
//
// Nothing is written below WORK_DIR before the server's start: a magnet link's metadata is fetched in a session of
// its own with the download directory in STATE_DIR (the server puts it on a tmpfs). The metainfo that arrived is
// copied to STATE_DIR/source.torrent for the server to save. A new session adds the torrent after the server
// selects files. Transmission hashes existing data before it starts requesting pieces. The session uploads
// at most UPLOAD_KBPS while it downloads (peers expect it), forwards no
// router port (UPnP and NAT-PMP off), allocates no file space ahead and fetches the pieces in order (the image card
// may be exFAT, which has no sparse files) and stops at completion: no seeding. The files not chosen, which only
// take the edges of the pieces they share with a chosen one, are created in STATE_DIR/unwanted (a tmpfs takes only
// the pages written; exFAT would fill such a file with zeros up to the write).

#include <libtransmission/error.h>
#include <libtransmission/log.h>
#include <libtransmission/quark.h>
#include <libtransmission/transmission.h>
#include <libtransmission/utils.h>
#include <libtransmission/variant.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {

void say(const std::string &line)
{
	std::fputs(line.c_str(), stdout);
	std::fputc('\n', stdout);
	std::fflush(stdout);
}

[[noreturn]] void fail(const std::string &text, bool retryable = false)
{
	say((retryable ? "retry " : "error ") + text);
	std::exit(1);
}

std::string printable(std::string_view s)
{
	std::string out(s);
	for (char &c : out)
		if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) c = '?';
	return out;
}

tr_variant settings(const std::string &download_dir, long upload_kbps)
{
	auto v = tr_variant::make_map();
	tr_variantDictAddStr(&v, TR_KEY_download_dir, download_dir);
	tr_variantDictAddBool(&v, TR_KEY_incomplete_dir_enabled, false);
	tr_variantDictAddBool(&v, TR_KEY_rename_partial_files, false);
	tr_variantDictAddInt(&v, TR_KEY_preallocation, 0);
	// In order: exFAT has no sparse files, so a piece far ahead makes the kernel write zeros up to it first.
	tr_variantDictAddBool(&v, TR_KEY_sequential_download, true);
	tr_variantDictAddBool(&v, TR_KEY_rpc_enabled, false);
	tr_variantDictAddBool(&v, TR_KEY_port_forwarding_enabled, false);
	tr_variantDictAddBool(&v, TR_KEY_peer_port_random_on_start, true);
	tr_variantDictAddBool(&v, TR_KEY_lpd_enabled, false);
	tr_variantDictAddBool(&v, TR_KEY_dht_enabled, true);
	tr_variantDictAddBool(&v, TR_KEY_pex_enabled, true);
	tr_variantDictAddBool(&v, TR_KEY_utp_enabled, true);
	tr_variantDictAddInt(&v, TR_KEY_encryption, TR_ENCRYPTION_PREFERRED);
	tr_variantDictAddInt(&v, TR_KEY_speed_limit_up, upload_kbps);
	tr_variantDictAddBool(&v, TR_KEY_speed_limit_up_enabled, true);
	tr_variantDictAddInt(&v, TR_KEY_peer_limit_global, 60);
	tr_variantDictAddInt(&v, TR_KEY_peer_limit_per_torrent, 60);
	tr_variantDictAddInt(&v, TR_KEY_cache_size_mib, 4);
	tr_variantDictAddBool(&v, TR_KEY_start_added_torrents, true);
	tr_variantDictAddBool(&v, TR_KEY_download_queue_enabled, false);
	tr_variantDictAddBool(&v, TR_KEY_ratio_limit_enabled, true);
	tr_variantDictAddReal(&v, TR_KEY_ratio_limit, 0.0);
	tr_variantDictAddInt(&v, TR_KEY_message_level, TR_LOG_ERROR);
	tr_variantDictAddInt(&v, TR_KEY_umask, 022);
	return v;
}

// A torrent from a magnet link, or from metainfo (the bytes of a .torrent file).
tr_ctor *make_ctor(tr_session *session, const std::string &source, bool metainfo, const char *dir)
{
	tr_ctor *ctor = tr_ctorNew(session);
	tr_error error;
	bool ok = metainfo ? tr_ctorSetMetainfo(ctor, source.data(), source.size(), &error)
	                   : tr_ctorSetMetainfoFromMagnetLink(ctor, source.c_str(), &error);
	if (!ok) {
		tr_ctorFree(ctor);
		fail(std::string(metainfo ? "invalid torrent file: " : "invalid magnet link: ") + std::string(error.message()));
	}
	tr_ctorSetPaused(ctor, TR_FORCE, false);
	tr_ctorSetDownloadDir(ctor, TR_FORCE, dir);
	return ctor;
}

tr_torrent *add(tr_ctor *ctor)
{
	tr_torrent *duplicate = nullptr;
	tr_torrent *tor = tr_torrentNew(ctor, &duplicate);
	tr_ctorFree(ctor);
	if (!tor) fail("the torrent could not be added");
	return tor;
}

void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// The peers line, when it differs from the last one said.
void say_peers(tr_torrent *tor, const tr_stat *st)
{
	static std::string last;
	int seeds = -1;
	for (std::size_t i = 0, n = tr_torrentTrackerCount(tor); i < n; i++)
		seeds = std::max(seeds, tr_torrentTracker(tor, i).seederCount);
	std::string line = "peers " + std::to_string(st->peersConnected) + " " +
	                   std::to_string(st->peersSendingToUs + st->webseedsSendingToUs) + " " + std::to_string(seeds);
	if (line != last) say(last = line);
}

std::string read_all(const std::string &path)
{
	std::ifstream in(path, std::ios::binary);
	return in ? std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()) : std::string();
}

} // namespace

int main(int argc, char **argv)
{
	if (argc != 5) {
		std::fputs("usage: nkos-torrent STATE_DIR WORK_DIR UPLOAD_KBPS SOURCE\n", stderr);
		return 2;
	}
	const std::string state = argv[1], work = argv[2], source = argv[4];
	const long upload_kbps = std::strtol(argv[3], nullptr, 10);
	const bool magnet = source.rfind("magnet:", 0) == 0;
	const std::string meta_dir = state + "/metadata";

	tr_lib_init();
	tr_logSetLevel(TR_LOG_ERROR);

	std::string metainfo;
	if (magnet) {
		tr_session *meta = tr_sessionInit(state, false, settings(meta_dir, upload_kbps));
		tr_torrent *tor = add(make_ctor(meta, source, false, meta_dir.c_str()));
		int last = -1;
		while (!tr_torrentHasMetadata(tor)) {
			const tr_stat *st = tr_torrentStat(tor);
			if (st->error == TR_STAT_LOCAL_ERROR) fail(printable(st->errorString), true);
			int pct = static_cast<int>(st->metadataPercentComplete * 100);
			if (pct != last) say("metadata " + std::to_string(last = pct));
			say_peers(tor, st);
			sleep_ms(200);
		}
		// The .torrent file libtransmission wrote once the metadata was complete, copied before anything removes it.
		for (int i = 0; i < 50 && metainfo.empty(); i++) {
			metainfo = read_all(tr_torrentFilename(tor));
			if (metainfo.empty()) sleep_ms(100);
		}
		tr_torrentRemove(tor, true, nullptr, nullptr);
		tr_sessionClose(meta, 3);
		if (metainfo.empty()) fail("missing torrent metadata");
		if (!tr_file_save(state + "/source.torrent", metainfo)) fail("the metadata could not be kept", true);
	} else {
		metainfo = read_all(source);
		if (metainfo.empty()) fail("the torrent file cannot be read");
	}

	tr_setUnwantedFilesDir((state + "/unwanted").c_str());
	auto config = settings(meta_dir, upload_kbps);
	tr_variantDictAddStr(&config, TR_KEY_torrent_added_verify_mode, "full");
	tr_session *session = tr_sessionInit(state, false, config);
	tr_ctor *ctor = make_ctor(session, metainfo, true, work.c_str());
	say("pieces " + std::to_string(tr_ctorPieceSize(ctor)));
	const auto count = tr_ctorFileCount(ctor);
	std::vector<tr_file_index_t> all(count);
	for (tr_file_index_t i = 0; i < count; i++) {
		all[i] = i;
		std::uint64_t length;
		const char *name = tr_ctorFileInfo(ctor, i, &length);
		say("file " + std::to_string(i) + " " + std::to_string(length) + " " + printable(name));
	}
	say("files");

	std::string line;
	for (int c; (c = std::fgetc(stdin)) != EOF && c != '\n';) line += static_cast<char>(c);
	if (line.empty()) return 0;
	const bool resume = line.starts_with("resume ");
	if (!resume && !line.starts_with("start ")) fail("bad command");
	std::vector<tr_file_index_t> chosen;
	for (const char *p = line.c_str() + (resume ? 7 : 6); *p;) {
		char *end = nullptr;
		unsigned long index = std::strtoul(p, &end, 10);
		if (end == p || index >= count) fail("bad command");
		chosen.push_back(static_cast<tr_file_index_t>(index));
		p = end;
		while (*p == ' ') p++;
	}
	if (chosen.empty()) fail("bad command");
	// Adding the torrent queues a hash check and starts peer requests once it finishes. Set the wanted mask
	// before adding so shared-piece neighbours are verified in the unwanted directory.
	tr_ctorSetFilesWanted(ctor, all.data(), count, false);
	tr_ctorSetFilesWanted(ctor, chosen.data(), static_cast<tr_file_index_t>(chosen.size()), true);
	tr_torrent *tor = add(ctor);

	for (;;) {
		sleep_ms(1000);
		const tr_stat *st = tr_torrentStat(tor);
		if (st->error == TR_STAT_LOCAL_ERROR) fail(printable(st->errorString), true);
		std::uint64_t have = 0, length = 0;
		for (auto i : chosen) {
			tr_file_view f = tr_torrentFile(tor, i);
			have += f.have;
			length += f.length;
		}
		const bool checking = st->activity == TR_STATUS_CHECK || st->activity == TR_STATUS_CHECK_WAIT;
		say("progress " + std::to_string(have) + " " + std::to_string(length) + " " +
		    std::to_string(static_cast<long long>(st->pieceDownloadSpeed_KBps * 1000)) + " " +
		    std::to_string(static_cast<long long>(st->pieceUploadSpeed_KBps * 1000)) + " " +
		    std::to_string(st->peersConnected) + (resume && checking ? " checking" : ""));
		say_peers(tor, st);
		if (!checking && length > 0 && have == length && st->leftUntilDone == 0) break;
	}
	std::vector<std::string> paths;
	for (auto i : chosen) paths.push_back(tr_torrentFindFile(tor, i));
	tr_torrentStop(tor);
	tr_sessionClose(session, 3);
	for (std::size_t k = 0; k < chosen.size(); k++) {
		if (paths[k].empty()) fail("a completed file is missing");
		say("done " + std::to_string(chosen[k]) + " " + paths[k]);
	}
	return 0;
}
