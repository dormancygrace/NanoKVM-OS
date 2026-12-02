#pragma once

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace nkos::usb::printer
{
inline constexpr char spool[] = "/var/lib/nanokvm/print-jobs";
inline constexpr size_t max_jobs = 4, max_bytes = 16 * 1024 * 1024;
struct Job {
	std::string name;
	int64_t size;
};

inline bool job_name(std::string_view name)
{
	if (!name.starts_with("print-") || name.size() > 32)
		return false;
	auto dot = name.rfind('.');
	if (dot == name.npos || dot <= 6 || (name.substr(dot) != ".pdf" && name.substr(dot) != ".ps"))
		return false;
	return name.substr(6, dot - 6).find_first_not_of("0123456789") == name.npos;
}

inline std::string path(std::string_view name) { return std::string(spool) + "/" + std::string(name); }

inline bool sync_dir(const char *name)
{
	int fd = open(name, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd < 0)
		return false;
	bool ok = fsync(fd) == 0;
	close(fd);
	return ok;
}

inline bool list(std::vector<Job> &jobs)
{
	DIR *dir = opendir(spool);
	if (!dir)
		return errno == ENOENT;
	bool ok;
	for (;;) {
		errno = 0;
		auto *entry = readdir(dir);
		if (!entry) {
			ok = errno == 0;
			break;
		}
		if (!job_name(entry->d_name))
			continue;
		struct stat st{};
		if (fstatat(dirfd(dir), entry->d_name, &st, AT_SYMLINK_NOFOLLOW) != 0) {
			if (errno == ENOENT)
				continue;
			ok = false;
			break;
		}
		if (S_ISREG(st.st_mode))
			jobs.push_back({entry->d_name, st.st_size});
	}
	closedir(dir);
	return ok;
}
} // namespace nkos::usb::printer
