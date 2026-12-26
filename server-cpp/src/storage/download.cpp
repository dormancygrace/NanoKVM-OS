// Image transfers into /data, as the Go server's service/download: a download from an http(s) URL with the image's
// curl (OpenSSL with ChaCha20 preferred; a lost connection continues from the bytes on the card when the server
// named the file's version with a strong ETag, also after a server restart, from a checkpoint in /run), and a
// browser's upload of an image (multipart, streamed to the card, with an optional SHA-256 to check). One transfer
// at a time, also against the other services' uploads (the sentinel /run/nanokvm-transfer-in-progress); 128 MiB
// stay free. A finished transfer is renamed into place only when no drive has that name. An image packed as .gz, .xz
// or .zst is unpacked as it arrives (storage/unpack.hpp); a lost connection continues its download too, a server
// restart does not, since the decoder's state is gone.

#include "storage/internal.hpp"
#include "storage/storage.hpp"
#include "storage/unpack.hpp"

#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/base64.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "config/config.hpp"
#include "http/multipart.hpp"
#include "http/upload.hpp"

#include <glaze/glaze.hpp>
#include <openssl/evp.h>

#include <cctype>
#include <cerrno>
#include <climits>
#include <csignal>
#include <dirent.h>
#include <thread>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <format>
#include <map>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

namespace nkos::storage {

// --- SHA-256 ---

Sha256::Sha256() : ctx_(EVP_MD_CTX_new()) { EVP_DigestInit_ex(static_cast<EVP_MD_CTX *>(ctx_), EVP_sha256(), nullptr); }
Sha256::~Sha256() { EVP_MD_CTX_free(static_cast<EVP_MD_CTX *>(ctx_)); }
void Sha256::update(std::string_view data) { EVP_DigestUpdate(static_cast<EVP_MD_CTX *>(ctx_), data.data(), data.size()); }
std::string Sha256::digest()
{
	unsigned char out[32];
	unsigned int n = 0;
	EVP_DigestFinal_ex(static_cast<EVP_MD_CTX *>(ctx_), out, &n);
	return std::string(reinterpret_cast<char *>(out), n);
}
std::string Sha256::hex(std::string_view bytes)
{
	static const char digits[] = "0123456789abcdef";
	std::string out;
	for (unsigned char c : bytes) {
		out += digits[c >> 4];
		out += digits[c & 15];
	}
	return out;
}

FollowingSha256::FollowingSha256(int fd) : fd_(fd), thread_([this] { run(); }) {}

FollowingSha256::~FollowingSha256()
{
	stop_.fire();
	if (thread_.joinable()) thread_.join();
}

void FollowingSha256::run()
{
	// Behind the interactive work, as curl.
	::setpriority(PRIO_PROCESS, static_cast<id_t>(::gettid()), 10);
	std::vector<char> buf(256 << 10);
	for (std::int64_t at = 0; !stop_.fired();) {
		// In this order: what is there after the last write is the end.
		const bool whole = whole_.fired();
		struct stat st{};
		if (::fstat(fd_, &st) != 0) {
			error_ = Error::of(go::errno_text(errno));
			break;
		}
		const std::int64_t left = st.st_size - at;
		if (!whole && left < static_cast<std::int64_t>(buf.size())) {
			// Whole buffers only: short pieces cost the hash engine more than they bring.
			(void)stop_.wait_until(SteadyClock::now() + std::chrono::milliseconds(20));
			continue;
		}
		if (left <= 0) break;
		const ssize_t n = ::pread(fd_, buf.data(), buf.size(), at);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) {
			error_ = Error::of(n < 0 ? go::errno_text(errno) : "unexpected EOF");
			break;
		}
		hash_.update(std::string_view(buf.data(), static_cast<std::size_t>(n)));
		at += n;
	}
	ended_.fire();
}

Error FollowingSha256::digest(const std::function<bool()> &canceled, std::string &out)
{
	whole_.fire();
	while (!ended_.wait_until(SteadyClock::now() + std::chrono::milliseconds(100)))
		if (canceled()) return Error::of("context canceled", "canceled");
	if (!error_) out = hash_.digest();
	return error_;
}

// --- Policies ---

Error file_image_budget(int fd, std::int64_t &budget)
{
	struct statfs st{};
	if (::fstatfs(fd, &st) != 0) return Error::of("read free space: " + go::errno_text(errno));
	std::uint64_t available = static_cast<std::uint64_t>(st.f_bavail) * static_cast<std::uint64_t>(st.f_bsize);
	if (available <= image_free_reserve) return Error::of(err_image_space, "space");
	budget = static_cast<std::int64_t>(std::min<std::uint64_t>(available - image_free_reserve, INT64_MAX - 1));
	return {};
}

namespace {

Error budget_of(int fd, std::int64_t &budget)
{
	return image_write_budget ? image_write_budget(fd, budget) : file_image_budget(fd, budget);
}

bool valid_image_name(const std::string &s)
{
	if (s.empty()) return false;
	for (char c : s)
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'))
			return false;
	return true;
}

// strconv.ParseInt(s, 10, 64).
bool parse_int(std::string_view s, std::int64_t &v)
{
	bool negative = false;
	if (!s.empty() && (s[0] == '+' || s[0] == '-')) {
		negative = s[0] == '-';
		s.remove_prefix(1);
	}
	if (s.empty()) return false;
	std::uint64_t m = 0;
	for (char c : s) {
		if (c < '0' || c > '9') return false;
		if (m > (UINT64_MAX - 9) / 10) return false;
		m = m * 10 + static_cast<std::uint64_t>(c - '0');
	}
	if (m > (negative ? 9223372036854775808ull : 9223372036854775807ull)) return false;
	v = negative ? static_cast<std::int64_t>(0 - m) : static_cast<std::int64_t>(m);
	return true;
}

} // namespace

Error validate_image_filename(const std::string &filename)
{
	if (filename.empty()) return Error::of("no filename");
	if (go::base(filename) != filename || filename.find("..") != std::string::npos) return Error::of("invalid filename");
	std::string lower = go::to_lower(filename);
	if (!lower.ends_with(".iso") && !lower.ends_with(".img")) return Error::of("only .iso or .img files allowed");
	if (!valid_image_name(filename)) return Error::of("invalid filename");
	return {};
}

Error validate_raw_image_size(std::int64_t size)
{
	if (size < 512 || size % 512 != 0) return Error::of("raw disk image must contain complete 512-byte sectors");
	return {};
}

namespace {

// ISO and UDF volume recognition sequences start at sector 16; pure UDF has no CD001 descriptor, NSR02/NSR03 after
// BEA01 tells it.
bool optical_image(int fd)
{
	bool udf = false;
	for (int i = 0; i < 32; i++) {
		char id[5];
		if (::pread(fd, id, 5, 0x8001 + i * 2048) != 5) return false;
		std::string_view v(id, 5);
		if (v == "CD001") return true;
		if (v == "BEA01") udf = true;
		else if (v == "NSR02" || v == "NSR03") return udf;
		else if (v != "BOOT2" && v != "CDW02") return false;
	}
	return false;
}

} // namespace

Error validate_uploaded_image(const std::string &path, const std::string &name)
{
	int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) return Error::path("open", path, errno);
	Error err;
	if (go::equal_fold(go::ext(name), ".img")) {
		struct stat st{};
		if (::fstat(fd, &st) != 0) err = Error::path("stat", path, errno);
		else err = validate_raw_image_size(st.st_size);
	} else if (!optical_image(fd)) {
		err = Error::of("file is not an ISO 9660 or UDF optical image");
	}
	::close(fd);
	return err;
}

bool image_transfer_temp(const std::string &name)
{
	for (const char *prefix : {".nanokvm-upload-", ".nanokvm-download-"}) {
		if (!name.starts_with(prefix)) continue;
		std::string digits = name.substr(std::strlen(prefix));
		if (digits.empty() || digits.find_first_not_of("0123456789") != std::string::npos) continue;
		std::int64_t v;
		if (digits.size() <= 19 && parse_int(digits, v) && v <= 4294967295ll) return true;
		// More digits than fit: ParseUint fails unless they are leading zeros of a 32-bit value.
		auto first = digits.find_first_not_of('0');
		std::string significant = first == std::string::npos ? "0" : digits.substr(first);
		if (significant.size() <= 10 && parse_int(significant, v) && v <= 4294967295ll) return true;
	}
	return false;
}

Error parse_sha256(const std::string &value_, std::optional<std::string> &sum)
{
	std::string value = go::trim_space(value_);
	sum.reset();
	if (value.empty()) return {};
	if (value.size() != 64) return Error::of("invalid sha256sum");
	std::string out;
	for (std::size_t i = 0; i < 64; i += 2) {
		auto h = [](char c) -> int {
			if (c >= '0' && c <= '9') return c - '0';
			if (c >= 'a' && c <= 'f') return c - 'a' + 10;
			if (c >= 'A' && c <= 'F') return c - 'A' + 10;
			return -1;
		};
		int a = h(value[i]), b = h(value[i + 1]);
		if (a < 0 || b < 0) return Error::of("invalid sha256sum");
		out += static_cast<char>(a << 4 | b);
	}
	sum = out;
	return {};
}

bool strong_etag(const std::string &s)
{
	return s.size() >= 2 && s.front() == '"' && s.back() == '"' && s.find_first_of("\r\n") == std::string::npos;
}

std::string image_resume_json(const ImageResume &job)
{
	std::string out = "{\"url\":" + gojson::quote(job.url) + ",\"path\":" + gojson::quote(job.path) + ",\"filename\":" +
	                  gojson::quote(job.filename);
	if (!job.sha256.empty()) out += ",\"sha256\":" + gojson::quote(job.sha256);
	return out + ",\"etag\":" + gojson::quote(job.etag) + ",\"total\":" + std::to_string(job.total) + "}\n";
}

Error save_image_resume(const std::string &path, const ImageResume &job)
{
	int fd;
	std::string temp;
	if (auto e = go::create_temp(go::dir(path), ".nanokvm-resume-*", fd, temp)) return e;
	std::string data = image_resume_json(job);
	Error err;
	if (::write(fd, data.data(), data.size()) != static_cast<ssize_t>(data.size())) err = Error::path("write", temp, errno);
	if (::close(fd) != 0 && !err) err = Error::path("close", temp, errno);
	if (!err) err = go::rename(temp, path);
	::unlink(temp.c_str());
	return err;
}

