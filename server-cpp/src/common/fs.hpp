#pragma once

// File-system operations with the server's error texts (common/oserr.hpp).

#include <string>

namespace nkos::fs {

// os.MkdirAll: path and every missing parent, created with mode. "" when path is a directory afterwards (also when
// it was one already, or another process created it meanwhile), else "mkdir DIR: errno text" for the directory
// that could not be made; *err (when given) gets that errno.
std::string mkdir_all(const std::string &path, unsigned mode, int *err = nullptr);

} // namespace nkos::fs
