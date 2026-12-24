#include "video/saved_recordings.hpp"

#include "common/fs.hpp"
#include "common/log.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <linux/magic.h>
#include <map>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace nkos::video::saved {

namespace {

// Written data goes to the card at least this often, so that a long save does not fill the memory with it.
constexpr std::uint64_t sync_every = 4u << 20;
constexpr std::string_view suffix = ".mp4", unfinished = ".mp4.part";

std::string failure(std::string_view what, int e) { return std::string(what) + ": " + std::strerror(e); }

// Without the card /data is a small tmpfs or a directory of the root file system: nothing is saved there.
std::string check_card(const Place &place)
{
	if (!place.card) return {};
	struct stat data{}, root{};
	struct statfs fs{};
	if (::stat(place.data.c_str(), &data) != 0 || ::stat("/", &root) != 0 || ::statfs(place.data.c_str(), &fs) != 0)
		return failure(place.data, errno);
	if (data.st_dev == root.st_dev || fs.f_type == TMPFS_MAGIC) return "the card's data partition is not available";
	return {};
}

std::string part_name(std::string_view id, std::size_t part)
{
	return std::string(id) + "-" + std::to_string(part) + std::string(suffix);
}

std::vector<std::string> names(const Place &place)
{
	std::vector<std::string> out;
	if (!check_card(place).empty()) return out;
	DIR *d = ::opendir(place.folder().c_str());
	if (!d) return out;
	while (dirent *entry = ::readdir(d)) out.emplace_back(entry->d_name);
	::closedir(d);
	return out;
}

bool number(std::string_view text, std::int64_t &value)
{
	if (text.empty() || text.size() > 12 || text.find_first_not_of("0123456789") != std::string_view::npos) return false;
	return std::from_chars(text.data(), text.data() + text.size(), value).ec == std::errc();
}

bool split_id(std::string_view id, std::int64_t &at, std::string_view &kind)
{
	auto dash = id.find('-');
	if (dash == std::string_view::npos || !number(id.substr(0, dash), at)) return false;
	kind = id.substr(dash + 1);
	return kind == "bsod" || kind == "panic";
}

std::uint64_t size_of(const Recording &r)
{
	std::uint64_t sum = 0;
	for (auto size : r.parts) sum += size;
	return sum;
}

} // namespace

std::string recording_id(std::int64_t at, std::string_view kind) { return std::to_string(at) + "-" + std::string(kind); }

bool valid_id(std::string_view id)
{
	std::int64_t at;
	std::string_view kind;
	return split_id(id, at, kind);
}

std::vector<Recording> list(const Place &place)
{
	std::map<std::string, std::map<std::int64_t, std::uint64_t>> found;
	for (const auto &name : names(place)) {
		if (!name.ends_with(suffix)) continue;
		std::string_view stem = std::string_view(name).substr(0, name.size() - suffix.size());
		auto dash = stem.rfind('-');
		std::int64_t part;
		if (dash == std::string_view::npos || !valid_id(stem.substr(0, dash)) || !number(stem.substr(dash + 1), part)) continue;
		struct stat st{};
		if (::lstat((place.folder() + "/" + name).c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
		found[std::string(stem.substr(0, dash))][part] = static_cast<std::uint64_t>(st.st_size);
	}
	std::vector<Recording> out;
	for (const auto &[id, parts] : found) {
		Recording r;
		std::string_view kind;
		split_id(id, r.at, kind);
		r.id = id;
		r.kind = kind;
		// Parts are written in order, so the first missing one ends the recording.
		for (std::int64_t n = 1; parts.contains(n); n++) r.parts.push_back(parts.at(n));
		if (!r.parts.empty()) out.push_back(std::move(r));
	}
	std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.at != b.at ? a.at > b.at : a.id > b.id; });
	return out;
}

void clean(const Place &place)
{
	for (const auto &name : names(place))
		if (name.ends_with(unfinished)) ::unlink((place.folder() + "/" + name).c_str());
}