namespace {

struct ResumeJson {
	std::optional<std::string> url, path, filename, sha256, etag;
	std::optional<std::int64_t> total;
};

} // namespace

} // namespace nkos::storage

template <>
struct glz::meta<nkos::storage::ResumeJson> {
	using T = nkos::storage::ResumeJson;
	static constexpr auto value = object("url", &T::url, "path", &T::path, "filename", &T::filename, "sha256", &T::sha256,
	                                     "etag", &T::etag, "total", &T::total);
};

namespace nkos::storage {

Error load_image_resume(const std::string &path, ImageResume &job)
{
	int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) return Error::path("open", path, errno);
	std::string data;
	char buf[4096];
	while (data.size() < 16384) {
		ssize_t n = ::read(fd, buf, std::min<std::size_t>(sizeof buf, 16384 - data.size()));
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		data.append(buf, static_cast<std::size_t>(n));
	}
	::close(fd);
	ResumeJson j;
	auto a = data.find_first_not_of(" \t\r\n");
	// json.Decoder: nothing at all is EOF.
	if (a == std::string::npos) return Error::of("EOF");
	if (data[a] != '{') return Error::of("invalid saved download");
	// The encoder ends the object with a newline; what follows it is not read.
	auto end = data.rfind('}');
	if (end == std::string::npos || glz::read<glz::opts{.error_on_unknown_keys = false}>(j, data.substr(0, end + 1)))
		return Error::of("invalid saved download");
	job = {j.url.value_or(""), j.path.value_or(""), j.filename.value_or(""), j.sha256.value_or(""), j.etag.value_or(""),
	       j.total.value_or(0)};
	auto u = go::parse_url(job.url);
	if (!u || (u->scheme != "http" && u->scheme != "https") || u->host.empty()) return Error::of("invalid saved download URL");
	std::string base = go::base(job.path);
	if (go::dir(job.path) != image_directory || !base.starts_with(".nanokvm-download-") || !image_transfer_temp(base) ||
	    go::clean(job.path) != job.path)
		return Error::of("invalid saved partial image path");
	// A job saved by an earlier version follows the policy of a new download.
	if (validate_image_filename(job.filename)) return Error::of("invalid saved image filename");
	std::optional<std::string> sum;
	if (auto e = parse_sha256(job.sha256, sum)) return e;
	if (!strong_etag(job.etag) || job.total <= 0) return Error::of("missing saved image validator");
	return {};
}

namespace {

// fmt.Sscanf(value, "bytes %d-%d/%d", ...): three integers, leading spaces before each skipped.
bool scan_content_range(std::string_view v, std::int64_t &start, std::int64_t &end, std::int64_t &total)
{
	if (!v.starts_with("bytes")) return false;
	v.remove_prefix(5);
	auto number = [&](std::int64_t &out) {
		while (!v.empty() && (v[0] == ' ' || v[0] == '\t')) v.remove_prefix(1);
		std::size_t n = 0;
		if (n < v.size() && (v[n] == '+' || v[n] == '-')) n++;
		std::size_t digits_start = n;
		while (n < v.size() && v[n] >= '0' && v[n] <= '9') n++;
		if (n == digits_start) return false;
		if (!parse_int(v.substr(0, n), out)) return false;
		v.remove_prefix(n);
		return true;
	};
	auto literal = [&](char c) {
		if (v.empty() || v[0] != c) return false;
		v.remove_prefix(1);
		return true;
	};
	return number(start) && literal('-') && number(end) && literal('/') && number(total);
}

} // namespace

ImageHeaders parse_image_headers(std::string_view data)
{
	ImageHeaders meta;
	data = data.substr(0, 1 << 20);
	for (std::size_t at = 0; at < data.size();) {
		auto nl = data.find('\n', at);
		// bufio.Scanner: a line longer than 64 KiB stops the scan; a final line without a newline counts.
		std::size_t len = (nl == std::string_view::npos ? data.size() : nl) - at;
		if (len > 64 * 1024) break;
		std::string_view line = data.substr(at, len);
		if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
		at = nl == std::string_view::npos ? data.size() : nl + 1;
		if (line.starts_with("HTTP/")) {
			meta = {};
			auto f = go::fields(line);
			if (f.size() > 1) {
				std::int64_t v = 0;
				meta.status = parse_int(f[1], v) && v >= INT_MIN && v <= INT_MAX ? static_cast<int>(v) : 0;
			}
			continue;
		}
		auto colon = line.find(':');
		if (colon == std::string_view::npos) continue;
		std::string key = go::to_lower(line.substr(0, colon));
		std::string value = go::trim_space(line.substr(colon + 1));
		if (key == "etag") {
			meta.etag = value;
		} else if (key == "content-length") {
			std::int64_t n;
			if (parse_int(value, n) && n >= 0) meta.length = n;
		} else if (key == "content-range") {
			std::int64_t s, e, t;
			if (scan_content_range(value, s, e, t) && s >= 0 && e >= s && t > e) {
				meta.start = s;
				meta.total = t;
			}
		}
	}
	return meta;
}

ImageHeaders read_image_headers(const std::string &path)
{
	std::string data;
	if (go::read_file(path, data)) return {};
	return parse_image_headers(data);
}

std::vector<std::string> curl_image_args(const std::string &url, const std::string &headers, bool prefer_chacha)
{
	std::vector<std::string> args{"--disable", "--silent", "--show-error", "--fail", "--globoff", "--location", "--max-redirs", "10",
	                              "--connect-timeout", "10", "--speed-limit", "1", "--speed-time", "60",
	                              "--proto", "=http,https", "--proto-redir", "=http,https", "--tlsv1.2", "--dump-header", headers};
	if (go::to_lower(url).starts_with("https:")) {
		args.push_back("--proto-redir");
		args.push_back("=https");
	}
	if (prefer_chacha) {
		for (const char *a : {"--tls13-ciphers", "TLS_CHACHA20_POLY1305_SHA256", "--ciphers",
		                      "ECDHE-RSA-CHACHA20-POLY1305:ECDHE-ECDSA-CHACHA20-POLY1305"})
			args.push_back(a);
	}
	args.push_back("--url");
	args.push_back(url);
	return args;
}

bool curl_lost_connection(int code)
{
	switch (code) {
	case 6: case 7: case 18: case 28: case 35: case 52: case 56: case 92:
		return true;
	default:
		return false;
	}
}

std::string TransferProgress::percentage() const
{
	if (total <= 0) return {};
	double percent = static_cast<double>(bytes) / static_cast<double>(total) * 100;
	percent = std::clamp(percent, 0.0, 100.0);
	return std::format("{:.2f}%", percent);
}

TransferMeter::TransferMeter(std::int64_t offset, SteadyClock::time_point now) : previous_bytes_(offset), previous_time_(now) {}

TransferProgress TransferMeter::sample(std::int64_t bytes, std::int64_t total, SteadyClock::time_point now)
{
	std::lock_guard lock(mu_);
	double speed = 0;
	double elapsed = std::chrono::duration<double>(now - previous_time_).count();
	if (elapsed > 0 && bytes >= previous_bytes_) speed = static_cast<double>(bytes - previous_bytes_) / elapsed;
	previous_bytes_ = bytes;
	previous_time_ = now;
	return {bytes, total < 0 ? 0 : total, speed};
}

// --- The service ---

