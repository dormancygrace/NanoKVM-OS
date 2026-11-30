#pragma once

// File-system operations with the server's error texts (common/oserr.hpp).

#include <optional>
#include <string>

namespace nkos::fs {

// os.MkdirAll: path and every missing parent, created with mode. "" when path is a directory afterwards (also when
// it was one already, or another process created it meanwhile), else "mkdir DIR: errno text" for the directory
// that could not be made; *err (when given) gets that errno.
std::string mkdir_all(const std::string &path, unsigned mode, int *err = nullptr);

// os.ReadFile: the whole file into out. 0, or the errno of the open or read that failed; *op (when given) is then
// "open" or "read", for oserr::path_error.
int read_file(const std::string &path, std::string &out, const char **op = nullptr);
// The whole file, or nullopt when it cannot be read.
std::optional<std::string> read_file(const std::string &path);

} // namespace nkos::fs
