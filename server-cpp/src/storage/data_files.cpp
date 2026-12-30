// The files of /data for the administrator, where the images and downloads are, and those of the memory card in the
// second slot (volume=card, storage/card.hpp): GET /api/files lists a directory, GET /api/files/download sends a file,
// POST /api/files/upload writes a new one, POST /api/files/mkdir, /api/files/rename and /api/files/delete make a folder,
// give an entry another name and remove a file or an empty folder; whole folders and copies are jobs (file_jobs.cpp).
// GET /api/files/available tells whether /data is there. Paths are relative to /data or to the card, as the user
// disk's are to its root. GET /api/storage/card and POST .../card/mount, eject and format are the card's own.
//
// Every operation opens the card's data partition first and resolves names beneath that descriptor: without the
// card /data is an empty read-only tmpfs (nanokvm-storage), and a name never reaches the root file system. The
// NanoKVM's own entries are neither listed nor reached: names that begin with a dot (.nanokvm with the user disk,
// the torrent pieces, the uploads' staging folder; the image list hides them too) and the capture settings,
// sensor_cfg.ini. exFAT ignores case and trailing dots, so a name with a trailing dot is refused and the settings
// file is also recognised by its identity. An image in a virtual drive is not deleted.

#include "storage/data_files.hpp"

#include "storage/card.hpp"
#include "storage/card_copies.hpp"
#include "storage/card_image.hpp"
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
#include <mutex>
#include <optional>
#include <random>
#include <set>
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

using namespace files;

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::size_t page_size = 200;                 // the user disk's page
constexpr std::size_t max_entries = 100000;            // a directory is read whole, to be sorted
constexpr std::size_t names_at_once = 256;             // of a folder that is removed
constexpr int max_depth = 256;                         // each level keeps a descriptor
constexpr std::uint64_t space_check = 4ull << 20;      // free space read again after this much of an upload
constexpr auto upload_stall = std::chrono::seconds(60);
// Read by the capture library through /mnt/data (firmware/alpine/openrc/nanokvm-storage).
constexpr std::string_view capture_settings = "sensor_cfg.ini";
// Where uploads and copies are written before they get their name.
constexpr const char *staging = ".nanokvm-uploads";

// What this run has in the staging folders: the rest there is of an earlier one.
std::mutex staged_mutex;
std::set<std::string> staged;

// An entry of the NanoKVM's own by its name. top: directly in the root.
bool own_entry(std::string_view name, Place place, bool top)
{
	return name.starts_with('.') ||
	       (top && place == Place::data && go::equal_fold(std::string(name), std::string(capture_settings)));
}

} // namespace