namespace {

const char *err_in_progress = "download in progress";
const char *err_sha_mismatch = "sha256 mismatch";

// An image a torrent offers: its index among the torrent's files, its path there, the name it gets in the image
// directory, its size.
// A torrent's swarm as the helper last saw it: connected peers, those sending to us (web seeds included), the most
// seeders a tracker knows of (-1: unknown).
struct TorrentPeers {
	int connected = 0, sending = 0, seeds = -1;
};

struct TorrentChoice {
	std::size_t index = 0;
	std::string path, name;
	std::int64_t size = 0;
};

// POST /api/download/torrent/select: indices of the status's choices.
struct TorrentSelection {
	std::vector<std::size_t> files;
};

struct DownloadService {
	std::mutex mu;
	std::shared_ptr<Context> cancel;
	std::shared_ptr<Event> done;
	std::string upload_id;  // the page's name for the running upload; empty for a download, or a client without one
	std::string status = "idle", file, percentage, error;
	TransferProgress progress;
	bool torrent = false;  // the running download is a BitTorrent one
	bool metadata = false;  // a torrent before its list of files: a magnet link's metadata is being fetched
	TorrentPeers peers;
	// A torrent with several images waits for the administrator's choice: the images offered, and the indices
	// chosen with the event that hands them over. single: one image only (a SHA-256 to check was given).
	std::vector<TorrentChoice> choices;
	std::vector<std::size_t> chosen;
	std::shared_ptr<Event> choice_made;
	bool single = false;
};
DownloadService &downloads()
{
	static DownloadService s;
	return s;
}

std::shared_ptr<Event> begin_download(const std::string &file, std::shared_ptr<Context> cancel, Error &err,
                                      const std::string &upload_id = {})
{
	auto &s = downloads();
	std::lock_guard lock(s.mu);
	if (s.done) {
		err = Error::of(err_in_progress);
		return nullptr;
	}
	int fd = ::open(transfer_sentinel_path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
	if (fd < 0) {
		err = errno == EEXIST ? Error::of(err_in_progress)
		                      : Error::of("acquire transfer lock failed: " + go::path_error("open", transfer_sentinel_path, errno));
		return nullptr;
	}
	if (::close(fd) != 0) {
		::unlink(transfer_sentinel_path.c_str());
		err = Error::of("close transfer lock failed: " + go::path_error("close", transfer_sentinel_path, errno));
		return nullptr;
	}
	auto done = std::make_shared<Event>();
	s.cancel = std::move(cancel);
	s.done = done;
	s.upload_id = upload_id;
	s.status = "in_progress";
	s.file = file;
	s.error.clear();
	s.percentage.clear();
	s.progress = {};
	s.torrent = false;
	s.metadata = false;
	s.peers = {};
	s.choices.clear();
	s.chosen.clear();
	s.choice_made = nullptr;
	s.single = false;
	return done;
}

void set_download_torrent(const std::shared_ptr<Event> &done)
{
	auto &s = downloads();
	std::lock_guard lock(s.mu);
	if (s.done == done) s.torrent = s.metadata = true;
}

void set_torrent_peers(const std::shared_ptr<Event> &done, const TorrentPeers &peers)
{
	auto &s = downloads();
	std::lock_guard lock(s.mu);
	if (s.done == done) s.peers = peers;
}

void set_torrent_files_known(const std::shared_ptr<Event> &done)
{
	auto &s = downloads();
	std::lock_guard lock(s.mu);
	if (s.done == done) s.metadata = false;
}

void set_download_file(const std::shared_ptr<Event> &done, const std::string &file)
{
	auto &s = downloads();
	std::lock_guard lock(s.mu);
	if (s.done == done) s.file = file;
}

void set_download_progress(const std::shared_ptr<Event> &done, const TransferProgress &p)
{
	auto &s = downloads();
	std::lock_guard lock(s.mu);
	if (s.done == done) {
		s.percentage = p.percentage();
		s.progress = p;
	}
}

void finish_download(const std::shared_ptr<Event> &done, const std::string &status, const std::string &error = {})
{
	auto &s = downloads();
	{
		std::lock_guard lock(s.mu);
		if (s.done != done) return;
		s.cancel = nullptr;
		s.done = nullptr;
		s.upload_id.clear();
		s.status = status;
		s.error = status == "failed" ? error : std::string();
		s.file.clear();
		s.percentage.clear();
		s.progress = {};
		s.torrent = false;
		s.metadata = false;
		s.peers = {};
		s.choices.clear();
		s.chosen.clear();
		s.choice_made = nullptr;
		s.single = false;
		::unlink(transfer_sentinel_path.c_str());
	}
	done->fire();
}

std::string status_json(const std::string &status, const std::string &file, const std::string &percentage,
                        const TransferProgress &p = {}, const std::string &error = {}, bool torrent = false,
                        const std::vector<TorrentChoice> &choices = {},
                        bool metadata = false, const TorrentPeers &peers = {})
{
	std::string offered;
	for (const auto &c : choices)
		offered += std::string(offered.empty() ? "" : ",") + "{\"index\":" + std::to_string(c.index) +
		           ",\"path\":" + gojson::quote(c.path) + ",\"name\":" + gojson::quote(c.name) +
		           ",\"size\":" + std::to_string(c.size) + "}";
	return "{\"downloadedBytes\":" + std::to_string(p.bytes) + ",\"totalBytes\":" + std::to_string(p.total) +
	       ",\"bytesPerSecond\":" + go::json_float(p.bytes_per_second) + ",\"status\":" + gojson::quote(status) +
	       ",\"file\":" + gojson::quote(file) + ",\"percentage\":" + gojson::quote(percentage) +
	       ",\"error\":" + gojson::quote(error) + ",\"torrent\":" + (torrent ? "true" : "false") +
	       ",\"metadata\":" + (metadata ? "true" : "false") +
	       (p.verifying ? ",\"verifying\":true" : "") +
	       (torrent ? ",\"peers\":{\"connected\":" + std::to_string(peers.connected) + ",\"sending\":" +
	                      std::to_string(peers.sending) + ",\"seeds\":" + std::to_string(peers.seeds) + "}"
	                : std::string()) +
	       ",\"choices\":[" + offered + "]}";
}

Error install(const std::function<bool()> &canceled, const std::string &temp, const std::string &filename)
{
	if (auto e = validate_image_filename(filename)) return e;
	// utils.JoinWithin: the name stays strictly inside the directory.
	std::string dir = go::clean(image_directory), dest = go::clean(dir + "/" + filename);
	if (!dest.starts_with(dir + "/")) return Error::of("path is outside its directory");
	return install_image(canceled, temp, dest);
}

// The curl child of one attempt: its standard output is the image (or a pipe when the bytes are unpacked here).
struct Child {
	pid_t pid = -1;
	int pipe = -1;
};

Child spawn_curl(const std::vector<std::string> &args, int out_fd, bool piped)
{
	std::vector<std::string> argv{image_curl_path};
	argv.insert(argv.end(), args.begin(), args.end());
	std::vector<char *> raw;
	for (auto &a : argv) raw.push_back(a.data());
	raw.push_back(nullptr);
	int fds[2] = {-1, -1};
	if (piped && ::pipe2(fds, O_CLOEXEC) != 0) return {};
	int null = ::open("/dev/null", O_RDWR | O_CLOEXEC);
	pid_t parent = ::getpid();
	pid_t pid = ::fork();
	if (pid == 0) {
		process::cloexec_inherited();
		int out = piped ? fds[1] : out_fd;
		// Kill the transfer when the server goes; nice 10 keeps the card writes behind the interactive work.
		::prctl(PR_SET_PDEATHSIG, SIGKILL);
		if (::getppid() != parent) ::_exit(127);
		::setpriority(PRIO_PROCESS, 0, 10);
		if (::dup2(null, 0) < 0 || ::dup2(out, 1) < 0 || ::dup2(null, 2) < 0) ::_exit(127);
		::execv(raw[0], raw.data());
		::_exit(127);
	}
	if (null >= 0) ::close(null);
	if (piped) ::close(fds[1]);
	if (pid < 0) {
		if (piped) ::close(fds[0]);
		return {};
	}
	return {pid, piped ? fds[0] : -1};
}

Error write_all(int fd, std::string_view data)
{
	while (!data.empty()) {
		ssize_t n = ::write(fd, data.data(), data.size());
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) return Error{go::errno_text(n < 0 ? errno : EIO), n < 0 ? errno : EIO, {}};
		data.remove_prefix(static_cast<std::size_t>(n));
	}
	return {};
}

// A download into dst from its current offset; resume (with the checkpoint) lets a lost connection continue. With
// unpack dst gets the unpacked image; the checksum and the offsets are those of the file as it is sent, and the
// checkpoint stays in memory.
Error curl_transfer(const std::shared_ptr<Context> &ctx, const std::string &url, int dst,
                    const std::optional<std::string> &expected, std::function<void(const TransferProgress &)> progress,
                    ImageResume *resume, Unpacker *unpack = nullptr)
{
	// A piece as sent can unpack to hundreds of MiB: a cancel ends it in between.
	const Unpacker::Write unpacked = [ctx, dst](std::string_view data) {
		return ctx->canceled() ? Error::of("context canceled", "canceled") : write_all(dst, data);
	};
	std::atomic<std::int64_t> received{0};  // with unpack
	auto checkpoint = [&] {
		if (!unpack) (void)save_image_resume(image_resume_path, *resume);
	};
	off_t start = ::lseek(dst, 0, SEEK_CUR);
	if (start < 0) return Error{go::errno_text(errno), errno, {}};
	std::int64_t offset = start;
	std::mutex resume_mu;
	if (offset > 0 && (!resume || !strong_etag(resume->etag) || resume->total <= offset))
		return Error::of("partial image has no valid resume validator");
	int hfd;
	std::string header_path;
	if (auto e = go::create_temp("", "nanokvm-image-headers-*", hfd, header_path)) return e;
	::close(hfd);
	struct Remove {
		std::string path;
		~Remove() { ::unlink(path.c_str()); }
	} remove_headers{header_path};
	Sha256 hasher;  // with unpack: of the file as sent
	std::optional<FollowingSha256> follower;
	if (expected && !unpack) follower.emplace(dst);
	TransferMeter meter(offset);
	bool prefer_chacha = true;
	int idle = 0;
	for (;;) {
		// Free space changes while a transfer waits: the budget is for the rest.
		std::int64_t budget = 0;
		if (auto e = budget_of(dst, budget)) return e;
		if (offset > 0 && resume->total - offset > budget) return Error::of(err_image_space, "space");
		if (::truncate(header_path.c_str(), 0) != 0) return Error::path("truncate", header_path, errno);
		auto args = curl_image_args(url, header_path, prefer_chacha);
		args.push_back("--max-filesize");
		args.push_back(std::to_string(budget));
		if (offset > 0) {
			args.push_back("--continue-at");
			args.push_back(std::to_string(offset));
			args.push_back("--header");
			args.push_back("If-Range: " + resume->etag);
		}
		// One watcher per attempt: it reads the headers and fills resume, which the loop touches only between
		// attempts.
		Event stop_watch;
		std::int64_t attempt_offset = offset;
		std::thread watcher([&] {
			while (!stop_watch.wait_until(SteadyClock::now() + std::chrono::seconds(1))) {
				ImageHeaders meta = read_image_headers(header_path);
				std::int64_t total = meta.length;
				{
					std::lock_guard lock(resume_mu);
					if (attempt_offset > 0) {
						total = resume->total;
					} else if (resume && meta.status == 200 && strong_etag(meta.etag) && meta.length > 0 && resume->etag.empty()) {
						resume->etag = meta.etag;
						resume->total = meta.length;
						checkpoint();
					}
				}
				struct stat st{};
				if (::fstat(dst, &st) == 0 && progress)
					progress(meter.sample(unpack ? received.load() : st.st_size, total, SteadyClock::now()));
			}
		});
		Child child = spawn_curl(args, dst, unpack != nullptr);
		Error unpack_error;
		int status = 0;
		bool started = child.pid > 0;
		if (started) {
			// A cancel kills curl; only before it is reaped, when its number cannot belong to another process.
			auto reaped = std::make_shared<std::pair<std::mutex, bool>>();
			std::uint64_t kill_hook = ctx->on_cancel([pid = child.pid, reaped] {
				std::lock_guard lock(reaped->first);
				if (!reaped->second) ::kill(pid, SIGKILL);
			});
			if (child.pipe >= 0) {
				std::vector<char> buf(256 << 10);
				for (;;) {
					ssize_t n = ::read(child.pipe, buf.data(), buf.size());
					if (n < 0 && errno == EINTR) continue;
					if (n <= 0) break;
					std::string_view chunk(buf.data(), static_cast<std::size_t>(n));
					if ((unpack_error = unpack->feed(chunk, unpacked))) break;
					received += n;
					if (expected) hasher.update(chunk);
				}
				::close(child.pipe);
			}
			siginfo_t info{};
			while (::waitid(P_PID, static_cast<id_t>(child.pid), &info, WEXITED | WNOWAIT) < 0 && errno == EINTR) {
			}
			{
				std::lock_guard lock(reaped->first);
				reaped->second = true;
			}
			while (::waitpid(child.pid, &status, 0) < 0 && errno == EINTR) {
			}
			ctx->stop(kill_hook);
		}
		stop_watch.fire();
		watcher.join();
		if (ctx->canceled()) return Error::of("context canceled", "canceled");
		ImageHeaders meta = read_image_headers(header_path);
		// What a resumed answer must be before its bytes belong to the image.
		bool continues = offset == 0 || (meta.status == 206 && meta.start == offset && meta.total == resume->total &&
		                                 meta.etag == resume->etag);
		struct stat st{};
		bool stat_ok = ::fstat(dst, &st) == 0;
		int stat_errno = stat_ok ? 0 : errno;
		if (unpack_error) return continues ? unpack_error : Error::of("download resume response does not match partial image");
		bool exited = started && WIFEXITED(status);
		int exit_code = exited ? WEXITSTATUS(status) : -1;
		bool success = started && exited && exit_code == 0;
		if (success) {
			if (offset == 0 && meta.status != 200) return Error::of("download response status " + std::to_string(meta.status));
			if (!continues) return Error::of("download resume response does not match partial image");
			if (!stat_ok) return Error{go::errno_text(stat_errno), stat_errno, {}};
			if (offset > 0 && (unpack ? received.load() : st.st_size) != resume->total) return Error::of("incomplete resumed image");
			if (expected) {
				std::string got;
				if (!follower) got = hasher.digest();
				else if (auto e = follower->digest([&] { return ctx->canceled(); }, got)) return e;
				if (got != *expected) return Error::of(err_sha_mismatch, "sha256");
			}
			return unpack ? unpack->finish(unpacked) : Error{};
		}
		std::string why;
		if (!started) why = "fork/exec " + image_curl_path + ": " + go::errno_text(ENOENT);
		else why = go::exit_text(exit_code, exited ? 0 : WTERMSIG(status));
		Error failed = Error::of("image transfer failed: " + why);
		if (!started || !exited || !stat_ok) return failed;
		if (exit_code == 63) return Error::of(err_image_space, "space");
		std::int64_t size = unpack ? received.load() : st.st_size;
		// A server may offer only AES: a negotiation failure before any body byte is retried with OpenSSL's
		// verified default suites. Never a certificate failure, never a restarted answer onto a partial image.
		if (prefer_chacha && exit_code == 35 && size == offset) {
			prefer_chacha = false;
			continue;
		}
		// A lost connection continues from what is on the card when the server named the version it was sending.
		if (!curl_lost_connection(exit_code) || size == 0 || !resume) return failed;
		if (size > offset) {
			if (!continues) return Error::of("download resume response does not match partial image");
			if (offset == 0) {
				if (meta.status != 200 || !strong_etag(meta.etag) || meta.length <= size) return failed;
				std::lock_guard lock(resume_mu);
				resume->etag = meta.etag;
				resume->total = meta.length;
				checkpoint();
			}
			if (size >= resume->total) return failed;
			offset = size;
			idle = 0;
		} else if (++idle >= image_retry_limit) {
			return failed;
		}
		auto delay = std::min(image_retry_delay * (1 << idle), image_retry_delay * 30);
		auto woken = std::make_shared<Event>();
		std::uint64_t wake = ctx->on_cancel([woken] { woken->fire(); });
		woken->wait_until(SteadyClock::now() + delay);
		ctx->stop(wake);
		if (ctx->canceled()) return Error::of("context canceled", "canceled");
	}
}

void complete_image_download(const std::shared_ptr<Event> &done, const Error &err)
{
	std::string status = "success";
	if (err.tag == "canceled") status = "idle";
	else if (err.tag == "sha256") status = "checksum_failed";
	else if (err) {
		status = "failed";
		log::error("Failed to download image: {}", err.text);
	}
	finish_download(done, status, err.text);
}

void download_remote_image(const std::shared_ptr<Context> &ctx, const std::shared_ptr<Event> &done, const std::string &url,
                           const std::optional<std::string> &expected, const std::string &filename, bool packed)
{
	int fd;
	std::string temp;
	if (auto e = go::create_temp(image_directory, ".nanokvm-download-*", fd, temp))
		return complete_image_download(done, Error::of("create temporary image failed: " + e.text));
	ImageResume job{url, temp, filename, expected ? Sha256::hex(*expected) : "", "", 0};
	std::unique_ptr<Unpacker> unpack;
	Error err;
	if (packed) {
		std::int64_t budget = 0;
		if (!(err = budget_of(fd, budget))) unpack = std::make_unique<Unpacker>(budget);
	} else {
		// A checkpoint is optional for downloading, but required for resumption.
		(void)save_image_resume(image_resume_path, job);
	}
	if (!err)
		err = curl_transfer(ctx, url, fd, expected, [done](const TransferProgress &p) { set_download_progress(done, p); }, &job,
		                    unpack.get());
	::unlink(image_resume_path.c_str());
	if (!err && !ctx->canceled() && ::fsync(fd) != 0) err = Error::path("sync", temp, errno);
	int close_errno = ::close(fd) == 0 ? 0 : errno;
	if (ctx->canceled()) err = Error::of("context canceled", "canceled");
	else if (!err && close_errno) err = Error::of("close downloaded image failed: " + go::path_error("close", temp, close_errno));
	if (!err) err = validate_uploaded_image(temp, filename);
	if (!err) {
		err = install([ctx] { return ctx->canceled(); }, temp, filename);
		if (err && ctx->canceled()) err = Error::of("context canceled", "canceled");
		else if (err) err = Error::of("install downloaded image failed: " + err.text, err.tag);
	}
	::unlink(temp.c_str());
	if (err.tag == "canceled") log::debug("Image download canceled");
	complete_image_download(done, err);
}

bool json_request(const http::Request &req) { return json_content_type(req.header("content-type")); }

// --- POST /api/download/file ---

class ImageUpload : public http::BodySink, public std::enable_shared_from_this<ImageUpload> {
public:
	ImageUpload(std::uint64_t id, std::vector<std::pair<std::string, std::string>> headers, std::shared_ptr<Event> done,
	            std::optional<std::string> expected, std::int64_t content_length, std::int64_t request_limit)
		: id_(id), headers_(std::move(headers)), done_(std::move(done)), expected_(std::move(expected)),
		  content_length_(content_length), request_limit_(request_limit)
	{
	}

