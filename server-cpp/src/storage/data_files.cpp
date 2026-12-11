// The files of /data for the administrator, where the images and downloads are: GET /api/files lists a directory,
// GET /api/files/download sends a file, POST /api/files/upload writes a new one, POST /api/files/mkdir and
// /api/files/delete make a folder and remove a file or an empty folder. GET /api/files/available tells whether
// the card is there. Paths are relative to /data, as the user disk's are to its root.
//
// Every operation opens the card's data partition first and resolves names beneath that descriptor: without the
// card /data is an empty read-only tmpfs (nanokvm-storage), and a name never reaches the root file system. The
// NanoKVM's own entries are neither listed nor reached: names that begin with a dot (.nanokvm with the user disk,
// the torrent pieces, the uploads' staging folder; the image list hides them too) and the capture settings,
// sensor_cfg.ini. exFAT ignores case and trailing dots, so a name with a trailing dot is refused and the settings
// file is also recognised by its identity. An image in a virtual drive is not deleted.

#include "storage/internal.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "http/upload.hpp"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <linux/fs.h>
#include <linux/magic.h>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <vector>

namespace nkos::storage {

void add_data_file_routes(http::Router &router);

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::size_t page_size = 200;                 // the user disk's page
constexpr std::size_t max_entries = 100000;            // a directory is read whole, to be sorted
constexpr std::uint64_t space_reserve = 16ull << 20;   // left free on the card
constexpr std::uint64_t space_check = 4ull << 20;      // free space read again after this much of an upload
constexpr auto upload_stall = std::chrono::seconds(60);
// Read by the capture library through /mnt/data (firmware/alpine/openrc/nanokvm-storage).
constexpr std::string_view capture_settings = "sensor_cfg.ini";
// Where uploads are written before they get their name; emptied before the first upload of a run.
constexpr const char *staging = ".nanokvm-uploads";

// Why a request failed: the reason the page shows (the user disk's words, "inUse" and "unavailable"), the detail
// for the log.
struct Failure {
	const char *reason = nullptr;
	std::string detail;
	explicit operator bool() const { return reason != nullptr; }
};

std::string absolute(const std::string &name) { return name == "." ? image_directory : image_directory + "/" + name; }

Failure errno_failure(const char *op, const std::string &name, int e)
{
	const char *reason = "io";
	if (e == ENOENT || e == ENOTDIR) reason = "missing";
	else if (e == EEXIST) reason = "exists";
	else if (e == ENOTEMPTY) reason = "notEmpty";
	else if (e == ENOSPC || e == EDQUOT) reason = "space";
	else if (e == EINVAL || e == ENAMETOOLONG) reason = "path";  // a name exFAT does not take, such as one with "<>
	return {reason, std::string(op) + " " + absolute(name) + ": " + go::errno_text(e)};
}

// The directory entry has already changed. Keep the operation's result and log a failed flush.
void sync_directory(int fd, const std::string &name)
{
	if (::fsync(fd) != 0)
		log::warn("data files: sync directory for {}: {}", absolute(name), go::errno_text(errno));
}

Failure error_failure(const char *op, const std::string &name, const Error &e)
{
	return e.sys ? errno_failure(op, name, e.sys) : Failure{"io", std::string(op) + " " + absolute(name) + ": " + e.text};
}

Failure path_failure() { return {"path", "invalid path"}; }

void answer(http::Response &res, const Failure &f)
{
	log::warn("data files ({}): {}", f.reason, f.detail);
	api::err(res, std::string_view(f.reason) == "path" ? -1 : -3, f.reason);
}

// An entry of the NanoKVM's own by its name. top: directly in /data.
bool own_entry(std::string_view name, bool top)
{
	return name.starts_with('.') || (top && go::equal_fold(std::string(name), std::string(capture_settings)));
}

// The path below /data that the query names, "." for /data itself: no empty, "." or ".." element and no NUL, so a
// path means what it reads; no element that ends with a dot, which exFAT drops (so "x." would be "x"); none of the
// NanoKVM's own entries.
bool parse_path(const std::string &value, std::string &name)
{
	if (value.empty() || value == ".") {
		name = ".";
		return true;
	}
	if (value.size() > 4096 || value.starts_with('/') || value.find('\0') != std::string::npos) return false;
	for (std::size_t start = 0;;) {
		auto slash = value.find('/', start);
		auto part = std::string_view(value).substr(start, slash == std::string::npos ? std::string_view::npos : slash - start);
		if (part.empty() || part.size() > 255 || part.ends_with('.') || own_entry(part, start == 0)) return false;
		if (slash == std::string::npos) break;
		start = slash + 1;
	}
	name = value;
	return true;
}

std::string base_name(const std::string &name)
{
	auto slash = name.rfind('/');
	return slash == std::string::npos ? name : name.substr(slash + 1);
}

struct Fd {
	int fd = -1;
	Fd() = default;
	Fd(const Fd &) = delete;
	Fd &operator=(const Fd &) = delete;
	~Fd()
	{
		if (fd >= 0) ::close(fd);
	}
};

// The card's data partition for one operation: not the root file system's /data directory or the tmpfs put there
// without the card.
Failure open_root(Fd &root)
{
	root.fd = ::open(image_directory.c_str(), O_PATH | O_DIRECTORY | O_CLOEXEC);
	if (root.fd < 0) return {"unavailable", "open " + image_directory + ": " + go::errno_text(errno)};
	struct stat data{}, top{};
	struct statfs fs{};
	if (::fstat(root.fd, &data) != 0 || ::stat("/", &top) != 0 || ::fstatfs(root.fd, &fs) != 0)
		return {"unavailable", "stat " + image_directory + ": " + go::errno_text(errno)};
	if (data.st_dev == top.st_dev || fs.f_type == TMPFS_MAGIC)
		return {"unavailable", image_directory + " is not the card's data partition"};
	return {};
}

// name's first element is not the capture settings under another spelling exFAT takes for the same file.
Failure guard_top(int root, const std::string &name)
{
	if (name == ".") return {};
	std::string first = name.substr(0, name.find('/'));
	struct stat entry{}, settings{};
	if (::fstatat(root, first.c_str(), &entry, AT_SYMLINK_NOFOLLOW) != 0) return {};
	if (::fstatat(root, std::string(capture_settings).c_str(), &settings, AT_SYMLINK_NOFOLLOW) != 0) return {};
	if (entry.st_dev == settings.st_dev && entry.st_ino == settings.st_ino) return path_failure();
	return {};
}

// The data partition and the first element checked: what every operation starts with.
Failure open_checked(Fd &root, const std::string &name)
{
	if (auto f = open_root(root)) return f;
	return guard_top(root.fd, name);
}

// The directory that holds name (beneath root), and name's last element.
struct Parent {
	Fd dir;
	std::string base;
};

Failure open_parent(int root, const std::string &name, Parent &p)
{
	if (name == ".") return path_failure();
	auto slash = name.rfind('/');
	std::string dir = slash == std::string::npos ? "." : name.substr(0, slash);
	p.base = base_name(name);
	if (auto e = beneath_open(root, dir, O_RDONLY | O_DIRECTORY, p.dir.fd)) return error_failure("open", dir, e);
	return {};
}

// The whole directory, sorted (folders first, then by name), and the page of it from offset. Files and folders
// only, as on the user disk.
Failure list(const std::string &name, std::size_t offset, std::string &json)
{
	Fd root;
	if (auto f = open_checked(root, name)) return f;
	int fd = -1;
	if (auto e = beneath_open(root.fd, name, O_RDONLY | O_DIRECTORY, fd)) return error_failure("open", name, e);
	DIR *d = ::fdopendir(fd);
	if (!d) {
		int e = errno;
		::close(fd);
		return errno_failure("open", name, e);
	}
	struct Entry {
		std::string name;
		bool directory;
		std::int64_t size, modified;
	};
	std::vector<Entry> entries;
	bool truncated = false;
	while (dirent *de = ::readdir(d)) {
		std::string n = de->d_name;
		if (own_entry(n, name == ".")) continue;  // also "." and ".."
		if (entries.size() == max_entries) {
			truncated = true;
			break;
		}
		struct stat st{};
		if (::fstatat(::dirfd(d), n.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) continue;  // gone meanwhile
		if (!S_ISDIR(st.st_mode) && !S_ISREG(st.st_mode)) continue;
		entries.push_back({n, S_ISDIR(st.st_mode), st.st_size, st.st_mtim.tv_sec});
	}
	struct statvfs sv{};
	bool space = ::fstatvfs(::dirfd(d), &sv) == 0;
	::closedir(d);
	std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
		if (a.directory != b.directory) return a.directory;
		return a.name < b.name;
	});
	std::size_t first = std::min(offset, entries.size()), last = std::min(first + page_size, entries.size());
	json = "{\"offset\":" + std::to_string(offset) + ",\"next\":" + (last < entries.size() ? "true" : "false") +
	       ",\"truncated\":" + (truncated ? "true" : "false") + ",\"path\":" + gojson::quote(name) + ",\"entries\":[";
	for (std::size_t i = first; i < last; i++) {
		const auto &e = entries[i];
		json += std::string(i > first ? "," : "") + "{\"name\":" + gojson::quote(e.name) + ",\"directory\":" +
		        (e.directory ? "true" : "false") + ",\"size\":" + std::to_string(e.size) + ",\"modifiedAt\":" +
		        gojson::quote(go::rfc3339(e.modified)) + "}";
	}
	std::uint64_t free = space ? std::uint64_t(sv.f_bavail) * sv.f_frsize : 0;
	std::uint64_t total = space ? std::uint64_t(sv.f_blocks) * sv.f_frsize : 0;
	json += "],\"free\":" + std::to_string(free) + ",\"total\":" + std::to_string(total) + "}";
	return {};
}

