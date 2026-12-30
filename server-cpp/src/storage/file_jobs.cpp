// Copying, moving and deleting on the file page, in the background: POST /api/files/job starts one job for several
// files and folders, GET /api/files/job tells how far it is, POST /api/files/job/cancel ends it early. One job at a
// time; the last one's result stays until the next.
//
// A copy is made in the staging folder of the place it goes to and gets its name when all of it is on the card, so a
// cancelled or interrupted copy leaves nothing behind and nothing there is ever replaced. Moving within a place is a
// rename. Moving between /data and the card copies first and then removes what was copied: a file that is still the one
// that was read, or whose bytes are those of the copy, and a folder that is still the same one and empty. What was
// added or replaced meanwhile, or could not be copied, stays. A job keeps the places it opened at its start, and the
// card in them is the one the page showed: another card ends it. Symbolic links and special files are neither followed nor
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
#include <ctime>
#include <deque>
#include <memory>
#include <mutex>
#include <linux/magic.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/vfs.h>
#include <unistd.h>

namespace nkos::storage::files {

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::size_t max_items = 1000, max_entries = 100000, max_problems = 20;
constexpr int max_depth = 64;
// The names of the folders a walk is in, and what a move remembers: a folder too large for that is refused before the
// NanoKVM runs out of memory.
constexpr std::size_t max_bytes = 32 << 20;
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

// What tells an entry from another one with its name.
struct Identity {
	dev_t device = 0;
	std::uint64_t inode = 0, size = 0;
	timespec modified{}, changed{};
	std::int64_t born = 0;   // in 10 ms, as exFAT and FAT keep it; 0 where the file system has none
	bool directory = false, file = false;
	bool settled = false;    // the last change is long enough ago for the next one to have another time
};

int identify(int dir, const char *name, Identity &out)
{
	struct statx st{};
	if (::statx(dir, name, AT_EMPTY_PATH | AT_SYMLINK_NOFOLLOW, STATX_BASIC_STATS | STATX_BTIME, &st) != 0) return errno;
	auto time = [](const statx_timestamp &t) { return timespec{static_cast<time_t>(t.tv_sec), static_cast<long>(t.tv_nsec)}; };
	out = {makedev(st.stx_dev_major, st.stx_dev_minor), st.stx_ino, st.stx_size, time(st.stx_mtime), time(st.stx_ctime), 0,
	       S_ISDIR(st.stx_mode), S_ISREG(st.stx_mode), st.stx_ctime.tv_sec + 2 < ::time(nullptr)};
	if (st.stx_mask & STATX_BTIME) out.born = st.stx_btime.tv_sec * 100 + st.stx_btime.tv_nsec / 10000000;
	return 0;
}

bool equal(const timespec &a, const timespec &b) { return a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec; }

// The same file, and nobody wrote to it. exFAT and FAT make up an inode number each time they read an entry again, so
// false may also mean that the kernel forgot the file in between.
bool same_file(const Identity &a, const Identity &b)
{
	return a.file && b.file && a.device == b.device && a.inode == b.inode && a.size == b.size && equal(a.modified, b.modified) &&
	       equal(a.changed, b.changed);
}

// Whether a file system on the disk has numbers for its inodes. exFAT and FAT do not: nothing there tells
// two folders apart that are not open, as they may even be made in the same 10 ms.
bool numbered(int fd)
{
	struct statfs sf{};
	constexpr long exfat = 0x2011bab0;
	return ::fstatfs(fd, &sf) == 0 && sf.f_type != exfat && sf.f_type != MSDOS_SUPER_MAGIC;
}

// The folders of a move that stay open, half of the files the server may open.
std::size_t most_held()
{
	rlimit limit{};
	return ::getrlimit(RLIMIT_NOFILE, &limit) == 0 ? std::min<rlim_t>(limit.rlim_cur, 4096) / 2 : 0;
}

// What a move between two places removes at its source: a folder before its entries.
struct Copied {
	std::string name;
	std::size_t folder;   // its index; the item itself has its own
	Identity identity;
	std::unique_ptr<Fd> open;   // a folder, so that its inode number stays its own
};

// Entries and memory of a walk through an item.
struct Budget {
	std::size_t entries = 0, bytes = 0;
	static std::size_t cost(std::size_t length) { return sizeof(std::string) + length + 32; }
	bool full() const { return entries > max_entries || bytes > max_bytes; }
};

// The entries of a folder, counted against the budget while they are here.
struct Names {
	std::vector<std::string> list;
	Budget &budget;
	std::size_t held = 0;
	explicit Names(Budget &budget) : budget(budget) {}
	~Names() { budget.bytes -= held; }