	bool init(std::string_view content_type)
	{
		std::weak_ptr<ImageUpload> weak = weak_from_this();
		auto stream = http::MultipartStream::make(content_type, {
			[weak](const std::string &name, const std::optional<std::string> &filename) {
				auto self = weak.lock();
				return self && self->begin_part(name, filename);
			},
			[weak](std::string_view data) {
				auto self = weak.lock();
				return self && self->part_data(data);
			},
			[weak](std::size_t, std::size_t) {
				auto self = weak.lock();
				return self && self->end_part();
			}});
		if (!stream) return false;
		stream_ = std::move(*stream);
		return true;
	}

	void data(std::string_view chunk) override
	{
		if (answered_ || file_done_) return;
		body_ += static_cast<std::int64_t>(chunk.size());
		if (body_ > request_limit_) {
			// http.MaxBytesReader: within the file's part a copy error, elsewhere a part that cannot be read.
			std::size_t keep = chunk.size() - static_cast<std::size_t>(body_ - request_limit_);
			if (keep) feed(chunk.substr(0, keep));
			if (answered_ || file_done_) return;
			return fail(in_file_ ? "http: request body too large" : "failed to read part");
		}
		feed(chunk);
	}

	void end(http::Request &) override
	{
		if (answered_ || file_done_) return;
		if (!stream_->finish()) return fail(in_file_ ? "unexpected EOF" : "failed to read part");
		fail("file is required");
	}

	// POST /api/download/image/cancel, any thread. While the card is behind, the request is held and HTTP/1 does not
	// show that its client went away.
	void cancel()
	{
		canceled_ = true;
		loop::post([self = shared_from_this()] { self->aborted(); });
	}

	void aborted() override
	{
		canceled_ = true;
		if (answered_) return;
		answered_ = true;
		stop_ticker();
		if (writer_) writer_->abort();
		auto self = shared_from_this();
		loop::blocking([self] { self->answer("idle", Error::of("upload canceled")); });
	}

	// All of the body is here, but the image is not published yet.
	void left() override { aborted(); }

private:
	void feed(std::string_view chunk)
	{
		if (!stream_->feed(chunk) && !answered_ && !file_done_) fail(in_file_ ? "unexpected EOF" : "failed to read part");
	}

	bool begin_part(const std::string &name, const std::optional<std::string> &filename)
	{
		if (answered_ || file_done_) return false;
		if (name != "file") {
			skipping_ = true;
			return true;
		}
		skipping_ = false;
		std::string file = filename.value_or("");
		bool packed = false;
		filename_ = unpacked_name(file, packed);
		if (auto e = validate_image_filename(filename_)) {
			fail(e.text);
			return false;
		}
		set_download_file(done_, file);
		int fd;
		if (go::create_temp(image_directory, ".nanokvm-upload-*", fd, temp_)) {
			log::error("cannot create temporary file");
			temp_.clear();
			fail("cannot create temporary file");
			return false;
		}
		Error budget_error = budget_of(fd, budget_);
		::close(fd);
		if (budget_error) {
			fail(budget_error.text);
			return false;
		}
		std::string error;
		writer_ = http::FileWriter::open(temp_, 0, 0600, error);
		if (!writer_) {
			fail("cannot create temporary file");
			return false;
		}
		if (packed) {
			auto unpack = std::make_shared<Unpacker>(budget_);
			writer_->through([unpack](std::string_view data, bool end, const http::FileWriter::Out &out) {
				const auto write = [&out](std::string_view piece) {
					auto e = out(piece);
					return Error{e.message, e.file_errno, {}};
				};
				Error e = end ? unpack->finish(write) : unpack->feed(data, write);
				return http::WriteError{e.text, e.sys};
			});
		}
		writer_->feeds(id_, [weak = weak_from_this()] {
			if (auto self = weak.lock(); self && !self->answered_ && !self->file_done_ && !self->writer_->resume())
				self->fail("failed to resume upload");
		});
		in_file_ = true;
		if (expected_) hasher_ = std::make_unique<Sha256>();
		meter_ = std::make_unique<TransferMeter>(0);
		start_ticker();
		return true;
	}