std::string random_text()
{
	static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
	std::random_device rd;
	std::string s;
	for (int i = 0; i < 26; i++) s += alphabet[rd() % 32];
	return s;
}

// The staging folder, emptied before its first use in a run: what a crash or a power loss left there. Uploads run
// one at a time, so nothing of this run is there yet; a cleanup that fails is tried again by the next upload.
Failure open_staging(int root, Fd &stage)
{
	static std::atomic<bool> emptied{false};
	if (::mkdirat(root, staging, 0700) != 0 && errno != EEXIST) return errno_failure("mkdir", staging, errno);
	if (auto e = beneath_open(root, staging, O_RDONLY | O_DIRECTORY, stage.fd)) return error_failure("open", staging, e);
	if (emptied.load()) return {};
	int fd = ::dup(stage.fd);
	DIR *d = fd < 0 ? nullptr : ::fdopendir(fd);
	if (!d) {
		int e = errno;
		if (fd >= 0) ::close(fd);
		return errno_failure("read", staging, e);
	}
	std::vector<std::string> names;
	for (;;) {
		errno = 0;
		dirent *de = ::readdir(d);
		if (!de) break;
		if (std::string_view(de->d_name) != "." && std::string_view(de->d_name) != "..") names.push_back(de->d_name);
	}
	int read_error = errno;
	::closedir(d);
	if (read_error) return errno_failure("read", staging, read_error);
	for (const auto &n : names) {
		if (::unlinkat(stage.fd, n.c_str(), 0) != 0) return errno_failure("remove", std::string(staging) + "/" + n, errno);
		log::info("data files: removed an unfinished upload {}", n);
	}
	emptied.store(true);
	return {};
}