std::string remove(const Place &place, const std::string &id)
{
	if (!valid_id(id)) return "no such recording";
	std::string error;
	for (const auto &name : names(place)) {
		if (!name.starts_with(id + "-") || !name.ends_with(suffix)) continue;
		if (::unlink((place.folder() + "/" + name).c_str()) != 0 && errno != ENOENT) error = failure(name, errno);
	}
	return error;
}

std::string make_room(const Place &place, std::uint64_t bytes)
{
	if (auto e = check_card(place); !e.empty()) return e;
	struct statvfs sv{};
	if (::statvfs(place.data.c_str(), &sv) != 0) return failure(place.data, errno);
	std::uint64_t free = static_cast<std::uint64_t>(sv.f_bavail) * sv.f_frsize, needed = bytes + place.reserve;
	auto kept = list(place);
	std::vector<std::string> go;
	while (!kept.empty() && (kept.size() >= max_recordings || free < needed)) {
		free += size_of(kept.back());
		go.push_back(kept.back().id);
		kept.pop_back();
	}
	if (free < needed) return "the card has too little free space";
	for (const auto &id : go)
		if (auto e = remove(place, id); !e.empty()) return e;
	// A download can keep a removed part open. Count only space the card has actually recovered.
	if (!go.empty()) {
		if (::statvfs(place.data.c_str(), &sv) != 0) return failure(place.data, errno);
		if (static_cast<std::uint64_t>(sv.f_bavail) * sv.f_frsize < needed) return "the card has too little free space";
	}
	return {};
}

int open_part(const Place &place, const std::string &id, std::size_t part, std::int64_t &size)
{
	if (!valid_id(id) || !check_card(place).empty()) return -1;
	int fd = ::open((place.folder() + "/" + part_name(id, part)).c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) return -1;
	struct stat st{};
	if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
		::close(fd);
		return -1;
	}
	size = st.st_size;
	return fd;
}

std::unique_ptr<Writer> Writer::create(const Place &place, const std::string &id, std::size_t part, std::string &error)
{
	if (error = check_card(place); !error.empty()) return nullptr;
	if (!valid_id(id)) {
		error = "invalid name";
		return nullptr;
	}
	if (error = fs::mkdir_all(place.folder(), 0700); !error.empty()) return nullptr;
	std::unique_ptr<Writer> w(new Writer);
	w->folder_ = ::open(place.folder().c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (w->folder_ < 0) {
		error = failure(place.folder(), errno);
		return nullptr;
	}
	w->name_ = part_name(id, part);
	w->temp_ = w->name_ + ".part";
	w->fd_ = ::openat(w->folder_, w->temp_.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (w->fd_ < 0) {
		error = failure(w->temp_, errno);
		return nullptr;
	}
	return w;
}

Writer::~Writer()
{
	if (fd_ >= 0) {
		::close(fd_);
		if (!committed_) ::unlinkat(folder_, temp_.c_str(), 0);
	}
	if (folder_ >= 0) ::close(folder_);
}

std::string Writer::write(std::string_view data)
{
	while (!data.empty()) {
		auto n = ::write(fd_, data.data(), data.size());
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) return failure(temp_, n < 0 ? errno : EIO);
		data.remove_prefix(static_cast<std::size_t>(n));
		unsynced_ += static_cast<std::uint64_t>(n);
	}
	if (unsynced_ >= sync_every) {
		if (::fdatasync(fd_) != 0) return failure(temp_, errno);
		(void)::posix_fadvise(fd_, 0, 0, POSIX_FADV_DONTNEED);
		unsynced_ = 0;
	}
	return {};
}

std::string Writer::commit()
{
	if (::fsync(fd_) != 0) return failure(temp_, errno);
	(void)::posix_fadvise(fd_, 0, 0, POSIX_FADV_DONTNEED);
	if (::renameat(folder_, temp_.c_str(), folder_, name_.c_str()) != 0) return failure(name_, errno);
	committed_ = true;
	if (::fsync(folder_) != 0) log::warn("saved recordings: {}", failure("sync", errno));
	return {};
}

} // namespace nkos::video::saved
