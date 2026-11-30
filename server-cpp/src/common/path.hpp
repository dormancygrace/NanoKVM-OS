#pragma once

// Slash-separated paths as Go's path/filepath handles them on Linux: Clean (no repeated slashes, no "." elements, ".."
// resolved lexically, "." for an empty result), Base, Dir, Ext and Join (which cleans its result).

#include <string>
#include <string_view>

namespace nkos::path {

std::string clean(std::string_view path);
// The last element ("/" for a path of only slashes, "." for an empty one).
std::string base(std::string_view path);
// Everything but the last element, cleaned.
std::string dir(std::string_view path);
// The suffix from the last dot of the last element, or "".
std::string ext(std::string_view path);
// a and b joined with a slash and cleaned; an empty part is left out.
std::string join(std::string_view a, std::string_view b);

} // namespace nkos::path