	bool part_data(std::string_view data)
	{
		if (answered_) return false;
		if (skipping_ || !in_file_) return true;
		// The budget writer: what fits is written, then the space error.
		bool over = static_cast<std::int64_t>(data.size()) > budget_ - written_;
		std::string_view fits = over ? data.substr(0, static_cast<std::size_t>(budget_ - written_)) : data;
		if (auto error = writer_->write(fits)) {
			fail(write_error(error));
			return false;
		}
		written_ += static_cast<std::int64_t>(fits.size());
		if (over) {
			fail(err_image_space);
			return false;
		}
		if (hasher_) hasher_->update(data);
		return true;
	}

	std::string write_error(const http::WriteError &error) const
	{
		return error.file_errno ? "write " + temp_ + ": " + go::to_lower(error.message) : error.message;
	}

	bool end_part()
	{
		if (answered_) return false;
		if (skipping_ || !in_file_) return true;
		in_file_ = false;
		file_done_ = true;
		stop_ticker();
		// The bytes are on the card (FileWriter syncs) before the rename publishes the name.
		bool mismatch = hasher_ && hasher_->digest() != *expected_;
		auto self = shared_from_this();
		if (mismatch) {
			writer_->abort();
			answered_ = true;
			loop::blocking([self] { self->answer("checksum_failed", Error::of(err_sha_mismatch)); });
			return true;
		}
		writer_->finish([self](const http::WriteError &error) {
			if (self->canceled_) return;
			Error err;
			if (error) err = Error::of(self->write_error(error));
			self->answered_ = true;
			loop::blocking([self, err] {
				if (err) return self->answer("failed", err);
				if (auto e = validate_uploaded_image(self->temp_, self->filename_)) return self->answer("failed", e);
				// Cancelled (also while waiting for the image lock): nothing is published.
				if (auto e = install([self] { return self->canceled_.load(); }, self->temp_, self->filename_)) {
					if (self->canceled_) return self->answer("idle", Error::of("upload canceled"));
					return self->answer("failed", e);
				}
				self->answer("idle", Error{}, true);
			});
		});
		return true;
	}

	void fail(const std::string &message)
	{
		if (answered_) return;
		answered_ = true;
		stop_ticker();
		if (writer_) writer_->abort();
		auto self = shared_from_this();
		loop::blocking([self, message] { self->answer("failed", Error::of(message)); });
	}

	// Blocking thread: the temporary file goes, the status is final, the answer leaves.
	void answer(const std::string &status, const Error &err, bool ok = false)
	{
		writer_.reset();
		if (!temp_.empty()) ::unlink(temp_.c_str());
		finish_download(done_, canceled_ ? "idle" : status);
		http::Response out;
		out.headers = headers_;
		if (ok) api::send(out, 0, "success", status_json("idle", "", ""));
		else api::err(out, -1, err.text.empty() ? "write failed" : err.text);
		http::complete(id_, std::move(out));
	}

	void start_ticker()
	{
		std::weak_ptr<ImageUpload> weak = weak_from_this();
		ticking_ = true;
		loop::after(std::chrono::seconds(1), [weak] {
			auto self = weak.lock();
			if (!self || !self->ticking_) return;
			set_download_progress(self->done_, self->meter_->sample(self->written_, self->content_length_, SteadyClock::now()));
			self->start_ticker();
		});
	}
	void stop_ticker() { ticking_ = false; }

	std::uint64_t id_;
	std::vector<std::pair<std::string, std::string>> headers_;
	std::shared_ptr<Event> done_;
	std::optional<std::string> expected_;
	std::int64_t content_length_, request_limit_, body_ = 0, budget_ = 0, written_ = 0;
	std::optional<http::MultipartStream> stream_;
	std::string filename_, temp_;
	std::shared_ptr<http::FileWriter> writer_;
	std::unique_ptr<Sha256> hasher_;
	std::unique_ptr<TransferMeter> meter_;
	bool answered_ = false, in_file_ = false, skipping_ = false, file_done_ = false, ticking_ = false;
	std::atomic<bool> canceled_{false};
};

std::int64_t content_length(const http::Request &req)
{
	std::string v = req.header("content-length");
	std::int64_t n;
	if (v.empty() || !parse_int(v, n) || n < 0) return -1;
	return n;
}

std::shared_ptr<ImageUpload> begin_image_upload(http::Request &req, http::Response &res)
{
	std::optional<std::string> expected;
	if (auto e = parse_sha256(req.header("X-SHA256-Sum"), expected)) {
		api::err(res, -1, e.text);
		return nullptr;
	}
	Error err;
	auto ctx = Context::make();
	auto done = begin_download("", ctx, err, req.header("X-Upload-ID"));
	if (!done) {
		api::err(res, -1, err.text);
		return nullptr;
	}
	auto refuse = [&](const std::string &message) -> std::shared_ptr<ImageUpload> {
		finish_download(done, "failed");
		api::err(res, -1, message);
		return nullptr;
	};
	int dir = ::open(image_directory.c_str(), O_RDONLY | O_CLOEXEC);
	if (dir < 0) return refuse(go::path_error("open", image_directory, errno));
	std::int64_t budget = 0;
	err = budget_of(dir, budget);
	::close(dir);
	if (err) return refuse(err.text);
	// Room for the multipart headers, not for unlimited other fields.
	std::int64_t limit = budget;
	if (limit < INT64_MAX - (64 << 10)) limit += 64 << 10;
	std::int64_t length = content_length(req);
	if (length > limit) return refuse(err_image_space);
	auto upload = std::make_shared<ImageUpload>(req.id, res.headers, done, expected, length, limit);
	if (!upload->init(req.header("content-type"))) {
		log::error("invalid multipart data");
		return refuse("invalid multipart data");
	}
	ctx->on_cancel([weak = std::weak_ptr(upload)] {
		if (auto self = weak.lock()) self->cancel();
	});
	return upload;
}

// --- BitTorrent (nkos-torrent) ---

struct TorrentFile {
	std::size_t index = 0;
	std::int64_t length = 0;
	std::string path;
};

// The helper with its standard input and output on pipes; killed with the server, behind the interactive work.
struct TorrentChild {
	pid_t pid = -1;
	int in = -1, out = -1;
};

TorrentChild spawn_torrent(const std::vector<std::string> &args)
{
	std::vector<std::string> argv{torrent_tool};
	argv.insert(argv.end(), args.begin(), args.end());
	std::vector<char *> raw;
	for (auto &a : argv) raw.push_back(a.data());
	raw.push_back(nullptr);
	int to[2] = {-1, -1}, from[2] = {-1, -1};
	// Startup recovery can write before the HTTP loop installs its SIGPIPE handler.
	if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, to) != 0) return {};
	if (::pipe2(from, O_CLOEXEC) != 0) {
		::close(to[0]);
		::close(to[1]);
		return {};
	}
	int null = ::open("/dev/null", O_RDWR | O_CLOEXEC);
	pid_t parent = ::getpid();
	pid_t pid = ::fork();
	if (pid == 0) {
		process::cloexec_inherited();
		::prctl(PR_SET_PDEATHSIG, SIGKILL);
		if (::getppid() != parent) ::_exit(127);
		::setpriority(PRIO_PROCESS, 0, 10);
		if (::dup2(to[0], 0) < 0 || ::dup2(from[1], 1) < 0 || ::dup2(null, 2) < 0) ::_exit(127);
		::execv(raw[0], raw.data());
		::_exit(127);
	}
	if (null >= 0) ::close(null);
	::close(to[0]);
	::close(from[1]);
	if (pid < 0) {
		::close(to[1]);
		::close(from[0]);
		return {};
	}
	return {pid, to[1], from[0]};
}

// The images among the torrent's files: .iso and .img files by the name each gets in the image directory, not
// empty, an .img of whole 512-byte sectors (as an uploaded one must be). Two of them may share a name: they are told
// apart by index, and only one of them can be chosen.
std::vector<const TorrentFile *> torrent_images(const std::vector<TorrentFile> &files)
{
	std::vector<const TorrentFile *> images;
	for (const auto &f : files) {
		std::string name = go::base(f.path);
		if (validate_image_filename(name) || f.length <= 0) continue;
		if (go::to_lower(name).ends_with(".img") && f.length % 512 != 0) continue;
		images.push_back(&f);
	}
	return images;
}

// The images to download: the only one, or those the administrator chooses (the status offers them; the select
// route hands their indices over). Waits until a choice or a cancel.
Error torrent_choose(const std::shared_ptr<Context> &ctx, const std::shared_ptr<Event> &done,
                     const std::vector<const TorrentFile *> &images, bool single,
                     std::vector<const TorrentFile *> &chosen)
{
	if (images.empty()) return Error::of("the torrent has no usable .iso or .img file");
	if (images.size() == 1) {
		chosen = images;
		return {};
	}
	auto made = std::make_shared<Event>();
	{
		auto &s = downloads();
		std::lock_guard lock(s.mu);
		if (s.done != done) return Error::of("context canceled", "canceled");
		s.choices.clear();
		for (const auto *f : images) s.choices.push_back({f->index, f->path, go::base(f->path), f->length});
		s.chosen.clear();
		s.choice_made = made;
		s.single = single;
	}
	std::uint64_t wake = ctx->on_cancel([made] { made->fire(); });
	made->wait();
	ctx->stop(wake);
	if (ctx->canceled()) return Error::of("context canceled", "canceled");
	std::vector<std::size_t> indices;
	{
		auto &s = downloads();
		std::lock_guard lock(s.mu);
		indices = s.chosen;
		s.choices.clear();
		s.choice_made = nullptr;
		s.single = false;
	}
	for (const auto *f : images)
		if (std::find(indices.begin(), indices.end(), f->index) != indices.end()) chosen.push_back(f);
	if (chosen.empty()) return Error::of("no image chosen");
	return {};
}

