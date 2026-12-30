// A disk image for the memory card of a NanoKVM Pro: GET /api/storage/card/images lists the images in /data that can be
// written, POST /api/storage/card/image starts writing one of them (path) or the card image of the latest NanoKVM OS
// release (release=1), GET tells how far it is, POST .../cancel ends it. An image may be packed with gzip, xz or zstd.
//
// The release is downloaded to /data first and has to have the SHA-256 that GitHub publishes for it before anything on
// the card changes. What was written is read back from the card and compared.

#include "storage/card_image.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/http_client.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "standby/standby.hpp"
#include "storage/card.hpp"
#include "storage/data_files.hpp"
#include "storage/internal.hpp"
#include "storage/unpack.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <fcntl.h>
#include <limits>
#include <linux/fs.h>
#include <mutex>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <system_error>
#include <thread>
#include <unistd.h>
#include <vector>

namespace nkos::storage::card {

using go::Error;

namespace {

constexpr std::size_t mib = 1 << 20, sector = 512;
constexpr std::uint64_t flush_every = 16 * mib;

Error failed(const char *op) { return Error{std::string("SD card image: ") + op + ": " + go::errno_text(errno), errno, {}}; }
Error canceled_error() { return Error::of("SD card image: canceled", "canceled"); }

Error write_all(int fd, std::uint64_t offset, std::string_view data)
{
	while (!data.empty()) {
		ssize_t n = ::pwrite(fd, data.data(), data.size(), static_cast<off_t>(offset));
		if (n < 0 && errno == EINTR) continue;
		if (n == 0) errno = EIO;
		if (n <= 0) return failed("write");
		data.remove_prefix(static_cast<std::size_t>(n));
		offset += static_cast<std::uint64_t>(n);
	}
	return {};
}

// Up to size bytes; less only at the end of the disk.
Error read_some(int fd, std::uint64_t offset, std::string &data, std::size_t size)
{
	data.resize(size);
	std::size_t have = 0;
	while (have < size) {
		ssize_t n = ::pread(fd, data.data() + have, size - have, static_cast<off_t>(offset + have));
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) return failed("read");
		if (n == 0) break;
		have += static_cast<std::size_t>(n);
	}
	data.resize(have);
	return {};
}

// What is read next comes from the disk, not from memory.
Error forget_cache(int fd)
{
	struct stat st{};
	if (::fstat(fd, &st) != 0 || (S_ISBLK(st.st_mode) && ::ioctl(fd, BLKFLSBUF) != 0)) return failed("flush");
	(void)::posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
	return {};
}

} // namespace

struct ImageWriter::Hash : Sha256 {};

ImageWriter::ImageWriter(int fd, std::uint64_t capacity, std::function<bool(std::uint64_t)> moved)
    : fd_(fd), capacity_(capacity), moved_(std::move(moved)), hash_(std::make_unique<Hash>())
{
}
ImageWriter::~ImageWriter() = default;

Error ImageWriter::start()
{
	const std::string blank(mib, '\0');
	if (auto e = write_all(fd_, 0, blank)) return e;
	if (auto e = write_all(fd_, capacity_ - mib, blank)) return e;
	return ::fsync(fd_) == 0 ? Error{} : failed("sync");
}

// block_ to the disk.
Error ImageWriter::flush()
{
	if (block_.empty()) return {};
	if (auto e = write_all(fd_, at_, block_)) return e;
	hash_->update(block_);
	at_ += block_.size();
	if (at_ - flushed_ >= flush_every) {
		if (::fdatasync(fd_) != 0) return failed("sync");
		(void)::posix_fadvise(fd_, static_cast<off_t>(flushed_), static_cast<off_t>(at_ - flushed_), POSIX_FADV_DONTNEED);
		flushed_ = at_;
	}
	bool on = moved_(block_.size());
	block_.clear();
	return on ? Error{} : canceled_error();
}