	Failure read(int dir, const Where &where)
	{
		bool stopped = false;
		auto f = names_in(dir, where, list, [&](std::size_t length) {
			held += Budget::cost(length);
			budget.bytes += Budget::cost(length);
			budget.entries++;
			stopped = canceled();
			return !stopped && !budget.full();
		});
		if (f) return f;
		if (stopped) return cancel_failure();
		if (budget.full()) return {"tooMany", where.absolute() + " has too many entries"};
		return {};
	}
};

struct Copy {
	bool move = false;            // done is only for a move
	std::deque<Copied> done;
	std::size_t skipped = 0, copied = 0;
	bool synced = false;
	Budget budget;
	std::size_t may_hold = most_held();
};

// The bytes of an item, before anything is copied.
Failure measure(int dir, const std::string &name, const Where &where, std::uint64_t &bytes, Budget &budget, int depth = 0)
{
	if (canceled()) return cancel_failure();
	if (depth > max_depth) return {"tooMany", where.absolute() + " has too many levels"};
	struct stat st{};
	if (::fstatat(dir, name.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) return errno_failure("lstat", where, errno);
	if (S_ISREG(st.st_mode)) bytes += static_cast<std::uint64_t>(st.st_size);
	if (!S_ISDIR(st.st_mode)) return {};
	Fd fd(::openat(dir, name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
	if (fd.fd < 0) return errno_failure("open", where, errno);
	Names names(budget);
	if (auto f = names.read(fd.fd, where)) return f;
	for (const auto &n : names.list)
		if (auto f = measure(fd.fd, n, where.child(n), bytes, budget, depth + 1)) return f;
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
                  Copy &copy, std::size_t folder = 0, int depth = 0)
{
	if (canceled()) return cancel_failure();
	if (depth > max_depth) return {"tooMany", source.absolute() + " has too many levels"};
	Fd fd(::openat(from, name.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
	struct stat st{};
	if (fd.fd < 0 && errno != ELOOP && errno != ENXIO) return errno_failure("open", source, errno);
	if (fd.fd >= 0 && ::fstat(fd.fd, &st) != 0) return errno_failure("stat", source, errno);
	if (fd.fd < 0 || (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))) {
		copy.skipped++;
		return {};
	}
	copy.copied++;
	const std::size_t index = copy.done.size();
	if (copy.move) {
		Copied c{name, folder, {}, {}};
		if (int e = identify(fd.fd, "", c.identity)) return errno_failure("stat", source, e);
		if (c.identity.directory && copy.may_hold) {
			copy.may_hold--;
			c.open = std::make_unique<Fd>(::fcntl(fd.fd, F_DUPFD_CLOEXEC, 3));
		}
		copy.budget.bytes += sizeof c + Budget::cost(name.size());
		if (copy.budget.full()) return {"tooMany", source.absolute() + " has too many entries"};
		copy.done.push_back(std::move(c));
	}
	if (S_ISREG(st.st_mode)) {
		if (auto f = copy_file(fd.fd, st, source, to, to_name, target)) return f;
	} else {
		if (::mkdirat(to, to_name.c_str(), 0755) != 0) return errno_failure("mkdir", target.where, errno);
		Fd made(::openat(to, to_name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
		if (made.fd < 0) return errno_failure("open", target.where, errno);
		Names names(copy.budget);
		if (auto f = names.read(fd.fd, source)) return f;
		for (const auto &n : names.list)
			if (auto f = copy_tree(fd.fd, n, source.child(n), made.fd, n, target, copy, index, depth + 1)) return f;
		if (::fsync(made.fd) != 0) return errno_failure("sync", target.where, errno);
	}
	return {};
}

Failure copy_item(int root, const Where &from, int to_root, const Where &to, Copy &copy)
{
	Parent p;
	if (auto f = open_parent(root, from, p)) return f;
	Staged target;
	target.where = to;
	if (auto f = target.open(to_root)) return f;
	std::uint64_t bytes = 0, room = 0;
	Budget budget;
	if (auto f = measure(p.dir.fd, p.base, from, bytes, budget)) return f;
	if (auto f = target.room(room)) return f;
	if (bytes > room) return {"space", "no room for " + std::to_string(bytes) + " bytes in " + to.absolute()};
	if (auto f = copy_tree(p.dir.fd, p.base, from, target.stage.fd, target.temp, target, copy)) return f;
	if (!copy.copied) return {"path", from.absolute() + " is neither a file nor a folder"};
	if (auto f = target.publish()) return f;
	copy.synced = target.synced;
	return {};
}

// Whether the open file has the bytes of its copy. Also false when either cannot be read, or the job is cancelled.
bool same_bytes(int fd, std::uint64_t size, int to_root, const Where &copy)
{
	Fd other;
	struct stat st{};
	if (beneath_open(to_root, copy.name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK, other.fd) || ::fstat(other.fd, &st) != 0 ||
	    !S_ISREG(st.st_mode) || static_cast<std::uint64_t>(st.st_size) != size)
		return false;
	std::string a(piece, '\0'), b(piece, '\0');
	auto fill = [](int from, std::string &to, std::uint64_t at) -> ssize_t {
		std::size_t have = 0;
		while (have < to.size()) {
			ssize_t n = ::pread(from, to.data() + have, to.size() - have, static_cast<off_t>(at + have));
			if (n < 0 && errno == EINTR) continue;
			if (n < 0) return -1;
			if (n == 0) break;
			have += static_cast<std::size_t>(n);
		}
		return static_cast<ssize_t>(have);
	};
	for (std::uint64_t at = 0;;) {
		ssize_t n = canceled() ? -1 : fill(fd, a, at);
		if (n < 0 || fill(other.fd, b, at) != n || a.compare(0, static_cast<std::size_t>(n), b, 0, static_cast<std::size_t>(n)) != 0) return false;
		at += static_cast<std::uint64_t>(n);
		if (static_cast<std::size_t>(n) < a.size()) return at == size;
		(void)::posix_fadvise(fd, 0, static_cast<off_t>(at), POSIX_FADV_DONTNEED);
		(void)::posix_fadvise(other.fd, 0, static_cast<off_t>(at), POSIX_FADV_DONTNEED);
	}
}

// One entry of the source. kept: it stays, as it is not what was copied, or it is not there: it may have another name now.
Failure remove_one(int root, const Where &where, const Copied &source, int to_root, const Where &copy, bool &kept)
{
	Parent p;
	if (auto f = open_parent(root, where, p)) {
		if (std::string_view(f.reason) != "missing") return f;
		kept = true;
		return {};
	}
	const Identity &copied = source.identity;
	Identity now;
	if (copied.directory) {
		const bool open = source.open && source.open->fd >= 0;
		std::lock_guard lock(gadget_mutex());
		if (int e = identify(p.dir.fd, p.base.c_str(), now); e && e != ENOENT) return errno_failure("stat", where, e);
		// The same one for sure: another one may be empty too.
		const bool same = now.directory && now.device == copied.device && now.inode == copied.inode &&
		                  (open || (numbered(p.dir.fd) && now.born == copied.born));
		if (same && ::unlinkat(p.dir.fd, p.base.c_str(), AT_REMOVEDIR) == 0) return {};
		if (same && errno != ENOTEMPTY && errno != EEXIST) return errno_failure("remove", where, errno);
		kept = true;
		return {};
	}
	// While it is open its inode number stays.
	Fd fd(::openat(p.dir.fd, p.base.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
	Identity open;
	if (fd.fd < 0 || identify(fd.fd, "", open) != 0 || !open.file ||
	    (!(copied.settled && same_file(copied, open)) && !same_bytes(fd.fd, open.size, to_root, copy))) {
		kept = true;
		return {};
	}
	// Renames on the file page and the virtual drives take this lock too.
	std::lock_guard lock(gadget_mutex());
	if (identify(p.dir.fd, p.base.c_str(), now) != 0 || !same_file(open, now) ||
	    unused_file("/proc/self/fd/" + std::to_string(p.dir.fd) + "/" + p.base)) {
		kept = true;
		return {};
	}
	return ::unlinkat(p.dir.fd, p.base.c_str(), 0) == 0 ? Failure{} : errno_failure("remove", where, errno);
}

// The source of a finished move between places. What changed or came since the copy stays.
Failure remove_copied(int root, const Where &from, int to_root, const Where &to, const Copy &copy)
{
	bool kept = copy.skipped > 0;
	for (std::size_t i = copy.done.size(); i-- > 0;) {
		if (canceled()) {
			kept = true;
			break;
		}
		std::string below;
		for (std::size_t at = i; at; at = copy.done[at].folder) below = "/" + copy.done[at].name + below;
		if (auto f = remove_one(root, {from.place, from.name + below, from.card}, copy.done[i], to_root,
		                        {to.place, to.name + below, to.card}, kept))
			return f;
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

// The places of a job, open until its end: the card cannot be ejected or formatted meanwhile, and another one that is
// put in is never reached.
struct Places {
	Fd source, other;
	int target = -1;

	Failure open(const Job &job)
	{
		const Where &from = job.items.front();
		if (auto f = open_root(source, from)) return f;
		if (job.operation == Operation::remove) return {};
		target = source.fd;
		if (job.folder.place == from.place) return {};
		if (auto f = open_root(other, job.folder)) return f;
		target = other.fd;
		return {};
	}
};

Failure run_item(const Job &job, const Where &item, const Places &places)
{
	const int root = places.source.fd;
	if (auto f = same_card(root, item)) return f;
	// Checked for every item: the names the NanoKVM keeps to itself.
	if (auto f = guard_top(root, item)) return f;
	if (job.operation == Operation::remove) {
		if (auto f = unused(root, item)) return f;
		Parent p;
		if (auto f = open_parent(root, item, p)) return f;
		auto f = remove_tree(p.dir.fd, p.base, item, [](const std::string &path) {
			auto used = unused_file(path);
			std::lock_guard lock(state.mu);
			if (!used) state.files++;
			return used;
		}, [] { return canceled() ? cancel_failure() : Failure{}; });
		sync_directory(p.dir.fd, item);
		return f;
	}
	const Where to = job.folder.child(base_name(item.name));
	// A name that is free below a folder may be the NanoKVM's own at the top.
	if (!parse_name(base_name(item.name), to.place, job.folder.name == ".")) return path_failure();
	if (auto f = same_card(places.target, to)) return f;
	if (auto f = guard_top(places.target, to)) return f;
	if (job.operation == Operation::move && item.place == to.place) return move_entry(root, item, places.target, to);
	if (job.operation == Operation::move)
		if (auto f = unused(root, item)) return f;
	Copy copy;
	copy.move = job.operation == Operation::move;
	if (auto f = copy_item(root, item, places.target, to, copy)) return f;
	if (job.operation == Operation::move) {
		// The copy may be gone with the next loss of power, or with the card.
		if (!copy.synced) return {"io", to.absolute() + " could not be flushed; " + item.absolute() + " stays"};
		return remove_copied(root, item, places.target, to, copy);
	}
	if (copy.skipped) return {"skipped", std::to_string(copy.skipped) + " links or special files of " + item.absolute() + " were not copied"};
	return {};
}

// Whether the next item would fail as well.
bool ends_job(std::string_view reason)
{
	return reason == "canceled" || reason == "space" || reason == "io" || reason == "unavailable" || reason == "readOnly" ||
	       reason == "changed";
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

// The places are closed again at the end of this: before the page hears that the job is done, and ejects the card.
void run_items(const Job &job)
{
	Places places;
	const Failure closed = places.open(job);
	// The whole amount, for the progress. An item that cannot be measured fails below, with its reason.
	if (!closed && job.operation != Operation::remove && (job.operation == Operation::copy || job.items.front().place != job.folder.place)) {
		std::uint64_t total = 0;
		for (const auto &item : job.items) {
			Parent p;
			Budget budget;
			if (!open_parent(places.source.fd, item, p)) (void)measure(p.dir.fd, p.base, item, total, budget);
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
		auto f = canceled() ? cancel_failure() : closed ? closed : run_item(job, item, places);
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
}

void run_claimed(const Job &job)
{
	run_items(job);
	std::lock_guard lock(state.mu);
	state.running = false;
	// Cancelled after the last item: nothing was left out.
	if (state.finished + state.failed == state.items) state.canceled = false;
	state.current.clear();
	state.to = Clock::now();
}

struct Body {
	std::string operation, volume, folderVolume, folder, sequence;   // sequence: of the card, when it is one of the places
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
	if (!parse_place(body.volume, item.place) || !parse_place(body.folderVolume, job.folder.place)) return false;
	std::uint64_t card = 0;
	if (!body.sequence.empty() && !parse_sequence(body.sequence, card)) return false;
	if ((item.place == Place::card || job.folder.place == Place::card) && !card) return false;
	item.card = job.folder.card = card;
	for (const auto &path : body.paths) {
		if (!parse_path(path, item) || item.name == ".") return false;
		job.items.push_back(item);
	}
	if (job.operation == Operation::remove) return true;
	return parse_path(body.folder, job.folder);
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
