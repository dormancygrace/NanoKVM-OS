#pragma once

// Go's path/filepath and os helpers the extensions family needs, with Go's semantics and error texts.

#include "common/fs.hpp"
#include "common/oserr.hpp"
#include "common/path.hpp"

#include <cerrno>
#include <fcntl.h>
#include <optional>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

namespace nkos::extensions::gopath {

// filepath.Join of a clean directory and a name without separators.
inline std::string join(const std::string &dir, const std::string &name) { return dir == "/" ? "/" + name : dir + "/" + name; }

using path::base;
using path::ext;

// filepath.Dir for an absolute clean path.
inline std::string dir(const std::string &path)
{
	auto slash = path.rfind('/');
	if (slash == std::string::npos) return ".";
	return slash == 0 ? "/" : path.substr(0, slash);
}

using oserr::path_error;

// os.ReadFile, with the errno of a failure.
inline std::optional<std::string> read_file(const std::string &path, int &err)
{
	err = 0;
	int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		err = errno;
		return std::nullopt;
	}
	std::string data;
	char buf[16384];
	while (true) {
		ssize_t n = ::read(fd, buf, sizeof buf);
		if (n < 0 && errno == EINTR) continue;
		if (n < 0) {
			err = errno;
			::close(fd);
			return std::nullopt;
		}
		if (n == 0) break;
		data.append(buf, static_cast<std::size_t>(n));
	}
	::close(fd);
	return data;
}

using fs::mkdir_all;

} // namespace nkos::extensions::gopath
