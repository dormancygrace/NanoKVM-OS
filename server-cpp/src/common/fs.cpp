#include "common/fs.hpp"

#include "common/oserr.hpp"

#include <cerrno>
#include <sys/stat.h>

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

} // namespace nkos::fs