namespace files {

Fd::~Fd()
{
	if (fd >= 0) ::close(fd);
}

bool parse_place(const std::string &value, Place &place)
{
	place = value == "card" ? Place::card : Place::data;
	return value.empty() || value == "data" || value == "card";
}

bool parse_sequence(const std::string &value, std::uint64_t &sequence)
{
	auto [end, ec] = std::from_chars(value.data(), value.data() + value.size(), sequence);
	return ec == std::errc{} && end == value.data() + value.size() && sequence;
}

std::string Where::absolute() const
{
	const std::string &root = place == Place::card ? card::mount_point : image_directory;
	return name == "." ? root : root + "/" + name;
}

Failure errno_failure(const char *op, const Where &where, int e)
{
	const char *reason = "io";
	if (e == ENOENT || e == ENOTDIR) reason = "missing";
	else if (e == EEXIST) reason = "exists";
	else if (e == ENOTEMPTY) reason = "notEmpty";
	else if (e == ENOSPC || e == EDQUOT) reason = "space";
	else if (e == EINVAL || e == ENAMETOOLONG) reason = "path";  // a name exFAT does not take, such as one with "<>
	else if (e == EROFS) reason = "readOnly";
	else if (e == EFBIG) reason = "tooLarge";  // 4 GiB on FAT
	return {reason, std::string(op) + " " + where.absolute() + ": " + go::errno_text(e)};
}

// The directory entry has already changed. Keep the operation's result and log a failed flush.
bool sync_directory(int fd, const Where &where)
{
	if (::fsync(fd) == 0) return true;
	log::warn("data files: sync directory for {}: {}", where.absolute(), go::errno_text(errno));
	return false;
}

Failure error_failure(const char *op, const Where &where, const Error &e)
{
	return e.sys ? errno_failure(op, where, e.sys) : Failure{"io", std::string(op) + " " + where.absolute() + ": " + e.text};
}

Failure path_failure() { return {"path", "invalid path"}; }

void answer(http::Response &res, const Failure &f)
{
	log::warn("data files ({}): {}", f.reason, f.detail);
	api::err(res, std::string_view(f.reason) == "path" ? -1 : -3, f.reason);
}

bool parse_name(const std::string &value, Place place, bool top)
{
	return !value.empty() && value.size() <= 765 && value.find('/') == std::string::npos && value.find('\0') == std::string::npos &&
	       !value.ends_with('.') && !own_entry(value, place, top);
}

bool parse_path(const std::string &value, Where &where)
{
	if (value.empty() || value == ".") {
		where.name = ".";
		return true;
	}
	if (value.size() > 4096) return false;
	for (std::size_t start = 0;;) {
		auto slash = value.find('/', start);
		if (!parse_name(value.substr(start, slash == std::string::npos ? slash : slash - start), where.place, start == 0)) return false;
		if (slash == std::string::npos) break;
		start = slash + 1;
	}
	where.name = value;
	return true;
}

std::string base_name(const std::string &name)
{
	auto slash = name.rfind('/');
	return slash == std::string::npos ? name : name.substr(slash + 1);
}

std::string folder_of(const std::string &name)
{
	auto slash = name.rfind('/');
	return slash == std::string::npos ? "." : name.substr(0, slash);
}

// The card's data partition for one operation: not the root file system's /data directory or the tmpfs put there
// without the card.
Failure open_root(Fd &root, const Where &where)
{
	if (root_for_check) return root_for_check(root, where.place);
	if (where.place == Place::card) {
		if (auto e = card::open(root.fd)) return {"unavailable", e.text};
		return same_card(root.fd, where);
	}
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

Failure same_card(int root, const Where &where)
{
	if (where.place != Place::card || !where.card || root_for_check) return {};
	if (auto e = card::same(root, where.card)) return {e.tag == "changed" ? "changed" : "unavailable", e.text};
	return {};
}

// name's first element is not the capture settings under another spelling exFAT takes for the same file.
Failure guard_top(int root, const Where &where)
{
	if (where.name == "." || where.place != Place::data) return {};
	std::string first = where.name.substr(0, where.name.find('/'));
	struct stat entry{}, settings{};
	if (::fstatat(root, first.c_str(), &entry, AT_SYMLINK_NOFOLLOW) != 0) return {};
	if (::fstatat(root, std::string(capture_settings).c_str(), &settings, AT_SYMLINK_NOFOLLOW) != 0) return {};
	if (entry.st_dev == settings.st_dev && entry.st_ino == settings.st_ino) return path_failure();
	return {};
}

// The place and the first element checked: what every operation starts with.
Failure open_checked(Fd &root, const Where &where)
{
	if (auto f = open_root(root, where)) return f;
	return guard_top(root.fd, where);
}

Failure open_parent(int root, const Where &where, Parent &p)
{
	if (where.name == ".") return path_failure();
	std::string dir = folder_of(where.name);
	p.base = base_name(where.name);
	if (auto e = beneath_open(root, dir, O_RDONLY | O_DIRECTORY, p.dir.fd)) return error_failure("open", {where.place, dir}, e);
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

Failure names_in(int dir, const Where &where, std::vector<std::string> &names, const std::function<bool(std::size_t length)> &more)
{
	int fd = ::openat(dir, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	DIR *d = fd < 0 ? nullptr : ::fdopendir(fd);
	if (!d) {
		int e = errno;
		if (fd >= 0) ::close(fd);
		return errno_failure("read", where, e);
	}
	int e = 0;
	for (;;) {
		errno = 0;
		dirent *de = ::readdir(d);
		if (!de) {
			e = errno;
			break;
		}
		const std::string_view name = de->d_name;
		if (name == "." || name == "..") continue;
		if (more && !more(name.size())) break;
		names.emplace_back(name);
	}
	::closedir(d);
	return e ? errno_failure("read", where, e) : Failure{};
}

Failure remove_tree(int dir, const std::string &name, const Where &where, const std::function<Failure(const std::string &path)> &each,
                    const std::function<Failure()> &go_on, int depth)
{
	if (go_on)
		if (auto f = go_on()) return f;
	if (depth > max_depth) return {"tooMany", where.absolute() + " has too many levels"};
	Fd fd(::openat(dir, name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
	if (fd.fd < 0) {
		if (errno != ENOTDIR && errno != ELOOP) return errno_failure("open", where, errno);
		// A file is checked and removed under the gadget's lock: no virtual drive takes it in between.
		std::unique_lock<std::mutex> lock;
		if (each) {
			lock = std::unique_lock(gadget_mutex());
			if (auto f = each("/proc/self/fd/" + std::to_string(dir) + "/" + name)) return f;
		}
		return ::unlinkat(dir, name.c_str(), 0) == 0 ? Failure{} : errno_failure("remove", where, errno);
	}
	// Some at a time: a folder may hold more names than there is memory for.
	for (std::vector<std::string> names;; names.clear()) {
		if (auto f = names_in(fd.fd, where, names, [&](std::size_t) { return names.size() < names_at_once; })) return f;
		if (names.empty()) break;
		for (const auto &n : names)
			if (auto f = remove_tree(fd.fd, n, where.child(n), each, go_on, depth + 1)) return f;
	}
	return ::unlinkat(dir, name.c_str(), AT_REMOVEDIR) == 0 ? Failure{} : errno_failure("remove", where, errno);
}

Failure unused_file(const std::string &path)
{
	auto e = image_unused(path);
	if (!e) return {};
	return {e.tag == "in-use" ? "inUse" : "io", e.text};
}

Failure move_entry(int from_root, const Where &from, int to_root, const Where &to)
{
	Parent a, b;
	if (auto f = open_parent(from_root, from, a)) return f;
	if (auto f = open_parent(to_root, to, b)) return f;
	struct stat st{};
	if (::fstatat(a.dir.fd, a.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) return errno_failure("lstat", from, errno);
	{
		std::lock_guard lock(gadget_mutex());
		const std::string path = "/proc/self/fd/" + std::to_string(a.dir.fd) + "/" + a.base;
		if (auto e = S_ISDIR(st.st_mode) ? folder_unused(path) : image_unused(path))
			return {e.tag == "in-use" ? "inUse" : "io", e.text};
		if (::syscall(SYS_renameat2, a.dir.fd, a.base.c_str(), b.dir.fd, b.base.c_str(), RENAME_NOREPLACE) != 0) {
			// The kernel's answer for a folder that would end up inside itself.
			if (errno == EINVAL && S_ISDIR(st.st_mode) && folder_of(from.name) != folder_of(to.name))
				return {"inside", from.absolute() + " cannot move into itself"};
			return errno_failure("rename", to, errno);
		}
	}
	sync_directory(b.dir.fd, to);
	sync_directory(a.dir.fd, from);
	return {};
}

Failure Staged::open(int opened)
{
	if (opened < 0) {
		if (auto f = open_checked(root, where)) return f;
	} else {
		root.fd = ::fcntl(opened, F_DUPFD_CLOEXEC, 3);
		if (root.fd < 0) return errno_failure("open", where, errno);
		if (auto f = guard_top(root.fd, where)) return f;
	}
	if (auto f = open_parent(root.fd, where, parent)) return f;
	struct stat st{};
	if (::fstatat(parent.dir.fd, parent.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0) return errno_failure("create", where, EEXIST);
	if (errno != ENOENT) return errno_failure("lstat", where, errno);
	const Where folder{where.place, staging};
	if (::mkdirat(root.fd, staging, 0700) != 0 && errno != EEXIST) return errno_failure("mkdir", folder, errno);
	if (auto e = beneath_open(root.fd, staging, O_RDONLY | O_DIRECTORY, stage.fd)) return error_failure("open", folder, e);
	// What a crash, a power loss or a card pulled out left there goes first: it counts against the free space.
	std::lock_guard lock(staged_mutex);
	std::vector<std::string> names;
	if (auto f = names_in(stage.fd, folder, names, [&](std::size_t) { return names.size() < names_at_once; })) return f;
	for (const auto &n : names) {
		if (staged.contains(n)) continue;
		if (auto f = remove_tree(stage.fd, n, folder.child(n))) return f;
		log::info("data files: removed an unfinished {}", n);
	}
	temp = random_text();
	staged.insert(temp);
	return {};
}

Failure Staged::room(std::uint64_t &bytes) const
{
	struct statvfs sv{};
	if (::fstatvfs(root.fd, &sv) != 0) return errno_failure("statvfs", where, errno);
	std::uint64_t free = std::uint64_t(sv.f_bavail) * sv.f_frsize;
	bytes = free > space_reserve ? free - space_reserve : 0;
	return {};
}

Failure Staged::publish()
{
	if (::syscall(SYS_renameat2, stage.fd, temp.c_str(), parent.dir.fd, parent.base.c_str(), RENAME_NOREPLACE) != 0)
		return errno_failure("rename", where, errno);
	published = true;
	synced = sync_directory(parent.dir.fd, where);
	synced = sync_directory(stage.fd, where) && synced;
	return {};
}

Staged::~Staged()
{
	if (temp.empty()) return;
	struct stat st{};
	if (!published && ::fstatat(stage.fd, temp.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0)
		if (auto f = remove_tree(stage.fd, temp, where)) log::warn("data files: {}", f.detail);
	std::lock_guard lock(staged_mutex);
	staged.erase(temp);
}

} // namespace files

namespace {

// The whole directory, sorted (folders first, then by name), and the page of it from offset. Files and folders
// only, as on the user disk.
Failure list(const Where &where, std::size_t offset, std::string &json)
{
	Fd root;
	if (auto f = open_checked(root, where)) return f;
	int fd = -1;
	if (auto e = beneath_open(root.fd, where.name, O_RDONLY | O_DIRECTORY, fd)) return error_failure("open", where, e);
	DIR *d = ::fdopendir(fd);
	if (!d) {
		int e = errno;
		::close(fd);
		return errno_failure("open", where, e);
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
		if (own_entry(n, where.place, where.name == ".")) continue;  // also "." and ".."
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
	       ",\"truncated\":" + (truncated ? "true" : "false") + ",\"path\":" + gojson::quote(where.name) + ",\"entries\":[";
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

// An upload's file, in the staging folder until the last byte is on the card.
struct Target : Staged {
	std::shared_ptr<http::FileWriter> writer;
	std::uint64_t capacity = 0;

	Failure open(std::optional<std::uint64_t> length)
	{
		if (auto f = Staged::open()) return f;
		if (auto f = room(capacity)) return f;
		if (length && *length > capacity) return {"space", "no room for " + std::to_string(*length) + " bytes in " + where.absolute()};
		int fd = ::openat(stage.fd, temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
		if (fd < 0) return errno_failure("create", where, errno);
		::close(fd);
		std::string error;
		// Through the staging folder's descriptor: the card opened above, whatever happens to its path meanwhile.
		writer = http::FileWriter::open("/proc/self/fd/" + std::to_string(stage.fd) + "/" + temp, O_NOFOLLOW | O_TRUNC, 0644, error);
		if (!writer) return {"io", "open " + temp + ": " + error};
		return {};
	}

	// Sample the card first: writes that have already reduced free space must not count as pending as well.
	Failure check_space(std::uint64_t total) const
	{
		struct statvfs sv{};
		if (::fstatvfs(root.fd, &sv) != 0) return errno_failure("statvfs", where, errno);
		std::uint64_t free = std::uint64_t(sv.f_bavail) * sv.f_frsize;
		std::uint64_t written = writer ? writer->written() : 0;
		std::uint64_t pending = total > written ? total - written : 0;
		if (free < space_reserve || pending > free - space_reserve)
			return {"space", "insufficient free space for " + where.absolute()};
		return {};
	}

	// After the last byte is on the card: the reserve is still free, or nothing is published.
	Failure publish()
	{
		if (auto f = check_space(0)) return f;
		return Staged::publish();
	}

	~Target() { writer.reset(); }
};

Failure write_failure(const Where &where, const http::WriteError &error)
{
	if (error.file_errno) return errno_failure("write", where, error.file_errno);
	return {"io", "write " + where.absolute() + ": " + error.message};
}

// The running upload, if any (loop thread): one at a time, so that two do not count on the same free space.
std::weak_ptr<void> running_upload;

// POST /api/files/upload: the raw body, streamed to the card (http/upload.hpp), as the offline update's upload.
class Upload final : public http::BodySink, public std::enable_shared_from_this<Upload> {
public:
	Upload(const http::Request &req, const http::Response &res, Where where, std::optional<std::uint64_t> length)
	    : id_(req.id), headers_(res.headers), where_(std::move(where)), length_(length) {}

	// Held while the upload object lives: its file is removed or published by then.
	std::shared_ptr<int> slot = std::make_shared<int>();

	void open()
	{
		auto self = shared_from_this();
		loop::blocking([self] {
			auto target = std::make_shared<Target>();
			target->where = self->where_;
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
	Where where_;
	std::string prefix_;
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
		if (received_ > target_->capacity) return fail({"space", where_.absolute() + " outgrew the free space"});
		if (received_ - checked_ >= space_check) {
			checked_ = received_;
			if (auto f = target_->check_space(std::max(received_, length_.value_or(0)))) return fail(f);
		}
		if (auto error = target_->writer->write(chunk)) fail(write_failure(where_, error));
	}

	void check_stall()
	{
		loop::after(std::chrono::seconds(30), [weak = weak_from_this()] {
			auto self = weak.lock();
			if (!self || self->done_) return;
			if (self->target_->writer->holding()) self->last_input_ = Clock::now();
			if (Clock::now() - self->last_input_ >= upload_stall) self->fail({"io", "upload of " + self->where_.absolute() + " stalled"});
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
		if (length_ && *length_ != received_) return fail({"io", "incomplete upload of " + where_.absolute()});
		done_ = true;
		auto self = shared_from_this();
		target_->writer->finish([self](const http::WriteError &error) {
			loop::blocking([self, target = std::move(self->target_), error] {
				target->writer.reset();
				Failure failure = error ? write_failure(self->where_, error) : target->publish();
				self->respond(failure);
			});
		});
	}
};

// volume, path and, for the card, the sequence it was chosen on.
bool parse_where(const http::Request &req, Where &where)
{
	auto raw = req.query_value("sequence");
	if (!raw.empty() && !parse_sequence(raw, where.card)) return false;
	return parse_place(req.query_value("volume"), where.place) && parse_path(req.query_value("path"), where);
}

// The upload of a request: nullptr with the refusal in res. hold: the body is still to come (the upload route).
std::shared_ptr<Upload> begin_upload(http::Request &req, http::Response &res, bool hold)
{
	Where where;
	if (!parse_where(req, where) || where.name == ".") {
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
	auto upload = std::make_shared<Upload>(req, res, where, length);
	running_upload = upload->slot;
	upload->open();
	return upload;
}

// A file (not one in a virtual drive) or an empty folder.
Failure remove_entry(const Where &where)
{
	Fd root;
	if (auto f = open_checked(root, where)) return f;
	Parent p;
	if (auto f = open_parent(root.fd, where, p)) return f;
	struct stat st{};
	if (::fstatat(p.dir.fd, p.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) return errno_failure("lstat", where, errno);
	if (S_ISDIR(st.st_mode)) {
		if (::unlinkat(p.dir.fd, p.base.c_str(), AT_REMOVEDIR) != 0) return errno_failure("remove", where, errno);
	} else if (auto f = remove_tree(p.dir.fd, p.base, where, unused_file)) {
		return f;
	}
	sync_directory(p.dir.fd, where);
	return {};
}

// exists_ok: a folder of that name is success (a folder upload); a file of that name is still an error.
Failure make_directory(const Where &where, bool exists_ok)
{
	Fd root;
	if (auto f = open_checked(root, where)) return f;
	Parent p;
	if (auto f = open_parent(root.fd, where, p)) return f;
	if (::mkdirat(p.dir.fd, p.base.c_str(), 0755) == 0) {
		sync_directory(p.dir.fd, where);
		return {};
	}
	int e = errno;
	struct stat st{};
	if (exists_ok && e == EEXIST && ::fstatat(p.dir.fd, p.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISDIR(st.st_mode))
		return {};
	return errno_failure("mkdir", where, e);
}

// A POST that changes one path: the answer from fn on the blocking pool.
http::Handler change(std::function<Failure(const Where &where, const std::string &value)> fn, const char *option)
{
	return [fn, option](http::Request &req, http::Response &res) {
		Where where;
		if (!parse_where(req, where) || where.name == ".")
			return answer(res, path_failure());
		http::defer(req, res, [fn, where, value = req.query_value(option)](http::Response &out) {
			if (auto f = fn(where, value)) return answer(out, f);
			api::ok(out);
		});
	};
}

// GET /api/files/download: the file through a stream that follows the administrator's session, as the user disk's
// download: sign-out, a revoked or changed account or the token's expiry ends it.
void download(http::Request &req, http::Response &res)
{
	Where where;
	if (!parse_where(req, where) || where.name == ".")
		return answer(res, path_failure());
	res.pending = true;
	auto stream = std::make_shared<http::Stream>();
	auto revoked = std::make_shared<std::atomic<bool>>(false);
	auto session = auth::join_session(req, [stream, revoked] {
		revoked->store(true);
		stream->abort();
	});
	stream->on_close = [session] { auth::leave_session(session); };
	loop::blocking([id = req.id, headers = res.headers, where, stream, revoked, session] {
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
		if (auto f = open_checked(root, where)) return fail(f);
		if (auto e = beneath_open(root.fd, where.name, O_RDONLY | O_NONBLOCK, file.fd)) return fail(error_failure("open", where, e));
		struct stat st{};
		if (::fstat(file.fd, &st) != 0) return fail(errno_failure("stat", where, errno));
		if (!S_ISREG(st.st_mode)) return fail(path_failure());
		http::Response out;
		out.headers = headers;
		// Never shown by the browser: an uploaded page must not run on the device's origin.
		out.set_header("Content-Disposition", go::format_media_type("attachment", "filename", base_name(where.name)));
		out.content_type = "application/octet-stream";
		out.set_header("X-Content-Type-Options", "nosniff");
		out.set_header("Cache-Control", "no-store");
		out.set_header("Content-Length", std::to_string(st.st_size));
		out.stream = stream;
		http::complete(id, std::move(out));
		if (auto e = pump_file(id, stream, revoked, file.fd, st.st_size, where.absolute()))
			log::warn("data files: download of {}: {}", where.absolute(), e.text);
	});
}

// Another name in the same folder. exFAT and FAT ignore case, so a name that differs only in it takes two steps.
Failure rename_entry(const Where &where, const std::string &name)
{
	if (!parse_name(name, where.place, folder_of(where.name) == ".")) return path_failure();
	const Where folder{where.place, folder_of(where.name), where.card}, to = folder.child(name);
	Fd root;
	if (auto f = open_checked(root, where)) return f;
	if (auto f = move_entry(root.fd, where, root.fd, to); std::string_view(f ? f.reason : "") != "exists") return f;
	Parent p;
	if (auto f = open_parent(root.fd, where, p)) return f;
	struct stat a{}, b{};
	if (name == p.base || ::fstatat(p.dir.fd, p.base.c_str(), &a, AT_SYMLINK_NOFOLLOW) != 0 ||
	    ::fstatat(p.dir.fd, name.c_str(), &b, AT_SYMLINK_NOFOLLOW) != 0 || a.st_dev != b.st_dev || a.st_ino != b.st_ino)
		return errno_failure("rename", to, EEXIST);
	const Where between = folder.child(random_text());
	if (auto f = move_entry(root.fd, where, root.fd, between)) return f;
	auto f = move_entry(root.fd, between, root.fd, to);
	if (f) (void)move_entry(root.fd, between, root.fd, where);
	return f;
}

// GET /api/storage/card, POST /api/storage/card/mount, eject and format (sequence: the card the page showed).
void add_card_routes(http::Router &router, const auth::Guard &admin)
{
	router.add("GET", "/api/storage/card", auth::guarded([](http::Request &req, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		http::defer(req, res, [](http::Response &out) {
			auto s = card::status(true);
			std::string json = std::string("{\"slot\":") + (s.slot ? "true" : "false") + ",\"state\":" + gojson::quote(s.state);
			if (s.disk)
				json += ",\"sequence\":\"" + std::to_string(s.disk->sequence) + "\",\"size\":" + std::to_string(s.disk->bytes) +
				        ",\"readOnly\":" + (s.disk->read_only ? "true" : "false") + ",\"model\":" + gojson::quote(s.model) +
				        ",\"fileSystem\":" + gojson::quote(s.file_system) + ",\"free\":" + std::to_string(s.free) +
				        ",\"total\":" + std::to_string(s.total) + ",\"drive\":" + std::to_string(s.drive);
			api::send(out, 0, "success", json + "}");
		});
	}, admin));
	auto action = [&](const char *path, std::function<Error(std::uint64_t sequence)> fn) {
		router.add("POST", path, auth::guarded([fn](http::Request &req, http::Response &res) {
			std::uint64_t sequence = 0;
			auto raw = req.query_value("sequence");
			(void)std::from_chars(raw.data(), raw.data() + raw.size(), sequence);
			http::defer(req, res, [fn, sequence](http::Response &out) {
				auto e = fn(sequence);
				if (!e) return api::ok(out);
				log::warn("{}", e.text);
				api::err(out, -3, e.tag.empty() ? "io" : e.tag);
			});
		}, admin));
	};
	action("/api/storage/card/mount", [](std::uint64_t) { return card::mount(); });
	action("/api/storage/card/eject", [](std::uint64_t) { return card::eject(); });
	action("/api/storage/card/format", card::format);
}

} // namespace

void add_data_file_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/files/available", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			Fd root;
			bool available = !open_root(root, {});
			api::send(out, 0, "success", std::string("{\"available\":") + (available ? "true" : "false") + ",\"card\":" +
			                                  (card::slot() ? "true" : "false") + "}");
		});
	}, admin));
	router.add("GET", "/api/files", auth::guarded([](http::Request &req, http::Response &res) {
		Where where;
		if (!parse_where(req, where))
			return answer(res, path_failure());
		std::size_t offset = 0;
		if (auto raw = req.query_value("offset"); !raw.empty()) {
			auto [end, ec] = std::from_chars(raw.data(), raw.data() + raw.size(), offset);
			if (ec != std::errc{} || end != raw.data() + raw.size() || offset > max_entries) return answer(res, path_failure());
		}
		res.set_header("Cache-Control", "no-store");
		http::defer(req, res, [where, offset](http::Response &out) {
			std::string json;
			if (auto f = list(where, offset, json)) return answer(out, f);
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
	router.add("POST", "/api/files/mkdir", auth::guarded(change([](const Where &where, const std::string &exists_ok) {
		return make_directory(where, exists_ok == "1");
	}, "existsOk"), admin));
	router.add("POST", "/api/files/rename", auth::guarded(change(rename_entry, "name"), admin));
	router.add("POST", "/api/files/delete", auth::guarded(change([](const Where &where, const std::string &) {
		return remove_entry(where);
	}, "path"), admin));
	add_job_routes(router);
	add_card_routes(router, admin);
	card::add_image_routes(router);
	copies::add_routes(router);
}

} // namespace nkos::storage