// What the files around the chosen ones receive. A piece is written whole: a piece at the edge of a chosen file also
// writes its unchosen neighbour's part of it. The helper keeps the files not chosen on its tmpfs, which allocates whole
// pages per file. Count each page touched by these parts once. Files are in torrent order.
std::int64_t torrent_neighbours(const std::vector<TorrentFile> &files, const std::vector<const TorrentFile *> &chosen,
                                std::int64_t piece, std::int64_t page_size)
{
	if (piece <= 0) return 0;
	std::vector<std::int64_t> start(files.size());
	for (std::size_t i = 0, at = 0; i < files.size(); i++) {
		start[i] = static_cast<std::int64_t>(at);
		at += static_cast<std::size_t>(files[i].length);
	}
	// The pieces written: those of the chosen files.
	std::vector<std::pair<std::int64_t, std::int64_t>> spans;  // first and last piece
	for (const auto *f : chosen) {
		std::size_t i = static_cast<std::size_t>(f - files.data());
		if (f->length > 0) spans.emplace_back(start[i] / piece, (start[i] + f->length - 1) / piece);
	}
	std::int64_t extra = 0;
	for (std::size_t i = 0; i < files.size(); i++) {
		if (files[i].length <= 0 || std::find(chosen.begin(), chosen.end(), &files[i]) != chosen.end()) continue;
		std::int64_t begin = start[i], end = start[i] + files[i].length;
		std::vector<std::pair<std::int64_t, std::int64_t>> parts;
		for (const auto &[first, last] : spans) {
			std::int64_t lo = std::max(begin, first * piece), hi = std::min(end, (last + 1) * piece);
			if (lo < hi) parts.emplace_back((lo - begin) / page_size, (hi - 1 - begin) / page_size + 1);
		}
		std::sort(parts.begin(), parts.end());
		std::int64_t covered = 0;  // end of the file-relative pages already counted
		for (const auto &[lo, hi] : parts) {
			if (hi > covered) extra += (hi - std::max(lo, covered)) * page_size;
			covered = std::max(covered, hi);
		}
	}
	return extra;
}

// Room for the neighbours' parts on the helper's tmpfs, with a little kept for its metadata and resume files.
Error check_torrent_neighbour_room(const std::vector<TorrentFile> &files, const std::vector<const TorrentFile *> &chosen,
                                  std::int64_t piece)
{
	struct statvfs st {};
	if (::statvfs(torrent_state_dir.c_str(), &st) != 0) return Error::path("statvfs", torrent_state_dir, errno);
	const auto page_size = static_cast<std::int64_t>(st.f_frsize);
	if (page_size <= 0) return Error::of("cannot determine the tmpfs allocation unit");
	const auto available = static_cast<std::int64_t>(st.f_bavail) * page_size;
	const auto room = std::max<std::int64_t>(0, available - (4 << 20));
	const auto shared = torrent_neighbours(files, chosen, piece, page_size);
	if (shared > room)
		return Error::of("the chosen images need " + std::to_string((shared + (1 << 20) - 1) >> 20) +
		                 " MiB in memory for shared pieces; " + std::to_string(room >> 20) + " MiB available", "space");
	return {};
}

// The authenticated input and selection survive a reboot. Transmission's session and unchosen neighbours
// stay on tmpfs. The helper rechecks the payload on the image card before it requests missing pieces.
struct TorrentJob {
	std::string magnet, sha256;
	std::vector<std::size_t> selected;
};

Error save_torrent_job(const TorrentJob &job)
{
	std::string data;
	if (glz::write_json(job, data) || !config::atomic_write(go::join(torrent_job_dir, "job.json"), data, 0600))
		return Error::of("cannot save torrent download");
	return {};
}

Error create_torrent_job(const std::string &source, TorrentJob &job)
{
	const auto work = go::join(image_directory, torrent_work_name);
	go::remove_all(torrent_job_dir);
	go::remove_all(work);
	if (::mkdir(torrent_job_dir.c_str(), 0700) != 0) return Error::path("mkdir", torrent_job_dir, errno);
	if (::mkdir(work.c_str(), 0700) != 0) return Error::path("mkdir", work, errno);
	if (source.starts_with("magnet:")) job.magnet = source;
	else if (!config::atomic_write(go::join(torrent_job_dir, "source.torrent"), source, 0600))
		return Error::of("cannot save torrent metadata");
	return save_torrent_job(job);
}

Error check_partial_tree(const std::string &work)
{
	namespace fs = std::filesystem;
	std::error_code ec;
	const auto root = fs::symlink_status(work, ec);
	if (ec) return Error::path("stat", work, ec.value());
	if (!fs::is_directory(root)) return Error::of("invalid partial torrent directory", "invalid");
	for (fs::recursive_directory_iterator it(work, ec), end; !ec && it != end; it.increment(ec)) {
		struct stat st{};
		if (::lstat(it->path().c_str(), &st) != 0) return Error::path("stat", it->path().string(), errno);
		if (!S_ISDIR(st.st_mode) && !(S_ISREG(st.st_mode) && st.st_nlink == 1))
			return Error::of("unexpected file in partial torrent directory", "invalid");
	}
	return ec ? Error::path("inspect", work, ec.value()) : Error{};
}

Error remember_torrent_selection(TorrentJob &job, const std::vector<const TorrentFile *> &chosen)
{
	if (!job.magnet.empty()) {
		std::string metainfo;
		if (auto e = go::read_file(go::join(torrent_state_dir, "source.torrent"), metainfo)) return e;
		if (!config::atomic_write(go::join(torrent_job_dir, "source.torrent"), metainfo, 0600))
			return Error::of("cannot save torrent metadata");
		job.magnet.clear();
	}
	for (const auto *file : chosen) job.selected.push_back(file->index);
	return save_torrent_job(job);
}

// One download: metadata, the choice of the images, the checks of their names and of free space, then the pieces.
// The helper writes nothing to the card before the start sent here; its partial files stay in the hidden work
// directory across interruptions. complete gets each finished image's name and where it lies.
Error torrent_transfer(const std::shared_ptr<Context> &ctx, const std::shared_ptr<Event> &done, const std::string &source,
                       TorrentJob &job, const std::string &work, std::vector<std::pair<std::string, std::string>> &complete)
{
	auto child = spawn_torrent({torrent_state_dir, work, std::to_string(torrent_upload_kbps), source});
	if (child.pid < 0) return Error::of("start " + torrent_tool + " failed", "interrupted");
	auto reaped = std::make_shared<std::pair<std::mutex, bool>>();
	reaped->second = false;
	pid_t pid = child.pid;
	std::uint64_t kill_hook = ctx->on_cancel([reaped, pid] {
		std::lock_guard lock(reaped->first);
		if (!reaped->second) ::kill(pid, SIGKILL);
	});
	Error err;
	std::vector<TorrentFile> files;
	std::vector<const TorrentFile *> chosen;
	std::int64_t piece = 0;
	std::string buffer;
	char chunk[4096];
	for (;;) {
		ssize_t n = ::read(child.out, chunk, sizeof chunk);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		buffer.append(chunk, static_cast<std::size_t>(n));
		for (std::size_t eol; !err && (eol = buffer.find('\n')) != std::string::npos; buffer.erase(0, eol + 1)) {
			std::string line = buffer.substr(0, eol);
			std::string word = line.substr(0, line.find(' '));
			std::string rest = line.size() > word.size() ? line.substr(word.size() + 1) : std::string();
			if (word == "pieces") {
				long long size = 0;
				if (std::sscanf(rest.c_str(), "%lld", &size) == 1) piece = size;
			} else if (word == "peers") {
				TorrentPeers peers;
				if (std::sscanf(rest.c_str(), "%d %d %d", &peers.connected, &peers.sending, &peers.seeds) == 3)
					set_torrent_peers(done, peers);
			} else if (word == "file") {
				TorrentFile f;
				unsigned long long index = 0;
				long long length = 0;
				int used = 0;
				if (std::sscanf(rest.c_str(), "%llu %lld %n", &index, &length, &used) < 2) continue;
				f.index = index;
				f.length = length;
				f.path = rest.substr(static_cast<std::size_t>(used));
				files.push_back(std::move(f));
			} else if (word == "files") {
				set_torrent_files_known(done);
				const auto images = torrent_images(files);
				const bool resume = !job.selected.empty();
				if (resume) {
					for (auto index : job.selected) {
						auto it = std::find_if(images.begin(), images.end(), [index](const auto *f) { return f->index == index; });
						if (it == images.end()) {
							err = Error::of("saved image selection no longer matches the torrent");
							break;
						}
						chosen.push_back(*it);
					}
				} else {
					err = torrent_choose(ctx, done, images, !job.sha256.empty(), chosen);
				}
				if (err) break;
				std::string names, start = resume ? "resume" : "start";
				std::int64_t size = 0, remaining = 0;
				for (const auto *f : chosen) {
					names += (names.empty() ? "" : ", ") + go::base(f->path);
					start += " " + std::to_string(f->index);
					if (f->length > INT64_MAX - size) {
						err = Error::of("torrent images too large");
						break;
					}
					size += f->length;
					std::int64_t allocated = 0;
					std::string path = go::clean(go::join(work, f->path));
					if (!path.starts_with(work + "/")) {
						err = Error::of("invalid torrent image path");
						break;
					}
					struct stat st{};
					if (resume && ::lstat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode))
						allocated = std::min<std::int64_t>(st.st_size, st.st_blocks * 512);
					remaining += f->length - std::min(f->length, allocated);
					if ((err = check_image_unused(go::join(image_directory, go::base(f->path))))) break;
				}
				if (err) break;
				set_download_file(done, names);
				int dir = ::open(image_directory.c_str(), O_RDONLY | O_CLOEXEC);
				if (dir < 0) {
					err = Error::path("open", image_directory, errno);
					break;
				}
				std::int64_t budget = 0;
				err = budget_of(dir, budget);
				::close(dir);
				if (err) break;
				if (remaining > budget) {
					err = Error::of(err_image_space, "space");
					break;
				}
				if ((err = check_torrent_neighbour_room(files, chosen, piece))) break;
				if (!resume && (err = remember_torrent_selection(job, chosen))) break;
				set_download_progress(done, {0, size, 0});
				start += "\n";
				for (std::size_t sent = 0; sent < start.size();) {
					ssize_t n = ::send(child.in, start.data() + sent, start.size() - sent, MSG_NOSIGNAL);
					if (n < 0 && errno == EINTR) continue;
					if (n <= 0) {
						err = Error::of("the torrent helper went away", "interrupted");
						break;
					}
					sent += static_cast<std::size_t>(n);
				}
			} else if (word == "progress") {
				long long have = 0, total = 0, down = 0;
				if (std::sscanf(rest.c_str(), "%lld %lld %lld", &have, &total, &down) == 3)
					set_download_progress(done, {have, total, static_cast<double>(down), line.ends_with(" checking")});
			} else if (word == "done") {
				// done INDEX PATH
				auto space = rest.find(' ');
				std::string index = rest.substr(0, space), path = space == std::string::npos ? "" : rest.substr(space + 1);
				for (const auto *f : chosen)
					if (std::to_string(f->index) == index) complete.emplace_back(go::base(f->path), path);
			} else if (word == "error" || word == "retry") {
				err = Error::of("torrent: " + rest, word == "retry" ? "interrupted" : "");
			}
		}
		if (err) break;
	}
	if (err) ::kill(child.pid, SIGKILL);
	::close(child.in);
	::close(child.out);
	int status = 0;
	pid_t waited;
	do {
		waited = ::waitpid(child.pid, &status, 0);
	} while (waited < 0 && errno == EINTR);
	{
		std::lock_guard lock(reaped->first);
		reaped->second = true;
	}
	ctx->stop(kill_hook);
	if (ctx->canceled()) return Error::of("context canceled", "canceled");
	if (err) return err;
	if (waited < 0) return Error::of("cannot wait for torrent helper", "interrupted");
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0 || chosen.empty() || complete.size() != chosen.size())
		return Error::of("torrent helper interrupted: " + go::exit_text(WIFEXITED(status) ? WEXITSTATUS(status) : -1,
		                                                               WIFSIGNALED(status) ? WTERMSIG(status) : 0),
		                 "interrupted");
	// Only files below the work directory become images.
	for (const auto &[name, path] : complete)
		if (!go::clean(path).starts_with(go::clean(work) + "/")) return Error::of("torrent: a completed file is elsewhere");
	return {};
}

