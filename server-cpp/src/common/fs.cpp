#include "common/fs.hpp"

#include "common/oserr.hpp"

#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nkos::fs {

std::string mkdir_all(const std::string &path, unsigned mode, int *err)
{
	auto fail = [&](int e) {
		if (err) *err = e;
		return oserr::path_error("mkdir", path, e);
	};
	struct stat st{};
	if (::stat(path.c_str(), &st) == 0) return S_ISDIR(st.st_mode) ? "" : fail(ENOTDIR);
	// The parent: path without its trailing slashes and its last element.
	std::size_t end = path.size();
	while (end > 0 && path[end - 1] == '/') end--;
	std::size_t j = end;
	while (j > 0 && path[j - 1] != '/') j--;
	if (j > 1)
		if (auto e = mkdir_all(path.substr(0, j - 1), mode, err); !e.empty()) return e;
	if (::mkdir(path.c_str(), mode) != 0) {
		int e = errno;
		// Made meanwhile, or a trailing "." or "..": fine if it is a directory now.
		if (::lstat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) return "";
		return fail(e);
	}
	return "";
}

int read_file(const std::string &path, std::string &out, const char **op)
{
	out.clear();
	int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		if (op) *op = "open";
		return errno;
	}
	char buf[16384];
	for (;;) {
		ssize_t n = ::read(fd, buf, sizeof buf);
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) {
			int e = errno;
			::close(fd);
			if (op) *op = "read";
			return e;
		}
		if (n == 0) break;
		out.append(buf, static_cast<std::size_t>(n));
	}
	::close(fd);
	return 0;
}

std::optional<std::string> read_file(const std::string &path)
{
	std::string data;
	if (read_file(path, data) != 0) return std::nullopt;
	return data;
}

} // namespace nkos::fs
