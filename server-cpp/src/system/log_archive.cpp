#include "system/log_archive.hpp"

#include "config/config.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <cerrno>
#include <dirent.h>
#include <fcntl.h>
#include <iterator>
#include <map>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace nkos::system::logs {

namespace {

constexpr const char *slots[] = {"current", "previous", "older"};
constexpr const char *sources[] = {"system", "kernel", "application"};

// boot.json, which releases up to 5.4 also read and write, with more in it.
struct Source {
	int lines = 0;
	bool truncated = false;
	std::int64_t collectedAt = 0;
};
struct Record {
	std::string bootId;
	std::int64_t startedAt = 0, savedAt = 0;
	std::map<std::string, Source> sources;
};

bool is_directory(const std::string &path)
{
	struct stat st{};
	return ::lstat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool missing(const std::string &path)
{
	struct stat st{};
	return ::lstat(path.c_str(), &st) != 0 && errno == ENOENT;
}

// The last limit bytes of a regular file, from a line's beginning when it has more.
std::optional<SavedLog> tail(const std::string &path, std::size_t limit)
{
	int fd = ::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) return std::nullopt;
	SavedLog out;
	struct stat st{};
	bool ok = ::fstat(fd, &st) == 0 && S_ISREG(st.st_mode);
	if (ok) {
		auto size = static_cast<std::size_t>(st.st_size), length = std::min(size, limit);
		out.content.resize(length);
		ok = ::pread(fd, out.content.data(), length, static_cast<off_t>(size - length)) == static_cast<ssize_t>(length);
		out.truncated = size > length;
		out.saved_at = static_cast<std::int64_t>(st.st_mtim.tv_sec) * 1000 + st.st_mtim.tv_nsec / 1000000;
		if (out.truncated) {
			auto line = out.content.find('\n');
			out.content.erase(0, line == std::string::npos ? length : line + 1);
		}
	}
	::close(fd);
	if (!ok) return std::nullopt;
	return out;
}

// boot.json, SOURCE.log, or what a write of one that was cut off left.
bool our_name(const std::string &name)
{
	const auto of = config::temporary_of(name);
	const auto &file = of.empty() ? name : of;
	return file == "boot.json" || std::any_of(std::begin(sources), std::end(sources), [&](std::string source) { return file == source + ".log"; });
}

bool is_file(const std::string &path)
{
	struct stat st{};
	return ::lstat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

} // namespace

bool Archive::contents(const std::string &slot, std::vector<std::string> &names)
{
	const std::string path = dir + "/" + slot;
	names.clear();
	if (missing(path)) return true;
	if (!is_directory(path)) return trouble_ = reserve ? Trouble::foreign : Trouble::io, false;
	DIR *d = ::opendir(path.c_str());
	if (!d) return false;
	errno = 0;
	while (dirent *e = ::readdir(d))
		if (std::string_view name = e->d_name; name != "." && name != "..") names.emplace_back(name);
	const bool all = errno == 0;
	::closedir(d);
	if (!reserve) return true;
	// Ours as a whole, or only begun: then there is no more than a temporary file.
	std::int64_t started = 0;
	const bool known = boot_of(slot, started).has_value();
	if (!all) return false;
	for (const auto &name : names)
		if (!our_name(name) || !is_file(path + "/" + name) || (!known && config::temporary_of(name).empty()))
			return trouble_ = Trouble::foreign, false;
	return true;
}

// Also what a write that was cut off left there.
bool Archive::remove_slot(const std::string &slot)
{
	const std::string path = dir + "/" + slot;
	std::vector<std::string> names;
	if (!contents(slot, names)) return false;
	if (missing(path)) return true;
	for (const auto &name : names)
		if (::unlink((path + "/" + name).c_str()) != 0) return false;
	return ::rmdir(path.c_str()) == 0;
}

bool Archive::room(std::uint64_t bytes)
{
	struct statvfs sv{};
	if (!reserve) return true;
	if (::statvfs(dir.c_str(), &sv) != 0) return false;
	// Beside the bytes: the clusters that a file and its folder begin.
	if (std::uint64_t(sv.f_bavail) * sv.f_frsize >= bytes + 2 * std::uint64_t(sv.f_frsize) + reserve) return true;
	trouble_ = Trouble::space;
	return false;
}

std::string_view lines_after(std::string_view saved, std::string_view lines)
{
	if (saved.ends_with('\n')) saved.remove_suffix(1);
	auto last = saved.substr(saved.rfind('\n') + 1);  // npos + 1 is 0
	if (last.empty()) return lines;
	for (std::size_t at = 0; at < lines.size();) {
		auto end = std::min(lines.find('\n', at), lines.size());
		auto next = std::min(end + 1, lines.size());
		if (lines.substr(at, end - at) == last) return lines.substr(next);
		at = next;
	}
	return lines;
}

std::optional<std::string> Archive::boot_of(const std::string &slot, std::int64_t &started_at) const
{
	auto text = is_directory(dir + "/" + slot) ? tail(dir + "/" + slot + "/boot.json", 4096) : std::nullopt;
	Record record;
	if (!text || glz::read<glz::opts{.error_on_unknown_keys = false}>(record, text->content) || record.bootId.empty())
		return std::nullopt;
	started_at = record.startedAt;
	return record.bootId;
}

bool Archive::rotate()
{
	const std::string current = dir + "/current", previous = dir + "/previous", older = dir + "/older";
	trouble_ = Trouble::io;
	if (missing(current)) return true;
	if (!is_directory(dir)) return false;
	std::int64_t started = 0;
	auto saved = boot_of("current", started);
	if (saved == boot) return true;
	if (!saved) return remove_slot("current");  // unreadable: which boot it was is not known
	// On a card nothing moves unless all of it is from here.
	std::vector<std::string> names;
	for (const char *slot : slots)
		if (reserve && !contents(slot, names)) return false;
	if (!remove_slot("older")) return false;
	if (!missing(previous) && ::rename(previous.c_str(), older.c_str()) != 0) return false;
	return ::rename(current.c_str(), previous.c_str()) == 0;
}

bool Archive::prepare(std::int64_t started_at, bool &created)
{
	created = false;
	if (::mkdir(dir.c_str(), 0700) != 0 && (errno != EEXIST || !is_directory(dir))) return false;
	if (!rotate()) return false;
	const std::string current = dir + "/current";
	if (!missing(current)) return true;
	if (!room(4096)) return false;
	if (::chmod(dir.c_str(), 0700) != 0 || ::mkdir(current.c_str(), 0700) != 0) return false;
	created = true;
	Record record{boot, started_at, started_at, {}};
	for (const char *source : sources) record.sources[source] = {0, false, started_at};
	std::string json;
	(void)glz::write_json(record, json);
	if (config::atomic_write(current + "/boot.json", json, 0600)) return true;
	(void)remove_slot("current");
	return false;
}

bool Archive::has(const std::string &source) const { return !missing(dir + "/current/" + source + ".log"); }

bool Archive::write(const std::string &source, std::string_view lines, bool anew)
{
	const std::string path = dir + "/current/" + source + ".log";
	trouble_ = Trouble::io;
	if (!room(lines.size())) return false;
	if (anew) return config::atomic_write(path, lines, 0600);
	int fd = ::open(path.c_str(), O_WRONLY | O_APPEND | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) return false;
	struct stat st{};
	bool ok = ::fstat(fd, &st) == 0 && S_ISREG(st.st_mode);
	if (ok && static_cast<std::size_t>(st.st_size) + lines.size() > file_limit) {
		::close(fd);
		auto old = tail(path, kept);
		// Both files are there for a moment.
		return old && room(old->content.size() + lines.size()) && config::atomic_write(path, old->content.append(lines), 0600);
	}
	// One append and one fsync: no new directory entry, which would make F2FS write a checkpoint.
	std::size_t done = 0;
	while (ok && done < lines.size()) {
		ssize_t n = ::write(fd, lines.data() + done, lines.size() - done);
		if (n < 0 && errno == EINTR) continue;
		ok = n > 0;
		if (ok) done += static_cast<std::size_t>(n);
	}
	ok = ok && ::fsync(fd) == 0;
	// The next save writes these lines again.
	if (!ok && done > 0) (void)!::ftruncate(fd, st.st_size);
	::close(fd);
	return ok;
}

std::vector<SavedBoot> Archive::boots() const
{
	std::vector<SavedBoot> out;
	for (const char *slot : slots) {
		SavedBoot saved{slot, 0, 0};
		if (!boot_of(slot, saved.started_at)) continue;
		for (std::string source : sources) {
			struct stat st{};
			if (::lstat((dir + "/" + slot + "/" + source + ".log").c_str(), &st) == 0)
				saved.saved_at = std::max(saved.saved_at, static_cast<std::int64_t>(st.st_mtim.tv_sec) * 1000);
		}
		out.push_back(std::move(saved));
	}
	return out;
}

std::optional<SavedLog> Archive::read(const std::string &slot, const std::string &source) const
{
	std::int64_t started = 0;
	if (!boot_of(slot, started)) return std::nullopt;
	return tail(dir + "/" + slot + "/" + source + ".log", kept);
}

} // namespace nkos::system::logs