// The SHA-256 of a file, compared with expected.
Error check_sha256(const std::shared_ptr<Context> &ctx, const std::string &path, const std::string &expected)
{
	int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) return Error::path("open", path, errno);
	Sha256 hasher;
	std::vector<char> buf(256 << 10);
	for (;;) {
		if (ctx->canceled()) {
			::close(fd);
			return Error::of("context canceled", "canceled");
		}
		ssize_t n = ::read(fd, buf.data(), buf.size());
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) {
			int e = errno;
			::close(fd);
			return Error::path("read", path, e);
		}
		if (n == 0) break;
		hasher.update(std::string_view(buf.data(), static_cast<std::size_t>(n)));
	}
	::close(fd);
	return Sha256::hex(hasher.digest()) == expected ? Error{} : Error::of(err_sha_mismatch, "sha256");
}

void download_torrent_image(const std::shared_ptr<Context> &ctx, const std::shared_ptr<Event> &done, TorrentJob job)
{
	std::string work = go::join(image_directory, torrent_work_name);
	std::vector<std::pair<std::string, std::string>> complete;
	go::remove_all(torrent_state_dir);
	Error err;
	if (::mkdir(torrent_state_dir.c_str(), 0700) != 0) err = Error::path("mkdir", torrent_state_dir, errno);
	const auto source = job.magnet.empty() ? go::join(torrent_job_dir, "source.torrent") : job.magnet;
	if (!err) err = torrent_transfer(ctx, done, source, job, work, complete);
	// A SHA-256 the administrator gave checks the one image, independently of the torrent's own piece hashes.
	if (!err && !job.sha256.empty()) {
		if (complete.size() == 1) err = check_sha256(ctx, complete[0].second, job.sha256);
		else err = Error::of("a SHA-256 checks one image");
	}
	// Every image is checked before the first goes into place.
	for (std::size_t i = 0; !err && i < complete.size(); i++)
		err = validate_uploaded_image(complete[i].second, complete[i].first);
	for (std::size_t i = 0; !err && i < complete.size(); i++) {
		// The helper does not sync: the bytes are on the card before the rename publishes the name.
		if ((err = sync_file(complete[i].second))) break;
		err = install([ctx] { return ctx->canceled(); }, complete[i].second, complete[i].first);
		if (err && ctx->canceled()) err = Error::of("context canceled", "canceled");
		else if (err) err = Error::of("install downloaded image " + complete[i].first + " failed: " + err.text, err.tag);
	}
	if (ctx->canceled() && err) err = Error::of("context canceled", "canceled");
	const bool retry = err.tag == "interrupted" || (!job.selected.empty() && (err.tag == "space" || err.sys != 0));
	if (!retry) {
		go::remove_all(torrent_job_dir);
		go::remove_all(work);
	}
	go::remove_all(torrent_state_dir);
	if (err.tag == "canceled") log::debug("Torrent download canceled");
	complete_image_download(done, err);
}

// A magnet link's display name, for the status until the torrent names its image.
std::string magnet_name(const std::string &magnet)
{
	auto q = magnet.find('?');
	for (std::size_t at = q == std::string::npos ? magnet.size() : q + 1; at < magnet.size();) {
		auto end = magnet.find('&', at);
		std::string part = magnet.substr(at, end == std::string::npos ? std::string::npos : end - at);
		if (part.starts_with("dn=")) {
			// Percent-decoded, '+' as a space; a control character or a bad escape leaves the generic label.
			std::string name;
			bool bad = false;
			for (std::size_t i = 3; i < part.size() && !bad; i++) {
				char c = part[i];
				if (c == '+') c = ' ';
				else if (c == '%') {
					unsigned v = 0;
					if (i + 2 >= part.size() || std::sscanf(part.substr(i + 1, 2).c_str(), "%2x", &v) != 1) bad = true;
					c = static_cast<char>(v);
					i += 2;
				}
				if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) bad = true;
				name += c;
			}
			if (!bad && !name.empty() && name.size() <= 255) return name;
		}
		if (end == std::string::npos) break;
		at = end + 1;
	}
	return "magnet link";
}

// Discard malformed metadata once. A temporarily unavailable card or unreadable checkpoint can be retried.
std::optional<TorrentJob> load_torrent_job()
{
	const auto work = go::join(image_directory, torrent_work_name);
	std::string saved;
	if (auto e = go::read_file(go::join(torrent_job_dir, "job.json"), saved)) {
		if (e.sys == ENOENT) go::remove_all(work);
		else log::warn("Cannot read saved torrent job: {}", e.text);
		return std::nullopt;
	}
	TorrentJob job;
	std::optional<std::string> checksum;
	if (glz::read<glz::opts{.error_on_unknown_keys = false, .error_on_missing_keys = true}>(job, saved) ||
	    (!job.magnet.empty() && !job.magnet.starts_with("magnet:")) || parse_sha256(job.sha256, checksum)) {
		log::warn("Invalid saved torrent job; discarding checkpoint");
		go::remove_all(torrent_job_dir);
		return std::nullopt;
	}
	job.sha256 = checksum ? Sha256::hex(*checksum) : std::string{};
	if (auto e = check_partial_tree(work)) {
		log::warn("Cannot resume torrent: {}", e.text);
		if (e.tag == "invalid") go::remove_all(torrent_job_dir);
		return std::nullopt;
	}
	return job;
}

// HTTP recovery always cleans unrelated temporary files, even when a torrent is pending.
bool resume_http_download()
{
	// cleanupImageTransfers: only os.CreateTemp's exact transfer names in /data's root, never other dotfiles; the
	// partial file of a checkpoint that can continue stays.
	std::string keep;
	ImageResume job;
	Error err = load_image_resume(image_resume_path, job);
	if (!err) {
		struct stat st{};
		if (::lstat(job.path.c_str(), &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size < job.total) keep = job.path;
	}
	if (DIR *d = ::opendir(image_directory.c_str())) {
		std::vector<std::string> names;
		while (dirent *e = ::readdir(d))
			if (image_transfer_temp(e->d_name)) names.push_back(e->d_name);
		::closedir(d);
		for (const auto &name : names) {
			std::string path = go::join(image_directory, name);
			struct stat st{};
			if (path == keep || ::lstat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
			if (auto e = remove_image(path)) log::warn("Cannot remove interrupted image transfer {}: {}", name, e.text);
		}
	}
	// resumeImageDownload
	if (err.sys == ENOENT) return false;
	if (err) {
		log::warn("Saved image download cannot be resumed; partial file retained");
		::unlink(image_resume_path.c_str());
		return false;
	}
	// A partial file replaced by a symbolic link is never followed.
	int fd = ::open(job.path.c_str(), O_RDWR | O_NOFOLLOW | O_CLOEXEC);
	if (fd < 0) {
		log::warn("Saved partial image is unavailable");
		return false;
	}
	struct stat st{};
	if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size >= job.total) {
		::close(fd);
		log::warn("Saved partial image has an invalid size; file retained");
		return false;
	}
	if (::lseek(fd, 0, SEEK_END) < 0) {
		::close(fd);
		return false;
	}
	auto ctx = Context::make();
	auto done = begin_download(job.url, ctx, err);
	if (!done) {
		::close(fd);
		return false;
	}
	set_download_progress(done, {st.st_size, job.total, 0});
	std::thread([ctx, done, job, fd]() mutable {
		std::optional<std::string> expected;
		(void)parse_sha256(job.sha256, expected);
		Error err = curl_transfer(ctx, job.url, fd, expected, [done](const TransferProgress &p) { set_download_progress(done, p); }, &job);
		if (!err && ::fsync(fd) != 0) err = Error::path("sync", job.path, errno);
		int close_errno = ::close(fd) == 0 ? 0 : errno;
		if (!err && close_errno) err = Error::path("close", job.path, close_errno);
		if (!err && ctx->canceled()) err = Error::of("context canceled", "canceled");
		if (!err) err = validate_uploaded_image(job.path, job.filename);
		if (!err) err = install([ctx] { return ctx->canceled(); }, job.path, job.filename);
		// A finished attempt has no checkpoint any more; a crash still keeps it.
		::unlink(job.path.c_str());
		::unlink(image_resume_path.c_str());
		complete_image_download(done, err);
	}).detach();
	return true;
}

} // namespace

void start_downloads()
{
	::unlink(transfer_sentinel_path.c_str());
	go::remove_all(torrent_state_dir);
	auto torrent = load_torrent_job();
	// A current HTTP checkpoint takes the single transfer slot ahead of an older interrupted torrent.
	if (resume_http_download() || !torrent) return;
	auto ctx = Context::make();
	Error err;
	auto done = begin_download(torrent->magnet.empty() ? "torrent file" : magnet_name(torrent->magnet), ctx, err);
	if (!done) {
		log::warn("Cannot resume torrent: {}", err.text);
		return;
	}
	set_download_torrent(done);
	std::thread([ctx, done, job = std::move(*torrent)]() mutable { download_torrent_image(ctx, done, std::move(job)); }).detach();
}