// An upload's file: written in the staging folder, moved to its name at the end without replacing anything there,
// removed if the upload does not finish.
struct Target {
	std::string name, temp;
	Fd root, stage;
	Parent parent;
	std::shared_ptr<http::FileWriter> writer;
	std::uint64_t capacity = 0;
	bool created = false, published = false;

	Failure open(std::optional<std::uint64_t> length)
	{
		if (auto f = open_checked(root, name)) return f;
		if (auto f = open_parent(root.fd, name, parent)) return f;
		struct stat st{};
		if (::fstatat(parent.dir.fd, parent.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0) return errno_failure("create", name, EEXIST);
		if (errno != ENOENT) return errno_failure("lstat", name, errno);
		// Before the free space is measured: what a previous run left there counts against it.
		if (auto f = open_staging(root.fd, stage)) return f;
		struct statvfs sv{};
		if (::fstatvfs(root.fd, &sv) != 0) return errno_failure("statvfs", ".", errno);
		std::uint64_t free = std::uint64_t(sv.f_bavail) * sv.f_frsize;
		capacity = free > space_reserve ? free - space_reserve : 0;
		if (length && *length > capacity) return {"space", "no room for " + std::to_string(*length) + " bytes in " + absolute(name)};
		temp = random_text();
		int fd = ::openat(stage.fd, temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
		if (fd < 0) return errno_failure("create", std::string(staging) + "/" + temp, errno);
		::close(fd);
		created = true;
		std::string error;
		// Through the staging folder's descriptor: the card opened above, whatever happens to /data meanwhile.
		writer = http::FileWriter::open("/proc/self/fd/" + std::to_string(stage.fd) + "/" + temp, O_NOFOLLOW | O_TRUNC, 0644, error);
		if (!writer) return {"io", "open " + temp + ": " + error};
		return {};
	}

	// Sample the card first: writes that have already reduced free space must not count as pending as well.
	Failure check_space(std::uint64_t total) const
	{
		struct statvfs sv{};
		if (::fstatvfs(root.fd, &sv) != 0) return errno_failure("statvfs", ".", errno);
		std::uint64_t free = std::uint64_t(sv.f_bavail) * sv.f_frsize;
		std::uint64_t written = writer ? writer->written() : 0;
		std::uint64_t pending = total > written ? total - written : 0;
		if (free < space_reserve || pending > free - space_reserve)
			return {"space", "insufficient free space for " + absolute(name)};
		return {};
	}

	// After the last byte is on the card: the reserve is still free, or nothing is published.
	Failure publish()
	{
		if (auto f = check_space(0)) return f;
		if (::syscall(SYS_renameat2, stage.fd, temp.c_str(), parent.dir.fd, parent.base.c_str(), RENAME_NOREPLACE) != 0)
			return errno_failure("rename", name, errno);
		published = true;
		sync_directory(parent.dir.fd, name);
		sync_directory(stage.fd, name);
		return {};
	}

	~Target()
	{
		writer.reset();
		if (created && !published) ::unlinkat(stage.fd, temp.c_str(), 0);
	}
};

Failure write_failure(const std::string &name, const http::WriteError &error)
{
	if (error.file_errno) return errno_failure("write", name, error.file_errno);
	return {"io", "write " + absolute(name) + ": " + error.message};
}

// The running upload, if any (loop thread): one at a time, so that two do not count on the same free space.
std::weak_ptr<void> running_upload;

// POST /api/files/upload: the raw body, streamed to the card (http/upload.hpp), as the offline update's upload.
class Upload final : public http::BodySink, public std::enable_shared_from_this<Upload> {
public:
	Upload(const http::Request &req, const http::Response &res, std::string name, std::optional<std::uint64_t> length)
	    : id_(req.id), headers_(res.headers), name_(std::move(name)), length_(length) {}

	// Held while the upload object lives: its file is removed or published by then.
	std::shared_ptr<int> slot = std::make_shared<int>();

	void open()
	{
		auto self = shared_from_this();
		loop::blocking([self] {
			auto target = std::make_shared<Target>();
			target->name = self->name_;
			auto failure = target->open(self->length_);
			loop::post([self, target = std::move(target), failure]() mutable { self->opened(std::move(target), failure); });
		});
	}

	void data(std::string_view chunk) override
	{
		if (done_) return;
		last_input_ = Clock::now();
		received_ += chunk.size();
		if (!target_) {
			// Even with the body held, one initial HTTP/2 window may arrive.
			if (received_ > (1u << 20)) return fail({"io", "too much data before the file was open"});
			prefix_.append(chunk);
			return;
		}
		append(chunk);
	}

	void end(http::Request &) override
	{
		ended_ = true;
		if (!done_ && target_) finish();
	}

	void aborted() override
	{
		if (done_) return;
		done_ = true;
		drop();
	}

private:
	std::uint64_t id_, received_ = 0, checked_ = 0;
	decltype(http::Response::headers) headers_;
	std::string name_, prefix_;
	std::optional<std::uint64_t> length_;
	Clock::time_point last_input_ = Clock::now();
	std::shared_ptr<Target> target_;
	bool done_ = false, ended_ = false;

	void opened(std::shared_ptr<Target> target, const Failure &failure)
	{
		target_ = std::move(target);
		if (done_) return drop();
		if (failure) return fail(failure);
		target_->writer->feeds(id_, [weak = weak_from_this()] {
			if (auto self = weak.lock(); self && !self->done_ && !self->target_->writer->resume())
				self->fail({"io", "could not resume the upload"});
		});
		append(prefix_);
		std::string().swap(prefix_);
		if (done_) return;
		if (!http::pause_request_body(id_, false)) return fail({"io", "could not resume the upload"});
		if (ended_) return finish();
		check_stall();
	}

	void append(std::string_view chunk)
	{
		if (received_ > target_->capacity) return fail({"space", absolute(name_) + " outgrew the free space"});
		if (received_ - checked_ >= space_check) {
			checked_ = received_;
			if (auto f = target_->check_space(std::max(received_, length_.value_or(0)))) return fail(f);
		}
		if (auto error = target_->writer->write(chunk)) fail(write_failure(name_, error));
	}

	void check_stall()
	{
		loop::after(std::chrono::seconds(30), [weak = weak_from_this()] {
			auto self = weak.lock();
			if (!self || self->done_) return;
			if (self->target_->writer->holding()) self->last_input_ = Clock::now();
			if (Clock::now() - self->last_input_ >= upload_stall) self->fail({"io", "upload of " + absolute(self->name_) + " stalled"});
			else self->check_stall();
		});
	}

	// The target goes on the blocking pool: its destructor removes the temporary file.
	void drop()
	{
		if (!target_) return;
		if (target_->writer) target_->writer->abort();
		loop::blocking([target = std::move(target_)] {});
	}

	void respond(const Failure &failure) const
	{
		http::Response res;
		res.headers = headers_;
		if (failure) answer(res, failure);
		else api::ok(res);
		http::complete(id_, std::move(res));
	}

	void fail(const Failure &failure)
	{
		aborted();
		respond(failure);
	}

	void finish()
	{
		if (length_ && *length_ != received_) return fail({"io", "incomplete upload of " + absolute(name_)});
		done_ = true;
		auto self = shared_from_this();
		target_->writer->finish([self](const http::WriteError &error) {
			loop::blocking([self, target = std::move(self->target_), error] {
				target->writer.reset();
				Failure failure = error ? write_failure(self->name_, error) : target->publish();
				self->respond(failure);
			});
		});
	}
};

// The upload of a request: nullptr with the refusal in res. hold: the body is still to come (the upload route).
std::shared_ptr<Upload> begin_upload(http::Request &req, http::Response &res, bool hold)
{
	std::string name;
	if (!parse_path(req.query_value("path"), name) || name == ".") {
		answer(res, path_failure());
		return nullptr;
	}
	if (!running_upload.expired()) {
		answer(res, {"busy", "another upload is running"});
		return nullptr;
	}
	std::optional<std::uint64_t> length;
	if (auto h = req.header("content-length"); !h.empty()) {
		std::uint64_t n = 0;
		auto [end, ec] = std::from_chars(h.data(), h.data() + h.size(), n);
		if (ec != std::errc{} || end != h.data() + h.size()) {
			answer(res, {"io", "invalid Content-Length"});
			return nullptr;
		}
		length = n;
	}
	if (hold && !http::pause_request_body(req.id, true)) {
		answer(res, {"io", "could not hold the upload"});
		return nullptr;
	}
	auto upload = std::make_shared<Upload>(req, res, name, length);
	running_upload = upload->slot;
	upload->open();
	return upload;
}

// A file (not one in a virtual drive: remove_image checks under the gadget's lock) or an empty folder.
Failure remove_entry(const std::string &name)
{
	Fd root;
	if (auto f = open_checked(root, name)) return f;
	Parent p;
	if (auto f = open_parent(root.fd, name, p)) return f;
	struct stat st{};
	if (::fstatat(p.dir.fd, p.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) return errno_failure("lstat", name, errno);
	if (S_ISDIR(st.st_mode)) {
		if (::unlinkat(p.dir.fd, p.base.c_str(), AT_REMOVEDIR) != 0) return errno_failure("remove", name, errno);
		sync_directory(p.dir.fd, name);
		return {};
	}
	// Through the parent's descriptor: the file on the card opened above.
	if (auto e = remove_image("/proc/self/fd/" + std::to_string(p.dir.fd) + "/" + p.base)) {
		if (e.tag == "in-use") return {"inUse", e.text};
		return error_failure("remove", name, e);
	}
	return {};
}

// exists_ok: a folder of that name is success (a folder upload); a file of that name is still an error.
Failure make_directory(const std::string &name, bool exists_ok)
{
	Fd root;
	if (auto f = open_checked(root, name)) return f;
	Parent p;
	if (auto f = open_parent(root.fd, name, p)) return f;
	if (::mkdirat(p.dir.fd, p.base.c_str(), 0755) == 0) {
		sync_directory(p.dir.fd, name);
		return {};
	}
	int e = errno;
	struct stat st{};
	if (exists_ok && e == EEXIST && ::fstatat(p.dir.fd, p.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISDIR(st.st_mode))
		return {};
	return errno_failure("mkdir", name, e);
}

// A POST that changes one path: the answer from fn on the blocking pool.
http::Handler change(std::function<Failure(const std::string &name, bool exists_ok)> fn)
{
	return [fn](http::Request &req, http::Response &res) {
		std::string name;
		if (!parse_path(req.query_value("path"), name) || name == ".") return answer(res, path_failure());
		bool exists_ok = req.query_value("existsOk") == "1";
		http::defer(req, res, [fn, name, exists_ok](http::Response &out) {
			if (auto f = fn(name, exists_ok)) return answer(out, f);
			api::ok(out);
		});
	};
}

// GET /api/files/download: the file through a stream that follows the administrator's session, as the user disk's
// download: sign-out, a revoked or changed account or the token's expiry ends it.
void download(http::Request &req, http::Response &res)
{
	std::string name;
	if (!parse_path(req.query_value("path"), name) || name == ".") return answer(res, path_failure());
	res.pending = true;
	auto stream = std::make_shared<http::Stream>();
	auto revoked = std::make_shared<std::atomic<bool>>(false);
	auto session = auth::join_session(req, [stream, revoked] {
		revoked->store(true);
		stream->abort();
	});
	stream->on_close = [session] { auth::leave_session(session); };
	loop::blocking([id = req.id, headers = res.headers, name, stream, revoked, session] {
		// A stream that was never attached never closes: an error answered without it, or a client that left
		// first. This runs on the loop after the response of this thread, whichever it was.
		struct Leave {
			std::shared_ptr<http::Stream> stream;
			std::uint64_t session;
			~Leave()
			{
				loop::post([st = stream, s = session] {
					if (!st->wsi_) auth::leave_session(s);
				});
			}
		} leave{stream, session};
		auto fail = [&](const Failure &f) {
			http::Response out;
			out.headers = headers;
			answer(out, f);
			http::complete(id, std::move(out));
		};
		Fd root, file;
		if (auto f = open_checked(root, name)) return fail(f);
		if (auto e = beneath_open(root.fd, name, O_RDONLY | O_NONBLOCK, file.fd)) return fail(error_failure("open", name, e));
		struct stat st{};
		if (::fstat(file.fd, &st) != 0) return fail(errno_failure("stat", name, errno));
		if (!S_ISREG(st.st_mode)) return fail(path_failure());
		http::Response out;
		out.headers = headers;
		// Never shown by the browser: an uploaded page must not run on the device's origin.
		out.set_header("Content-Disposition", go::format_media_type("attachment", "filename", base_name(name)));
		out.content_type = "application/octet-stream";
		out.set_header("X-Content-Type-Options", "nosniff");
		out.set_header("Cache-Control", "no-store");
		out.set_header("Content-Length", std::to_string(st.st_size));
		out.stream = stream;
		http::complete(id, std::move(out));
		if (auto e = pump_file(id, stream, revoked, file.fd, st.st_size, absolute(name)))
			log::warn("data files: download of {}: {}", absolute(name), e.text);
	});
}

} // namespace

void add_data_file_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/files/available", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			Fd root;
			bool available = !open_root(root);
			api::send(out, 0, "success", std::string("{\"available\":") + (available ? "true" : "false") + "}");
		});
	}, admin));
	router.add("GET", "/api/files", auth::guarded([](http::Request &req, http::Response &res) {
		std::string name;
		if (!parse_path(req.query_value("path"), name)) return answer(res, path_failure());
		std::size_t offset = 0;
		if (auto raw = req.query_value("offset"); !raw.empty()) {
			auto [end, ec] = std::from_chars(raw.data(), raw.data() + raw.size(), offset);
			if (ec != std::errc{} || end != raw.data() + raw.size() || offset > max_entries) return answer(res, path_failure());
		}
		res.set_header("Cache-Control", "no-store");
		http::defer(req, res, [name, offset](http::Response &out) {
			std::string json;
			if (auto f = list(name, offset, json)) return answer(out, f);
			api::send(out, 0, "success", json);
		});
	}, admin));
	router.add("GET", "/api/files/download", auth::guarded(download, admin));
	auto upload = [](http::Request &req, http::Response &res) -> std::shared_ptr<http::BodySink> {
		return begin_upload(req, res, true);
	};
	router.upload("POST", "/api/files/upload", auth::guarded_upload(upload, admin));
	// A request without a body never reaches the upload route: an empty file.
	router.add("POST", "/api/files/upload", auth::guarded([](http::Request &req, http::Response &res) {
		auto upload = begin_upload(req, res, false);
		if (!upload) return;
		res.pending = true;
		if (!req.body.empty()) upload->data(req.body);
		upload->end(req);
	}, admin));
	router.add("POST", "/api/files/mkdir", auth::guarded(change(make_directory), admin));
	router.add("POST", "/api/files/delete",
	           auth::guarded(change([](const std::string &name, bool) { return remove_entry(name); }), admin));
}

} // namespace nkos::storage