Error ImageWriter::put(std::string_view data)
{
	const std::uint64_t have = at_ ? at_ + block_.size() : head_.size();
	if (have + data.size() > capacity_)
		return Error::of("SD card image: larger than the card", "imageTooLarge");
	if (head_.size() < mib) {
		std::size_t n = std::min(mib - head_.size(), data.size());
		head_.append(data.substr(0, n));
		data.remove_prefix(n);
		if (head_.size() == mib) at_ = flushed_ = mib;
	}
	while (!data.empty()) {
		std::size_t n = std::min(mib - block_.size(), data.size());
		block_.append(data.substr(0, n));
		data.remove_prefix(n);
		if (block_.size() == mib)
			if (auto e = flush()) return e;
	}
	return {};
}

Error ImageWriter::finish(const std::function<void(std::uint64_t bytes)> &verify)
{
	if (head_.size() < sector) return Error::of("SD card image: no disk image", "damaged");
	if (auto e = flush()) return e;
	if (::fsync(fd_) != 0) return failed("sync");
	if (auto e = forget_cache(fd_)) return e;
	const std::uint64_t end = std::max<std::uint64_t>(at_, mib);
	verify(end - mib);
	Sha256 back;
	std::string data;
	for (std::uint64_t at = mib; at < end; at += data.size()) {
		if (auto e = read_some(fd_, at, data, std::min<std::uint64_t>(mib, end - at))) return e;
		if (data.empty()) return Error::of("SD card image: the card ends early", "verify");
		back.update(data);
		if (!moved_(data.size())) return canceled_error();
	}
	if (back.digest() != hash_->digest()) return Error::of("SD card image: the card does not hold what was written", "verify");
	auto e = finish_head();
	if (e) (void)start();
	return e;
}

// The first sector, with the partition table, goes last.
Error ImageWriter::finish_head()
{
	const std::string_view head = head_;
	if (auto e = write_all(fd_, 512, head.substr(512))) return e;
	if (::fsync(fd_) != 0) return failed("sync");
	if (auto e = write_all(fd_, 0, head.substr(0, 512))) return e;
	if (::fsync(fd_) != 0) return failed("sync");
	if (auto e = forget_cache(fd_)) return e;
	std::string data;
	if (auto e = read_some(fd_, 0, data, head_.size())) return e;
	return data == head_ ? Error{} : Error::of("SD card image: the card does not hold what was written", "verify");
}