namespace {

// CheckImageUpload is advisory: the transfer checks its lock, space and destination again.
void check_upload(http::Request &req, http::Response &res)
{
	res.set_header("Cache-Control", "no-store");
	bool packed = false;
	std::string name = unpacked_name(req.query_value("name"), packed);
	if (auto e = validate_image_filename(name)) return api::err(res, -1, e.text);
	std::int64_t size = 0;
	if (!parse_int(req.query_value("size"), size) || size <= 0) return api::err(res, -1, "invalid image size");
	if (!packed && go::equal_fold(go::ext(name), ".img"))
		if (auto e = validate_raw_image_size(size)) return api::err(res, -1, e.text);
	http::defer(req, res, [name, size](http::Response &out) {
		bool busy;
		{
			auto &s = downloads();
			std::lock_guard lock(s.mu);
			busy = s.done != nullptr;
		}
		struct stat st{};
		int lock_errno = ::lstat(transfer_sentinel_path.c_str(), &st) == 0 ? 0 : errno;
		if (busy || lock_errno == 0) return api::err(out, -1, err_in_progress);
		if (lock_errno != ENOENT) return api::err(out, -1, go::path_error("lstat", transfer_sentinel_path, lock_errno));
		if (::access(image_directory.c_str(), W_OK) != 0) return api::err(out, -1, "image storage is not writable");
		int dir = ::open(image_directory.c_str(), O_RDONLY | O_CLOEXEC);
		if (dir < 0) return api::err(out, -1, go::path_error("open", image_directory, errno));
		std::int64_t budget = 0;
		Error e = budget_of(dir, budget);
		::close(dir);
		if (e) return api::err(out, -1, e.text);
		if (size > budget) return api::err(out, -1, err_image_space);
		if (auto u = check_image_unused(go::join(image_directory, name))) return api::err(out, -1, u.text);
		api::ok(out);
	});
}

} // namespace

void add_download_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	router.add("POST", "/api/download/image", auth::guarded([](http::Request &req, http::Response &res) {
		auto params = api::Params::bind(req);
		bool json = json_request(req), ok = true, ok2 = true;
		std::optional<std::string> file, sha;
		if (params) {
			file = params->string(json ? "file" : "File", ok);
			sha = params->string(json ? "sha256sum" : "SHA256Sum", ok2);
		}
		if (!params || !ok || !ok2 || !file || file->empty()) return api::err(res, -1, "invalid arguments");
		std::optional<std::string> expected;
		if (auto e = parse_sha256(sha.value_or(""), expected)) return api::err(res, -1, e.text);
		auto u = go::parse_url(*file);
		if (!u || (u->scheme != "http" && u->scheme != "https") || u->host.empty() || u->path.empty())
			return api::err(res, -1, "invalid url");
		// The name lands in /data: only images the storage page lists.
		bool packed = false;
		std::string filename = unpacked_name(go::base(u->path), packed);
		if (auto e = validate_image_filename(filename)) return api::err(res, -1, "invalid url: " + e.text);
		http::defer(req, res, [url = *file, expected, filename, packed](http::Response &out) {
			if (auto e = check_image_unused(go::join(image_directory, filename))) return api::err(out, -1, e.text);
			auto ctx = Context::make();
			Error err;
			auto done = begin_download(url, ctx, err);
			if (!done) return api::err(out, -1, err.text);
			std::thread([ctx, done, url, expected, filename, packed] {
				download_remote_image(ctx, done, url, expected, filename, packed);
			}).detach();
			api::send(out, 0, "success", status_json("in_progress", url, ""));
		});
	}, admin));
	// Images by BitTorrent: a magnet link, or a .torrent file's bytes in base64. A torrent with several .iso or .img
	// files waits for the choice (the status's choices; POST /api/download/torrent/select). Status and cancel are
	// the image download's.
	router.add("POST", "/api/download/torrent", auth::guarded([](http::Request &req, http::Response &res) {
		auto params = api::Params::bind(req);
		bool ok = true;
		std::optional<std::string> magnet, torrent, sha;
		if (params) {
			magnet = params->string("magnet", ok);
			if (ok) torrent = params->string("torrent", ok);
			if (ok) sha = params->string("sha256sum", ok);
		}
		if (!params || !ok || magnet.value_or("").empty() == torrent.value_or("").empty())
			return api::err(res, -1, "invalid arguments");
		std::string source, label;
		if (magnet && !magnet->empty()) {
			if (magnet->size() > 8192 || !magnet->starts_with("magnet:?") ||
			    (magnet->find("xt=urn:btih:") == std::string::npos && magnet->find("xt=urn:btmh:") == std::string::npos))
				return api::err(res, -1, "invalid magnet link");
			source = *magnet;
			label = magnet_name(*magnet);
		} else {
			auto bytes = base64::decode(*torrent);
			if (!bytes || bytes->empty() || bytes->front() != 'd') return api::err(res, -1, "invalid torrent file");
			source = std::move(*bytes);
			label = "torrent file";
		}
		std::optional<std::string> expected;
		if (auto e = parse_sha256(sha.value_or(""), expected)) return api::err(res, -1, e.text);
		if (::access(image_directory.c_str(), W_OK) != 0) return api::err(res, -1, "image storage is not writable");
		http::defer(req, res, [source = std::move(source), label, expected](http::Response &out) {
			auto ctx = Context::make();
			Error err;
			auto done = begin_download(label, ctx, err);
			if (!done) return api::err(out, -1, err.text);
			set_download_torrent(done);
			TorrentJob job;
			if (expected) job.sha256 = Sha256::hex(*expected);
			if ((err = create_torrent_job(source, job))) {
				go::remove_all(torrent_job_dir);
				complete_image_download(done, err);
				return api::err(out, -1, err.text);
			}
			std::thread([ctx, done, job = std::move(job)] { download_torrent_image(ctx, done, job); }).detach();
			api::send(out, 0, "success", status_json("in_progress", label, "", {}, {}, true));
		});
	}, admin));
	// The images to download of a torrent that offers several: {"files": [index, ...]}, one or more of the status's
	// choices by index; one only when a SHA-256 is to be checked, and no two with the same name.
	router.add("POST", "/api/download/torrent/select", auth::guarded([](http::Request &req, http::Response &res) {
		TorrentSelection selection;
		if (glz::read<glz::opts{.error_on_unknown_keys = false}>(selection, req.body) || selection.files.empty())
			return api::err(res, -1, "invalid arguments");
		auto &s = downloads();
		std::lock_guard lock(s.mu);
		if (!s.choice_made || s.choices.empty()) return api::err(res, -1, "no torrent waits for a choice");
		std::vector<std::size_t> chosen;
		std::vector<std::string> names;  // in lower case: the image card's exFAT does not tell case apart
		for (std::size_t index : selection.files) {
			auto c = std::find_if(s.choices.begin(), s.choices.end(), [&](const TorrentChoice &x) { return x.index == index; });
			if (c == s.choices.end()) return api::err(res, -1, "the torrent offers no image " + std::to_string(index));
			if (std::find(chosen.begin(), chosen.end(), index) != chosen.end()) continue;
			std::string name = c->name;  // ASCII only (valid_image_name)
			std::transform(name.begin(), name.end(), name.begin(), [](unsigned char ch) { return std::tolower(ch); });
			if (std::find(names.begin(), names.end(), name) != names.end())
				return api::err(res, -1, "two chosen images are named " + c->name + " (the card ignores case)");
			chosen.push_back(index);
			names.push_back(std::move(name));
		}
		if (s.single && chosen.size() > 1) return api::err(res, -1, "a SHA-256 checks one image: choose one");
		s.chosen = std::move(chosen);
		s.choices.clear();
		s.choice_made->fire();
		api::ok(res);
	}, admin));
	// Without X-Upload-ID: the running transfer. With it: that upload only, since a late request must not stop the
	// transfer that came after it.
	router.add("POST", "/api/download/image/cancel", auth::guarded([](http::Request &req, http::Response &res) {
		const std::string upload_id = req.header("X-Upload-ID");
		std::shared_ptr<Context> cancel;
		std::shared_ptr<Event> done;
		{
			auto &s = downloads();
			std::lock_guard lock(s.mu);
			if (!upload_id.empty() && upload_id != s.upload_id) return api::ok(res);
			cancel = s.cancel;
			done = s.done;
		}
		if (!cancel || !done) return api::err(res, -1, "no cancellable download in progress");
		cancel->cancel();
		http::defer(req, res, [done](http::Response &out) {
			if (done->wait_until(SteadyClock::now() + std::chrono::seconds(10))) return api::ok(out);
			api::err(out, -1, "cancel download timed out");
		});
	}, admin));
	router.add("GET", "/api/download/image/status", auth::guarded([](http::Request &, http::Response &res) {
		auto &s = downloads();
		std::lock_guard lock(s.mu);
		api::send(res, 0, "success",
		          status_json(s.status, s.file, s.percentage, s.progress, s.error, s.torrent, s.choices, s.metadata, s.peers));
	}, admin));
	router.add("GET", "/api/download/image/enabled", auth::guarded([](http::Request &, http::Response &res) {
		// access(2) answers EROFS on a read-only mount without writing: a probe file would mark the exFAT volume
		// dirty until unmount.
		bool enabled = ::access(image_directory.c_str(), W_OK) == 0;
		api::send(res, 0, "success", std::string("{\"enabled\":") + (enabled ? "true" : "false") + "}");
	}, admin));
	router.add("GET", "/api/download/file/check", auth::guarded(check_upload, admin));
	auto upload = [](http::Request &req, http::Response &res) -> std::shared_ptr<http::BodySink> {
		return begin_image_upload(req, res);
	};
	router.upload("POST", "/api/download/file", auth::guarded_upload(upload, admin));
	// A request without a body never reaches the upload route.
	router.add("POST", "/api/download/file", auth::guarded([](http::Request &req, http::Response &res) {
		auto sink = begin_image_upload(req, res);
		if (!sink) return;
		res.pending = true;
		if (!req.body.empty()) sink->data(req.body);
		sink->end(req);
	}, admin));
}

} // namespace nkos::storage
