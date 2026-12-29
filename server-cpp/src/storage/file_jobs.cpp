// Copying, moving and deleting on the file page, in the background: POST /api/files/job starts one job for several
// files and folders, GET /api/files/job tells how far it is, POST /api/files/job/cancel ends it early. One job at a
// time; the last one's result stays until the next.
//
// A copy is made in the staging folder of the place it goes to and gets its name when all of it is on the card, so a
// cancelled or interrupted copy leaves nothing behind and nothing there is ever replaced. Moving within a place is a
// rename. Moving between /data and the card copies first and then removes what was copied and has not changed since:
// what was added meanwhile, or could not be copied, stays. Symbolic links and special files are neither followed nor
// copied. An item that fails is reported and the next one goes on, unless the card itself is the reason.

#include "storage/data_files.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "standby/standby.hpp"

#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <memory>
#include <mutex>
#include <sys/stat.h>
#include <unistd.h>

namespace nkos::storage::files {

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::size_t max_items = 1000, max_entries = 100000, max_problems = 20;
constexpr int max_depth = 64;
constexpr std::size_t piece = 1 << 20;
constexpr std::uint64_t flush_every = 8 << 20;   // what the page cache may hold back: the progress is the card's

struct State {
	std::mutex mu;
	bool started = false, running = false, canceled = false;
	std::uint64_t id = 0, bytes = 0, total = 0, files = 0;
	std::size_t finished = 0, items = 0, failed = 0;
	Operation operation = Operation::copy;
	std::string current;
	std::vector<std::pair<std::string, std::string>> problems;   // name, reason
	Clock::time_point from, to;
} state;

bool canceled()
{
	if (loop::stopping()) return true;
	std::lock_guard lock(state.mu);
	return state.canceled;
}

Failure cancel_failure() { return {"canceled", "canceled"}; }

// What a move between two places removes at its source, in the order it was copied: the entries of a folder first.
struct Copied {
	std::string name;
	bool directory;
	std::int64_t size;
	timespec modified;
};

struct Copy {
	std::vector<Copied> done;
	std::size_t skipped = 0;
	bool synced = false;
};

// The bytes and entries of an item, before anything is copied.
Failure measure(int dir, const std::string &name, const Where &where, std::uint64_t &bytes, std::size_t &entries, int depth = 0)
{
	if (canceled()) return cancel_failure();
	if (++entries > max_entries || depth > max_depth) return {"tooMany", where.absolute() + " has too many entries or levels"};
	struct stat st{};
	if (::fstatat(dir, name.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) return errno_failure("lstat", where, errno);
	if (S_ISREG(st.st_mode)) bytes += static_cast<std::uint64_t>(st.st_size);
	if (!S_ISDIR(st.st_mode)) return {};
	Fd fd(::openat(dir, name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
	if (fd.fd < 0) return errno_failure("open", where, errno);
	std::vector<std::string> names;
	if (auto f = names_in(fd.fd, where, names)) return f;
	for (const auto &n : names)
		if (auto f = measure(fd.fd, n, where.child(n), bytes, entries, depth + 1)) return f;
	return {};
}

Failure copy_file(int from, const struct stat &st, const Where &source, int dir, const std::string &name, const Staged &target)
{
	Fd to(::openat(dir, name.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644));
	if (to.fd < 0) return errno_failure("create", target.where, errno);
	static thread_local std::string buffer;
	buffer.resize(piece);
	std::uint64_t written = 0, flushed = 0;
	for (;;) {
		if (canceled()) return cancel_failure();
		ssize_t n = ::read(from, buffer.data(), buffer.size());
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) return errno_failure("read", source, errno);
		if (n == 0) break;
		for (ssize_t at = 0; at < n;) {
			ssize_t w = ::write(to.fd, buffer.data() + at, static_cast<std::size_t>(n - at));
			if (w < 0 && errno == EINTR) continue;
			if (w <= 0) return errno_failure("write", target.where, w < 0 ? errno : EIO);
			at += w;
		}
		written += static_cast<std::uint64_t>(n);
		if (written - flushed >= flush_every) {
			if (::fdatasync(to.fd) != 0) return errno_failure("sync", target.where, errno);
			(void)::posix_fadvise(to.fd, 0, 0, POSIX_FADV_DONTNEED);
			(void)::posix_fadvise(from, 0, static_cast<off_t>(written), POSIX_FADV_DONTNEED);
			flushed = written;
			std::uint64_t room = 0;
			if (auto f = target.room(room)) return f;
			if (!room) return {"space", "no room left for " + target.where.absolute()};
		}
		std::lock_guard lock(state.mu);
		state.bytes += static_cast<std::uint64_t>(n);
	}
	const timespec times[2] = {st.st_mtim, st.st_mtim};
	(void)::futimens(to.fd, times);
	if (::fsync(to.fd) != 0) return errno_failure("sync", target.where, errno);
	std::lock_guard lock(state.mu);
	state.files++;
	return {};
}

// name of the open folder from, copied to to_name of the open folder to. path: below the source's root.
Failure copy_tree(int from, const std::string &name, const Where &source, int to, const std::string &to_name, const Staged &target,
                  Copy &copy, int depth = 0)
{
	if (canceled()) return cancel_failure();
	if (depth > max_depth || copy.done.size() > max_entries) return {"tooMany", source.absolute() + " has too many entries or levels"};
	Fd fd(::openat(from, name.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
	struct stat st{};
	if (fd.fd < 0 && errno != ELOOP && errno != ENXIO) return errno_failure("open", source, errno);
	if (fd.fd >= 0 && ::fstat(fd.fd, &st) != 0) return errno_failure("stat", source, errno);
	if (fd.fd < 0 || (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))) {
		copy.skipped++;
		return {};
	}
	if (S_ISREG(st.st_mode)) {
		if (auto f = copy_file(fd.fd, st, source, to, to_name, target)) return f;
	} else {
		if (::mkdirat(to, to_name.c_str(), 0755) != 0) return errno_failure("mkdir", target.where, errno);
		Fd made(::openat(to, to_name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
		if (made.fd < 0) return errno_failure("open", target.where, errno);
		std::vector<std::string> names;
		if (auto f = names_in(fd.fd, source, names)) return f;
		for (const auto &n : names)
			if (auto f = copy_tree(fd.fd, n, source.child(n), made.fd, n, target, copy, depth + 1)) return f;
		if (::fsync(made.fd) != 0) return errno_failure("sync", target.where, errno);
	}
	copy.done.push_back({source.name, S_ISDIR(st.st_mode), st.st_size, st.st_mtim});
	return {};
}

Failure copy_item(int root, const Where &from, const Where &to, Copy &copy)
{
	Parent p;
	if (auto f = open_parent(root, from, p)) return f;
	Staged target;
	target.where = to;
	if (auto f = target.open()) return f;
	std::uint64_t bytes = 0, room = 0;
	std::size_t entries = 0;
	if (auto f = measure(p.dir.fd, p.base, from, bytes, entries)) return f;
	if (auto f = target.room(room)) return f;
	if (bytes > room) return {"space", "no room for " + std::to_string(bytes) + " bytes in " + to.absolute()};
	if (auto f = copy_tree(p.dir.fd, p.base, from, target.stage.fd, target.temp, target, copy)) return f;
	if (copy.done.empty()) return {"path", from.absolute() + " is neither a file nor a folder"};
	if (auto f = target.publish()) return f;
	copy.synced = target.synced;
	return {};
}

// The source of a finished move between places. What changed or came since the copy stays.
Failure remove_copied(int root, const Where &from, const Copy &copy)
{
	bool kept = copy.skipped > 0;
	for (const auto &c : copy.done) {
		const Where where{from.place, c.name};
		Parent p;
		if (auto f = open_parent(root, where, p)) return f;
		if (c.directory) {
			if (::unlinkat(p.dir.fd, p.base.c_str(), AT_REMOVEDIR) == 0) continue;
			if (errno != ENOTEMPTY && errno != EEXIST) return errno_failure("remove", where, errno);
			kept = true;
			continue;
		}
		std::lock_guard lock(gadget_mutex());
		struct stat st{};
		if (::fstatat(p.dir.fd, p.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) return errno_failure("lstat", where, errno);
		if (!S_ISREG(st.st_mode) || st.st_size != c.size || st.st_mtim.tv_sec != c.modified.tv_sec ||
		    st.st_mtim.tv_nsec != c.modified.tv_nsec || unused_file("/proc/self/fd/" + std::to_string(p.dir.fd) + "/" + p.base)) {
			kept = true;
			continue;
		}
		if (::unlinkat(p.dir.fd, p.base.c_str(), 0) != 0) return errno_failure("remove", where, errno);
	}
	Parent p;
	if (auto f = open_parent(root, from, p)) return f;
	sync_directory(p.dir.fd, from);
	if (kept) return {"partial", "a part of " + from.absolute() + " was copied but not removed"};
	return {};
}

// Nothing of the item is in a virtual drive.
Failure unused(int root, const Where &where)
{
	Parent p;
	if (auto f = open_parent(root, where, p)) return f;
	struct stat st{};
	if (::fstatat(p.dir.fd, p.base.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) return errno_failure("lstat", where, errno);
	const std::string path = "/proc/self/fd/" + std::to_string(p.dir.fd) + "/" + p.base;
	std::lock_guard lock(gadget_mutex());
	if (!S_ISDIR(st.st_mode)) return unused_file(path);
	auto e = folder_unused(path);
	if (!e) return {};
	return {e.tag == "in-use" ? "inUse" : "io", e.text};
}

Failure run_item(const Job &job, const Where &item)
{
	// Checked for every item: the names the NanoKVM keeps to itself.
	Fd root;
	if (auto f = open_checked(root, item)) return f;
	if (job.operation == Operation::remove) {
		if (auto f = unused(root.fd, item)) return f;
		Parent p;
		if (auto f = open_parent(root.fd, item, p)) return f;
		auto f = remove_tree(p.dir.fd, p.base, item, [](const std::string &path) {
			if (canceled()) return cancel_failure();
			auto used = unused_file(path);
			std::lock_guard lock(state.mu);
			if (!used) state.files++;
			return used;
		});
		sync_directory(p.dir.fd, item);
		return f;
	}
	const Where to = job.folder.child(base_name(item.name));
	// A name that is free below a folder may be the NanoKVM's own at the top.
	if (!parse_name(base_name(item.name), to.place, job.folder.name == ".")) return path_failure();
	Fd target;
	if (auto f = open_checked(target, to)) return f;
	if (job.operation == Operation::move && item.place == to.place) return move_entry(root.fd, item, target.fd, to);
	if (job.operation == Operation::move)
		if (auto f = unused(root.fd, item)) return f;
	Copy copy;
	if (auto f = copy_item(root.fd, item, to, copy)) return f;
	if (job.operation == Operation::move) {
		// The copy may be gone with the next loss of power, or with the card.
		if (!copy.synced) return {"io", to.absolute() + " could not be flushed; " + item.absolute() + " stays"};
		return remove_copied(root.fd, item, copy);
	}
	if (copy.skipped) return {"skipped", std::to_string(copy.skipped) + " links or special files of " + item.absolute() + " were not copied"};
	return {};
}

// Whether the next item would fail as well.
bool ends_job(std::string_view reason)
{
	return reason == "canceled" || reason == "space" || reason == "io" || reason == "unavailable" || reason == "readOnly";
}

// False while another job runs.
bool claim(const Job &job)
{
	std::lock_guard lock(state.mu);
	if (state.running) return false;
	state.started = state.running = true;
	state.canceled = false;
	state.id++;
	state.bytes = state.total = state.files = 0;
	state.finished = state.failed = 0;
	state.items = job.items.size();
	state.operation = job.operation;
	state.current.clear();
	state.problems.clear();
	state.from = Clock::now();
	return true;
}

void run_claimed(const Job &job)
{
	// The whole amount, for the progress. An item that cannot be measured fails below, with its reason.
	if (job.operation != Operation::remove && (job.operation == Operation::copy || job.items.front().place != job.folder.place)) {
		std::uint64_t total = 0;
		for (const auto &item : job.items) {
			Fd root;
			Parent p;
			std::size_t entries = 0;
			if (!open_checked(root, item) && !open_parent(root.fd, item, p)) (void)measure(p.dir.fd, p.base, item, total, entries);
		}
		std::lock_guard lock(state.mu);
		state.total = total;
		state.from = Clock::now();
	}
	for (const auto &item : job.items) {
		{
			std::lock_guard lock(state.mu);
			state.current = item.name;
		}
		auto f = canceled() ? cancel_failure() : run_item(job, item);
		if (f) log::warn("data files ({}): {}", f.reason, f.detail);
		std::lock_guard lock(state.mu);
		if (!f) {
			state.finished++;
			continue;
		}
		const std::string_view reason = f.reason;
		if (reason == "canceled") state.canceled = true;
		else {
			state.failed++;
			if (state.problems.size() < max_problems) state.problems.emplace_back(item.name, f.reason);
		}
		if (ends_job(reason)) break;
	}
	std::lock_guard lock(state.mu);
	state.running = false;
	// Cancelled after the last item: nothing was left out.
	if (state.finished + state.failed == state.items) state.canceled = false;
	state.current.clear();
	state.to = Clock::now();
}

struct Body {
	std::string operation, volume, folderVolume, folder;
	std::vector<std::string> paths;
};

bool parse_job(const std::string &text, Job &job)
{
	Body body;
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(body, text)) return false;
	if (body.operation == "copy") job.operation = Operation::copy;
	else if (body.operation == "move") job.operation = Operation::move;
	else if (body.operation == "delete") job.operation = Operation::remove;
	else return false;
	if (body.paths.empty() || body.paths.size() > max_items) return false;
	Where item;
	if (!parse_place(body.volume, item.place)) return false;
	for (const auto &path : body.paths) {
		if (!parse_path(path, item) || item.name == ".") return false;
		job.items.push_back(item);
	}
	if (job.operation == Operation::remove) return true;
	return parse_place(body.folderVolume, job.folder.place) && parse_path(body.folder, job.folder);
}

void start(http::Request &req, http::Response &res)
{
	auto job = std::make_shared<Job>();
	if (!parse_job(req.body, *job)) return answer(res, path_failure());
	// A shutdown waits for a request that changes something, and for the job this one starts.
	if (!standby::requests().enter(true)) return answer(res, {"busy", "a shutdown is being prepared"});
	if (!claim(*job)) {
		standby::requests().leave(true);
		return answer(res, {"busy", "another job is running"});
	}
	loop::blocking([job] {
		run_claimed(*job);
		standby::requests().leave(true);
	});
	api::ok(res);
}

} // namespace

void run_job(const Job &job)
{
	if (claim(job)) run_claimed(job);
}

std::string job_status()
{
	std::lock_guard lock(state.mu);
	const char *name = !state.started ? "none" : state.running ? "running" : state.canceled ? "canceled" : "done";
	const char *operation = state.operation == Operation::copy ? "copy" : state.operation == Operation::move ? "move" : "delete";
	auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>((state.running ? Clock::now() : state.to) - state.from).count();
	std::string json = std::string("{\"state\":\"") + name + "\",\"id\":" + std::to_string(state.id) + ",\"operation\":\"" + operation +
	                   "\",\"items\":" + std::to_string(state.items) + ",\"finished\":" + std::to_string(state.finished) +
	                   ",\"failed\":" + std::to_string(state.failed) + ",\"files\":" + std::to_string(state.files) +
	                   ",\"bytes\":" + std::to_string(state.bytes) + ",\"total\":" + std::to_string(state.total) +
	                   ",\"elapsed\":" + std::to_string(elapsed) + ",\"current\":" + gojson::quote(state.current) + ",\"problems\":[";
	for (std::size_t i = 0; i < state.problems.size(); i++)
		json += std::string(i ? "," : "") + "{\"path\":" + gojson::quote(state.problems[i].first) + ",\"reason\":\"" + state.problems[i].second + "\"}";
	return json + "]}";
}

void add_job_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/files/job", auth::guarded([](http::Request &, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		api::send(res, 0, "success", job_status());
	}, admin));
	router.add("POST", "/api/files/job", auth::guarded(start, admin));
	router.add("POST", "/api/files/job/cancel", auth::guarded([](http::Request &, http::Response &res) {
		{
			std::lock_guard lock(state.mu);
			if (state.running) state.canceled = true;
		}
		api::ok(res);
	}, admin));
}

} // namespace nkos::storage::files