namespace {

struct State {
	std::mutex mu;
	bool running = false, canceled = false;
	std::uint64_t id = 0, bytes = 0, total = 0;
	std::string phase, name, reason;   // phase: download, write, verify; reason: why the last one failed
	SteadyClock::time_point from;
} state;

bool canceled()
{
	if (loop::stopping()) return true;
	std::lock_guard lock(state.mu);
	return state.canceled;
}

void begin_phase(const char *phase, std::uint64_t total)
{
	std::lock_guard lock(state.mu);
	state.phase = phase;
	state.bytes = 0;
	state.total = total;
	state.from = SteadyClock::now();
}

// Counts bytes of the phase; false when canceled.
bool progress(std::uint64_t bytes)
{
	std::lock_guard lock(state.mu);
	state.bytes += bytes;
	return !state.canceled && !loop::stopping();
}

Error from_failure(const files::Failure &f) { return f ? Error::of(f.detail, f.reason) : Error{}; }

// The size bytes at url into the file. GitHub can give one connection a small part of what the line carries, so several
// take the file in pieces. A piece that breaks off goes on from where it was.
Error fetch(const std::string &url, int fd, std::uint64_t size, SteadyClock::time_point deadline)
{
	constexpr std::uint64_t piece = 4 * mib;
	constexpr int connections = 8, tries = 3;
	std::mutex mu;
	std::uint64_t next = 0;
	Error error;
	auto on = [&] {
		std::lock_guard lock(mu);
		return !error && fetch_progress(canceled, deadline);
	};
	auto fail = [&](Error e) {
		std::lock_guard lock(mu);
		if (!error) error = std::move(e);
	};
	auto work = [&] {
		while (on()) {
			std::uint64_t at, end;
			{
				std::lock_guard lock(mu);
				if (next >= size) return;
				at = next;
				end = next = std::min(size, at + piece);
			}
			for (int left = tries; at < end;) {
				auto heard = SteadyClock::now();
				const auto from = at;
				Error disk;
				http_client::Request req;
				req.url = url;
				req.headers = {{"User-Agent", "NanoKVM-OS"}, {"Range", "bytes=" + std::to_string(at) + "-" + std::to_string(end - 1)}};
				req.timeout = std::chrono::hours(2);
				req.on_headers = [](int code, const auto &) { return code == 206; };
				req.sink = [&](std::string_view data) {
					if (data.size() > end - at) return false;
					if ((disk = write_all(fd, at, data))) return false;
					at += data.size();
					heard = SteadyClock::now();
					return progress(data.size());
				};
				req.progress = [&](std::int64_t, std::int64_t) { return on() && SteadyClock::now() - heard < std::chrono::minutes(1); };
				auto rsp = http_client::perform(req);
				if (disk) return fail(disk.sys == ENOSPC ? Error{disk.text, disk.sys, "space"} : disk);
				if (at == end) break;
				if (!on()) return fail(Error::of("download " + url + ": stopped", "offline"));
				if (at > from) left = tries;
				else if (--left == 0)
					return fail(Error::of("download " + url + ": " + (!rsp.error.empty() ? rsp.error : rsp.status == 206 ? "stalled" : std::to_string(rsp.status)), "offline"));
				std::this_thread::sleep_for(std::chrono::seconds(1));
			}
		}
	};
	{
		std::vector<std::jthread> others;
		try {
			while (others.size() + 1 < connections) others.emplace_back(work);
		} catch (const std::system_error &) {
			// Fewer connections, then.
		}
		work();
	}
	if (!error && next < size) error = Error::of("download " + url + ": stopped", "offline");
	return error;
}

// The latest release's card image, checked, in the staging folder of /data.
Error download(files::Staged &file, int &fd)
{
	begin_phase("download", 0);
	auto deadline = SteadyClock::now() + std::chrono::hours(2);
	GithubRelease release;
	if (auto e = latest_github_release("dormancygrace/NanoKVM-OS", canceled, SteadyClock::now() + std::chrono::minutes(1), release))
		return canceled() ? canceled_error() : Error::of(e.text, "offline");
	const std::string name = "Pro-SD-NanoKVM-OS-" + release.tag + ".img.xz";
	auto asset = std::find_if(release.assets.begin(), release.assets.end(), [&](const GithubAsset &a) { return a.name == name; });
	if (asset == release.assets.end() || !asset->digest.starts_with("sha256:") || asset->size <= 0)
		return Error::of("release " + release.tag + " has no image for a card", "noRelease");
	{
		std::lock_guard lock(state.mu);
		state.name = name;
		state.total = static_cast<std::uint64_t>(asset->size);
	}
	// The name is only for the messages: the file never leaves the staging folder.
	file.where = {files::Place::data, name + "." + files::random_text()};
	if (auto f = file.open()) return from_failure(f);
	std::uint64_t room = 0;
	if (auto f = file.room(room)) return from_failure(f);
	if (static_cast<std::uint64_t>(asset->size) > room) return Error::of("no room in /data for " + name, "space");
	fd = ::openat(file.stage.fd, file.temp.c_str(), O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (fd < 0) return failed("create");
	const auto size = static_cast<std::uint64_t>(asset->size);
	if (auto e = fetch("https://github.com/dormancygrace/NanoKVM-OS/releases/download/" + release.tag + "/" + name, fd, size, deadline))
		return canceled() ? canceled_error() : e;
	Sha256 hash;
	std::string data;
	for (std::uint64_t at = 0; at < size; at += data.size()) {
		if (auto e = read_some(fd, at, data, mib)) return e;
		if (data.empty()) break;
		hash.update(data);
		if (canceled()) return canceled_error();
	}
	if ("sha256:" + Sha256::hex(hash.digest()) != asset->digest)
		return Error::of("download " + name + ": its SHA-256 is not the published one", "damaged");
	return {};
}

// What the writer or the card says is told; anything else is the packed file's own fault.
Error told(Error e) { return e && e.tag.empty() && !e.sys ? Error::of(e.text, "damaged") : e; }

// Reads and unpacks the file until its first sector is there.
Error check_image(int file, std::uint64_t size, bool packed)
{
	constexpr const char *enough = "enough";
	std::uint64_t have = 0;
	auto count = [&](std::string_view data) { return (have += data.size()) < sector ? Error{} : Error::of(enough, enough); };
	Unpacker unpacker(std::numeric_limits<std::int64_t>::max());
	std::string data;
	Error e;
	for (std::uint64_t at = 0; at < size && !e; at += data.size()) {
		if (canceled()) return canceled_error();
		if (auto f = read_some(file, at, data, 64 << 10)) return f;
		if (data.empty()) break;
		e = packed ? unpacker.feed(data, count) : count(data);
	}
	if (!e && packed) e = unpacker.finish(count);
	if (e.tag == enough) return {};
	return e ? told(e) : Error::of("SD card image: no disk image", "damaged");
}

} // namespace

Error write_image(int file, bool packed, std::uint64_t sequence)
{
	// Nothing in this server writes to the file from here on. Whoever else does is seen by its time.
	ImageReservation reservation;
	if (auto e = reservation.take(file)) return Error::of(e.text, e.tag == "in-use" ? "inUse" : "io");
	struct stat st{};
	if (::fstat(file, &st) != 0) return failed("stat");
	const auto size = static_cast<std::uint64_t>(st.st_size);
	auto same = [&] {
		struct stat now{};
		return ::fstat(file, &now) == 0 && now.st_size == st.st_size && now.st_mtim.tv_sec == st.st_mtim.tv_sec &&
		       now.st_mtim.tv_nsec == st.st_mtim.tv_nsec;
	};
	auto changed = [] { return Error::of("SD card image: the image changed while it was read", "imageChanged"); };
	if (auto e = check_image(file, size, packed)) return e;
	return rewrite(sequence, [&](int fd, const Disk &disk) -> Error {
		// Nothing on the card has changed yet.
		if (!packed && size > disk.bytes) return Error::of("SD card image: larger than the card", "imageTooLarge");
		if (canceled()) return canceled_error();
		begin_phase("write", size);
		bool verifying = false;
		ImageWriter writer(fd, disk.bytes, [&](std::uint64_t bytes) { return progress(verifying ? bytes : 0); });
		Unpacker unpacker(std::numeric_limits<std::int64_t>::max()); // the writer has the limit
		auto put = [&](std::string_view data) { return writer.put(data); };
		if (auto e = writer.start()) return e;
		std::string data;
		for (std::uint64_t at = 0; at < size; at += data.size()) {
			if (auto e = read_some(file, at, data, mib)) return e;
			if (!same()) return changed();
			if (data.empty()) return Error::of("SD card image: the file ends early", "damaged");
			if (auto e = packed ? told(unpacker.feed(data, put)) : put(data)) return e;
			if (!progress(data.size())) return canceled_error();
		}
		if (packed)
			if (auto e = told(unpacker.finish(put))) return e;
		// Everything is read. The card has no partition table yet, and gets none of a mixture.
		if (!same()) return changed();
		return writer.finish([&](std::uint64_t bytes) {
			begin_phase("verify", bytes);
			verifying = true;
		});
	});
}

namespace {

bool image_name(const std::string &name, bool &packed) { return go::to_lower(unpacked_name(name, packed)).ends_with(".img"); }

Error run(const files::Where &where, std::uint64_t sequence)
{
	bool packed = true;
	if (where.name == ".") {
		files::Staged staged;
		files::Fd file;
		if (auto e = download(staged, file.fd)) return e;
		return write_image(file.fd, packed, sequence);
	}
	files::Fd root, file;
	if (auto f = files::open_checked(root, where)) return from_failure(f);
	if (auto e = beneath_open(root.fd, where.name, O_RDONLY | O_NONBLOCK, file.fd)) return from_failure(files::error_failure("open", where, e));
	struct stat st{};
	if (!image_name(where.name, packed) || ::fstat(file.fd, &st) != 0 || !S_ISREG(st.st_mode)) return Error::of("not an image", "path");
	return write_image(file.fd, packed, sequence);
}

void start(http::Request &req, http::Response &res)
{
	files::Where where;
	std::uint64_t sequence = 0;
	auto raw = req.query_value("sequence");
	(void)std::from_chars(raw.data(), raw.data() + raw.size(), sequence);
	bool release = req.query_value("release") == "1";
	if (!sequence || (!release && (!files::parse_path(req.query_value("path"), where) || where.name == ".")))
		return files::answer(res, files::path_failure());
	if (!standby::requests().enter(true)) return files::answer(res, {"busy", "a shutdown is being prepared"});
	std::uint64_t id = 0;
	{
		std::lock_guard lock(state.mu);
		if (state.running) {
			standby::requests().leave(true);
			return files::answer(res, {"busy", "an image is being written"});
		}
		state.running = true;
		state.canceled = false;
		id = ++state.id;
		state.name = release ? "" : files::base_name(where.name);
		state.reason.clear();
		state.phase = release ? "download" : "write";
		state.bytes = state.total = 0;
		state.from = SteadyClock::now();
	}
	loop::blocking([where, sequence] {
		Error e;
		// The unpacker lowers its thread's priority for good.
		try {
			std::thread([&] { e = run(where, sequence); }).join();
		} catch (const std::system_error &no_thread) {
			e = Error::of(std::string("SD card image: ") + no_thread.what(), "io");
		}
		if (e) log::warn("{}", e.text);
		else log::info("SD card: the image is written and verified");
		{
			std::lock_guard lock(state.mu);
			state.running = false;
			state.reason = !e ? "" : e.tag.empty() ? "io" : e.tag;
		}
		standby::requests().leave(true);
	});
	api::send(res, 0, "success", "{\"id\":" + std::to_string(id) + "}");
}

std::string status_json()
{
	std::lock_guard lock(state.mu);
	auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(SteadyClock::now() - state.from).count();
	return std::string("{\"running\":") + (state.running ? "true" : "false") + ",\"id\":" + std::to_string(state.id) + ",\"phase\":\"" +
	       state.phase + "\",\"name\":" + gojson::quote(state.name) + ",\"bytes\":" + std::to_string(state.bytes) + ",\"total\":" +
	       std::to_string(state.total) + ",\"elapsed\":" + std::to_string(elapsed) + ",\"reason\":\"" + state.reason + "\"}";
}

// The images of /data and its folders, hidden ones aside.
void find_images(int dir, const files::Where &where, std::vector<std::pair<std::string, std::int64_t>> &images, int depth = 0)
{
	std::vector<std::string> names;
	if (depth > 16 || files::names_in(dir, where, names)) return;
	std::sort(names.begin(), names.end());
	for (const auto &name : names) {
		struct stat st{};
		if (name.starts_with('.') || images.size() >= 1000 || ::fstatat(dir, name.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) continue;
		bool packed = false;
		if (S_ISREG(st.st_mode) && image_name(name, packed)) images.emplace_back(where.child(name).name, st.st_size);
		if (!S_ISDIR(st.st_mode)) continue;
		files::Fd fd(::openat(dir, name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
		if (fd.fd >= 0) find_images(fd.fd, where.child(name), images, depth + 1);
	}
}

} // namespace

void add_image_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/storage/card/images", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			files::Fd root;
			std::vector<std::pair<std::string, std::int64_t>> images;
			if (auto f = files::open_checked(root, {})) return files::answer(out, f);
			find_images(root.fd, {}, images);
			std::string json;
			for (const auto &[path, size] : images)
				json += std::string(json.empty() ? "" : ",") + "{\"path\":" + gojson::quote(path) + ",\"size\":" + std::to_string(size) + "}";
			api::send(out, 0, "success", "{\"images\":[" + json + "]}");
		});
	}, admin));
	router.add("GET", "/api/storage/card/image", auth::guarded([](http::Request &, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		api::send(res, 0, "success", status_json());
	}, admin));
	router.add("POST", "/api/storage/card/image", auth::guarded(start, admin));
	router.add("POST", "/api/storage/card/image/cancel", auth::guarded([](http::Request &, http::Response &res) {
		{
			std::lock_guard lock(state.mu);
			if (state.running) state.canceled = true;
		}
		api::ok(res);
	}, admin));
}

} // namespace nkos::storage::card
