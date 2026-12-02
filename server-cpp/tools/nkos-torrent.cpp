// nkos-torrent STATE_DIR WORK_DIR UPLOAD_KBPS SOURCE: one BitTorrent download for the server's image transfers, on
// libtransmission. SOURCE is a magnet link or the path of a .torrent file. The server runs it as a child (nice 10,
// killed with the server) and talks to it over stdin and stdout, one line per message:
//
//   metadata PERCENT                  a magnet link's metadata, while it arrives
//   file INDEX LENGTH PATH            the torrent's files (PATH: the subpath in the torrent, control characters as ?)
//   files                             end of the list; then the server answers on stdin:
//   < start INDEX                     download file INDEX only
//   progress HAVE TOTAL DOWN UP PEERS  every second: verified bytes of that file, its length, B/s, connected peers
//   done PATH                         the file is complete and every piece verified; PATH is where it lies
//   error TEXT                        and the exit status is 1
//
// Nothing is written below WORK_DIR before the server's start: a magnet link's metadata is fetched with its download
// directory in STATE_DIR (the server puts it on a tmpfs), then the torrent is added again, paused, from the
// metainfo that arrived. The session uploads at most UPLOAD_KBPS while it downloads (peers expect it), forwards no
// router port (UPnP and NAT-PMP off), allocates no file space ahead and fetches the pieces in order (the image card
// may be exFAT, which has no sparse files) and stops at completion: no seeding.

#include <libtransmission/error.h>
#include <libtransmission/log.h>
#include <libtransmission/quark.h>
#include <libtransmission/transmission.h>
#include <libtransmission/utils.h>
#include <libtransmission/variant.h>

#include <chrono>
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

[[noreturn]] void fail(const std::string &text)
{
	say("error " + text);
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

tr_torrent *add(tr_session *session, const std::string &source, bool metainfo_file, bool paused, const char *dir)
{
	tr_ctor *ctor = tr_ctorNew(session);
	tr_error error;
	bool ok = metainfo_file ? tr_ctorSetMetainfoFromFile(ctor, source.c_str(), &error)
	                        : tr_ctorSetMetainfoFromMagnetLink(ctor, source.c_str(), &error);
	if (!ok) {
		tr_ctorFree(ctor);
		fail(std::string(metainfo_file ? "invalid torrent file: " : "invalid magnet link: ") + std::string(error.message()));
	}
	tr_ctorSetPaused(ctor, TR_FORCE, paused);
	tr_ctorSetDownloadDir(ctor, TR_FORCE, dir);
	tr_torrent *duplicate = nullptr;
	tr_torrent *tor = tr_torrentNew(ctor, &duplicate);
	tr_ctorFree(ctor);
	if (!tor) fail("the torrent could not be added");
	return tor;
}

void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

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
	tr_session *session = tr_sessionInit(state, false, settings(meta_dir, upload_kbps));

	std::string metainfo = magnet ? std::string() : source;
	if (magnet) {
		// The metadata arrives with the download directory on the tmpfs; libtransmission then keeps the metainfo
		// as a .torrent file in STATE_DIR, from which the torrent is added again below.
		tr_torrent *tor = add(session, source, false, false, meta_dir.c_str());
		int last = -1;
		while (!tr_torrentHasMetadata(tor)) {
			const tr_stat *st = tr_torrentStat(tor);
			if (st->error == TR_STAT_LOCAL_ERROR) fail(printable(st->errorString));
			int pct = static_cast<int>(st->metadataPercentComplete * 100);
			if (pct != last) say("metadata " + std::to_string(last = pct));
			sleep_ms(200);
		}
		metainfo = tr_torrentFilename(tor);
		tr_torrentRemove(tor, true, nullptr, nullptr);
		if (metainfo.empty()) fail("the metadata could not be kept");
	}

	tr_torrent *tor = add(session, metainfo, true, true, work.c_str());
	const auto count = static_cast<tr_file_index_t>(tr_torrentFileCount(tor));
	std::vector<tr_file_index_t> all(count);
	for (tr_file_index_t i = 0; i < count; i++) {
		all[i] = i;
		tr_file_view f = tr_torrentFile(tor, i);
		say("file " + std::to_string(i) + " " + std::to_string(f.length) + " " + printable(f.name));
	}
	say("files");

	char line[64];
	if (!std::fgets(line, sizeof line, stdin)) return 0;
	unsigned long index = 0;
	if (std::sscanf(line, "start %lu", &index) != 1 || index >= count) fail("bad command");
	auto file = static_cast<tr_file_index_t>(index);
	tr_torrentSetFileDLs(tor, all.data(), count, false);
	tr_torrentSetFileDLs(tor, &file, 1, true);
	tr_torrentStart(tor);

	for (;;) {
		sleep_ms(1000);
		const tr_stat *st = tr_torrentStat(tor);
		if (st->error == TR_STAT_LOCAL_ERROR) fail(printable(st->errorString));
		tr_file_view f = tr_torrentFile(tor, file);
		say("progress " + std::to_string(f.have) + " " + std::to_string(f.length) + " " +
		    std::to_string(static_cast<long long>(st->pieceDownloadSpeed_KBps * 1000)) + " " +
		    std::to_string(static_cast<long long>(st->pieceUploadSpeed_KBps * 1000)) + " " +
		    std::to_string(st->peersConnected));
		if (f.length > 0 && f.have == f.length && st->leftUntilDone == 0) break;
	}
	std::string path = tr_torrentFindFile(tor, file);
	tr_torrentStop(tor);
	tr_sessionClose(session, 3);
	if (path.empty()) fail("the completed file is missing");
	say("done " + path);
	return 0;
}
