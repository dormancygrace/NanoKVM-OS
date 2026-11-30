#pragma once

// Go's strings functions as the update and recovery code uses them on package lists, apk output and settings files:
// strings.Fields and strings.TrimSpace split and trim on Unicode white space (unicode.IsSpace), not only ASCII;
// strings.Split keeps empty parts.

#include "common/text.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace nkos::gostr {

using text::fields;
using text::trim_space;

inline std::vector<std::string> split(std::string_view s, std::string_view sep)
{
	std::vector<std::string> out;
	std::size_t start = 0;
	for (;;) {
		std::size_t at = s.find(sep, start);
		if (at == std::string_view::npos) break;
		out.emplace_back(s.substr(start, at - start));
		start = at + sep.size();
	}
	out.emplace_back(s.substr(start));
	return out;
}

inline std::string join(const std::vector<std::string> &parts, std::string_view sep)
{
	std::string out;
	for (std::size_t i = 0; i < parts.size(); i++) {
		if (i) out += sep;
		out += parts[i];
	}
	return out;
}

// strings.FieldsFunc(s, func(r) bool { return strings.ContainsRune(set, r) }) for an ASCII set.
inline std::vector<std::string> fields_ascii(std::string_view s, std::string_view set)
{
	std::vector<std::string> out;
	std::size_t start = std::string_view::npos;
	for (std::size_t i = 0; i < s.size(); i++) {
		if (set.find(s[i]) != std::string_view::npos) {
			if (start != std::string_view::npos) out.emplace_back(s.substr(start, i - start)), start = std::string_view::npos;
		} else if (start == std::string_view::npos) {
			start = i;
		}
	}
	if (start != std::string_view::npos) out.emplace_back(s.substr(start));
	return out;
}

inline bool has_prefix(std::string_view s, std::string_view p) { return s.substr(0, p.size()) == p; }
inline bool has_suffix(std::string_view s, std::string_view p) { return s.size() >= p.size() && s.substr(s.size() - p.size()) == p; }
inline bool contains(std::string_view s, std::string_view p) { return s.find(p) != std::string_view::npos; }

// strings.ToLower as far as a search for an ASCII word can tell: ASCII letters, and the Kelvin sign (U+212A),
// whose lower case is "k".
inline std::string to_lower_ascii(std::string_view s)
{
	std::string out;
	for (std::size_t i = 0; i < s.size(); i++) {
		char c = s[i];
		if (s.substr(i, 3) == "\xe2\x84\xaa") {
			out += 'k';
			i += 2;
			continue;
		}
		out += c >= 'A' && c <= 'Z' ? static_cast<char>(c | 0x20) : c;
	}
	return out;
}

} // namespace nkos::gostr
