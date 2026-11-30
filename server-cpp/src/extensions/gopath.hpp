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
	std::string data;
	err = fs::read_file(path, data);
	if (err) return std::nullopt;
	return data;
}

using fs::mkdir_all;

} // namespace nkos::extensions::gopath
