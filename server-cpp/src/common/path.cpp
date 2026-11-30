#include "common/path.hpp"

namespace nkos::path {

std::string clean(std::string_view path)
{
	if (path.empty()) return ".";
	bool rooted = path[0] == '/';
	std::size_t n = path.size();
	std::string out;
	std::size_t r = 0, dotdot = 0;
	if (rooted) {
		out += '/';
		r = dotdot = 1;
	}
	while (r < n) {
		if (path[r] == '/') {
			r++;
		} else if (path[r] == '.' && (r + 1 == n || path[r + 1] == '/')) {
			r++;
		} else if (path[r] == '.' && path[r + 1] == '.' && (r + 2 == n || path[r + 2] == '/')) {
			r += 2;
			if (out.size() > dotdot) {
				// Back to the slash before the last element, which goes too.
				std::size_t w = out.size() - 1;
				while (w > dotdot && out[w] != '/') w--;
				out.resize(w);
			} else if (!rooted) {
				if (!out.empty()) out += '/';
				out += "..";
				dotdot = out.size();
			}
		} else {
			if ((rooted && out.size() != 1) || (!rooted && !out.empty())) out += '/';
			for (; r < n && path[r] != '/'; r++) out += path[r];
		}
	}
	return out.empty() ? "." : out;
}

std::string base(std::string_view path)
{
	if (path.empty()) return ".";
	while (!path.empty() && path.back() == '/') path.remove_suffix(1);
	auto slash = path.rfind('/');
	if (slash != std::string_view::npos) path = path.substr(slash + 1);
	return path.empty() ? "/" : std::string(path);
}

std::string dir(std::string_view path)
{
	auto slash = path.rfind('/');
	return clean(slash == std::string_view::npos ? std::string_view{} : path.substr(0, slash + 1));
}

std::string ext(std::string_view path)
{
	for (std::size_t i = path.size(); i-- > 0 && path[i] != '/';)
		if (path[i] == '.') return std::string(path.substr(i));
	return {};
}

std::string join(std::string_view a, std::string_view b)
{
	if (a.empty()) return b.empty() ? std::string() : clean(b);
	if (b.empty()) return clean(a);
	return clean(std::string(a) + "/" + std::string(b));
}

} // namespace nkos::path
