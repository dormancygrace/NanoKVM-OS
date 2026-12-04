// The files of /data for the administrator, where the images and downloads are: GET /api/files lists a directory,
// GET /api/files/download sends a file, POST /api/files/upload writes a new one, POST /api/files/mkdir and
// /api/files/delete make a folder and remove a file or an empty folder. GET /api/files/available tells whether
// the card is there. Paths are relative to /data, as the user disk's are to its root. The NanoKVM's own entries are
// neither listed nor reached: names that begin with a dot (.nanokvm with the user disk, the torrent pieces, an
// upload's temporary file; the image list hides them too) and the capture settings, sensor_cfg.ini. An image in a
// virtual drive is not deleted.

#include "storage/internal.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "http/upload.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <linux/magic.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <vector>

namespace nkos::storage {

void add_data_file_routes(http::Router &router);

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::size_t page_size = 200;                 // the user disk's page
constexpr std::size_t max_entries = 100000;            // a directory is read whole, to be sorted
constexpr std::uint64_t space_reserve = 16ull << 20;   // left free on the card
constexpr auto upload_stall = std::chrono::seconds(60);
// Read by the capture library through /mnt/data (firmware/alpine/openrc/nanokvm-storage).
constexpr std::string_view capture_settings = "sensor_cfg.ini";

// Why a request failed: the reason the page shows (the user disk's words, and "inUse"), the detail for the log.
struct Failure {
	const char *reason = nullptr;
	std::string detail;
	explicit operator bool() const { return reason != nullptr; }
};

// An entry of the NanoKVM's own, whatever its case (exFAT does not tell them apart). top: directly in /data.
bool own_entry(std::string_view name, bool top)
{
	return name.starts_with('.') || (top && go::equal_fold(std::string(name), std::string(capture_settings)));
}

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

Failure path_failure() { return {"path", "invalid path"}; }

void answer(http::Response &res, const Failure &f)
{
	log::warn("data files ({}): {}", f.reason, f.detail);
	api::err(res, std::string_view(f.reason) == "path" ? -1 : -3, f.reason);
}

// The path below /data that the query names, "." for /data itself: no empty, "." or ".." element and no NUL, so a
// path means what it reads, and none of the NanoKVM's own entries.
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
		if (part.empty() || part == "." || part == ".." || part.size() > 255) return false;
		if (own_entry(part, start == 0)) return false;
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

// The directory that holds name, and name's last element.
struct Parent {
	int fd = -1;
	std::string base;
	Parent() = default;
	Parent(const Parent &) = delete;
	Parent &operator=(const Parent &) = delete;
	~Parent()
	{
		if (fd >= 0) ::close(fd);
	}
};

Failure open_parent(const std::string &name, Parent &p)
{
	if (name == ".") return path_failure();
	auto slash = name.rfind('/');
	std::string dir = slash == std::string::npos ? "." : name.substr(0, slash);
	p.base = base_name(name);
	p.fd = ::open(absolute(dir).c_str(), O_PATH | O_DIRECTORY | O_CLOEXEC);
	if (p.fd < 0) return errno_failure("open", dir, errno);
	return {};
}

// The whole directory, sorted (folders first, then by name), and the page of it from offset. Files and folders
// only, as on the user disk.
Failure list(const std::string &name, std::size_t offset, std::string &json)
{
	int fd = ::open(absolute(name).c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd < 0) return errno_failure("open", name, errno);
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
		if (own_entry(n, name == ".")) continue;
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

// An upload's file: written under a temporary name next to the target, renamed to it at the end, removed if the
// upload does not finish. An existing file is never replaced.
struct Target {
	std::string name, temp;
	Parent parent;
	std::shared_ptr<http::FileWriter> writer;
	std::uint64_t capacity = 0;
	bool created = false, published = false;

	Failure open(std::optional<std::uint64_t> length)
	{
		if (auto f = open_parent(name, parent)) return f;
		struct stat st{};
		if (::fstatat(parent.fd, parent.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0) return errno_failure("create", name, EEXIST);
		if (errno != ENOENT) return errno_failure("lstat", name, errno);
		struct statvfs sv{};
		if (::fstatvfs(parent.fd, &sv) != 0) return errno_failure("statvfs", name, errno);
		std::uint64_t free = std::uint64_t(sv.f_bavail) * sv.f_frsize;
		capacity = free > space_reserve ? free - space_reserve : 0;
		if (length && *length > capacity) return {"space", "no room for " + std::to_string(*length) + " bytes in " + absolute(name)};
		temp = ".upload-" + random_text();
		int fd = ::openat(parent.fd, temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
		if (fd < 0) return errno_failure("create", name, errno);
		::close(fd);
		created = true;
		std::string error;
		// Through the parent's descriptor: the same directory whatever happens to the path meanwhile.
		writer = http::FileWriter::open("/proc/self/fd/" + std::to_string(parent.fd) + "/" + temp, O_NOFOLLOW | O_TRUNC, 0644, error);
		if (!writer) return {"io", "open " + temp + ": " + error};
		return {};
	}

	Failure publish()
	{
		struct stat st{};
		if (::fstatat(parent.fd, parent.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0) return errno_failure("create", name, EEXIST);
		if (::renameat(parent.fd, temp.c_str(), parent.fd, parent.base.c_str()) != 0) return errno_failure("rename", name, errno);
		published = true;
		return {};
	}

	~Target()
	{
		writer.reset();
		if (created && !published) ::unlinkat(parent.fd, temp.c_str(), 0);
	}
};

Failure write_failure(const std::string &name, const http::WriteError &error)
{
	if (error.file_errno) return errno_failure("write", name, error.file_errno);
	return {"io", "write " + absolute(name) + ": " + error.message};
}

// POST /api/files/upload: the raw body, streamed to the card (http/upload.hpp), as the offline update's upload.
class Upload final : public http::BodySink, public std::enable_shared_from_this<Upload> {
public:
	Upload(const http::Request &req, const http::Response &res, std::string name, std::optional<std::uint64_t> length)
	    : id_(req.id), headers_(res.headers), name_(std::move(name)), length_(length) {}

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
	std::uint64_t id_, received_ = 0;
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
	upload->open();
	return upload;
}

// A file (not one in a virtual drive: remove_image checks under the gadget's lock) or an empty folder.
Failure remove_entry(const std::string &name)
{
	std::string path = absolute(name);
	struct stat st{};
	if (::lstat(path.c_str(), &st) != 0) return errno_failure("lstat", name, errno);
	if (S_ISDIR(st.st_mode)) return ::rmdir(path.c_str()) == 0 ? Failure{} : errno_failure("remove", name, errno);
	if (auto e = remove_image(path)) {
		if (e.tag == "in-use") return {"inUse", e.text};
		if (e.sys) return errno_failure("remove", name, e.sys);
		return {"io", e.text};
	}
	return {};
}

// exists_ok: a folder of that name is success (a folder upload); a file of that name is still an error.
Failure make_directory(const std::string &name, bool exists_ok)
{
	Parent p;
	if (auto f = open_parent(name, p)) return f;
	if (::mkdirat(p.fd, p.base.c_str(), 0755) == 0) return {};
	int e = errno;
	struct stat st{};
	if (exists_ok && e == EEXIST && ::fstatat(p.fd, p.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISDIR(st.st_mode))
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

} // namespace

void add_data_file_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/files/available", auth::guarded([](http::Request &, http::Response &res) {
		// Without the card /data is an empty read-only tmpfs (nanokvm-storage): the card is a mount of its own.
		struct stat data{}, top{};
		struct statfs fs{};
		bool available = ::stat(image_directory.c_str(), &data) == 0 && ::stat("/", &top) == 0 &&
		                 data.st_dev != top.st_dev && ::statfs(image_directory.c_str(), &fs) == 0 &&
		                 fs.f_type != TMPFS_MAGIC;
		api::send(res, 0, "success", std::string("{\"available\":") + (available ? "true" : "false") + "}");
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
	router.add("GET", "/api/files/download", auth::guarded([](http::Request &req, http::Response &res) {
		std::string name;
		if (!parse_path(req.query_value("path"), name) || name == ".") return answer(res, path_failure());
		http::defer(req, res, [name](http::Response &out) {
			struct stat st{};
			if (::stat(absolute(name).c_str(), &st) != 0) return answer(out, errno_failure("stat", name, errno));
			// A regular file only: the server opens it on its loop, where anything else could block.
			if (!S_ISREG(st.st_mode)) return answer(out, path_failure());
			// Never shown by the browser: an uploaded page must not run on the device's origin.
			out.set_header("Content-Disposition", go::format_media_type("attachment", "filename", base_name(name)));
			out.set_header("X-Content-Type-Options", "nosniff");
			out.set_header("Cache-Control", "no-store");
			out.status = 200;
			out.content_type = "application/octet-stream";
			out.file = absolute(name);
			out.done = true;
		});
	}, admin));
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
