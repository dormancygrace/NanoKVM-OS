#include "common/text.hpp"

#include <algorithm>
#include <iterator>

namespace nkos::text {

namespace {

constexpr std::pair<char32_t, char32_t> print_ranges[] = {
#include "common/unicode_print.inc"
};

constexpr char hex_digits[] = "0123456789abcdef";

std::string quote_with(std::string_view s, char q)
{
	std::string out(1, q);
	auto escape = [&](char kind, char32_t v, int digits) {
		out += '\\';
		out += kind;
		for (int shift = 4 * (digits - 1); shift >= 0; shift -= 4) out += hex_digits[(v >> shift) & 15];
	};
	for (std::size_t i = 0; i < s.size();) {
		auto [r, width] = decode_rune(s, i);
		if (width == 1 && r == 0xfffd) {
			escape('x', static_cast<unsigned char>(s[i]), 2);
			i++;
			continue;
		}
		i += width;
		if (r == static_cast<char32_t>(q) || r == '\\') {
			out += '\\';
			out += static_cast<char>(r);
			continue;
		}
		if (is_print(r)) {
			append_rune(out, r);
			continue;
		}
		switch (r) {
		case '\a': out += "\\a"; continue;
		case '\b': out += "\\b"; continue;
		case '\f': out += "\\f"; continue;
		case '\n': out += "\\n"; continue;
		case '\r': out += "\\r"; continue;
		case '\t': out += "\\t"; continue;
		case '\v': out += "\\v"; continue;
		}
		if (r < ' ' || r == 0x7f) escape('x', r, 2);
		else if (r < 0x10000) escape('u', r, 4);
		else escape('U', r, 8);
	}
	return out + q;
}

} // namespace

std::pair<char32_t, std::size_t> decode_rune(std::string_view s, std::size_t i)
{
	unsigned char c = static_cast<unsigned char>(s[i]);
	if (c < 0x80) return {c, 1};
	int n = c >= 0xf0 && c <= 0xf4 ? 4 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xc2 && c < 0xe0 ? 2 : 0;
	if (n == 0 || i + n > s.size()) return {0xfffd, 1};
	char32_t r = n == 4 ? c & 7 : n == 3 ? c & 15 : c & 31;
	for (int k = 1; k < n; k++) {
		unsigned char cc = static_cast<unsigned char>(s[i + k]);
		if ((cc & 0xc0) != 0x80) return {0xfffd, 1};
		r = (r << 6) | (cc & 0x3f);
	}
	// Overlong forms, surrogates and values beyond U+10FFFF are invalid.
	if ((n == 3 && (r < 0x800 || (r >= 0xd800 && r <= 0xdfff))) || (n == 4 && (r < 0x10000 || r > 0x10ffff)))
		return {0xfffd, 1};
	return {r, static_cast<std::size_t>(n)};
}

void append_rune(std::string &out, char32_t r)
{
	if (r > 0x10ffff || (r >= 0xd800 && r <= 0xdfff)) r = 0xfffd;
	if (r < 0x80) {
		out += static_cast<char>(r);
	} else if (r < 0x800) {
		out += static_cast<char>(0xc0 | (r >> 6));
		out += static_cast<char>(0x80 | (r & 0x3f));
	} else if (r < 0x10000) {
		out += static_cast<char>(0xe0 | (r >> 12));
		out += static_cast<char>(0x80 | ((r >> 6) & 0x3f));
		out += static_cast<char>(0x80 | (r & 0x3f));
	} else {
		out += static_cast<char>(0xf0 | (r >> 18));
		out += static_cast<char>(0x80 | ((r >> 12) & 0x3f));
		out += static_cast<char>(0x80 | ((r >> 6) & 0x3f));
		out += static_cast<char>(0x80 | (r & 0x3f));
	}
}

bool valid_utf8(std::string_view s)
{
	for (std::size_t i = 0; i < s.size();) {
		auto [r, n] = decode_rune(s, i);
		if (r == 0xfffd && n == 1) return false;
		i += n;
	}
	return true;
}

std::size_t rune_count(std::string_view s)
{
	std::size_t n = 0;
	for (std::size_t i = 0; i < s.size(); i += decode_rune(s, i).second) n++;
	return n;
}

bool is_space(char32_t r)
{
	switch (r) {
	case '\t': case '\n': case '\v': case '\f': case '\r': case ' ': case 0x85: case 0xa0: case 0x1680: case 0x2028:
	case 0x2029: case 0x202f: case 0x205f: case 0x3000:
		return true;
	}
	return r >= 0x2000 && r <= 0x200a;
}

std::string trim_space(std::string_view s)
{
	std::size_t start = 0;
	while (start < s.size()) {
		auto [r, n] = decode_rune(s, start);
		if (!is_space(r)) break;
		start += n;
	}
	std::size_t end = s.size();
	while (end > start) {
		// The last rune: back to its first byte, at most four bytes.
		std::size_t at = end - 1;
		while (at > start && (static_cast<unsigned char>(s[at]) & 0xc0) == 0x80 && end - at < 4) at--;
		auto [r, n] = decode_rune(s, at);
		// Not a whole rune ending here: an invalid byte, which is no space.
		if (at + n != end || !is_space(r)) break;
		end = at;
	}
	return std::string(s.substr(start, end - start));
}

std::vector<std::string> fields(std::string_view s)
{
	std::vector<std::string> out;
	std::size_t start = std::string_view::npos;
	for (std::size_t i = 0; i < s.size();) {
		auto [r, n] = decode_rune(s, i);
		if (is_space(r)) {
			if (start != std::string_view::npos) out.emplace_back(s.substr(start, i - start));
			start = std::string_view::npos;
		} else if (start == std::string_view::npos) {
			start = i;
		}
		i += n;
	}
	if (start != std::string_view::npos) out.emplace_back(s.substr(start));
	return out;
}

bool is_print(char32_t r)
{
	auto it = std::upper_bound(std::begin(print_ranges), std::end(print_ranges), r,
	                           [](char32_t v, const std::pair<char32_t, char32_t> &range) { return v < range.first; });
	return it != std::begin(print_ranges) && r <= std::prev(it)->second;
}

std::string quote(std::string_view s) { return quote_with(s, '"'); }

std::string quote_rune(char32_t r)
{
	if (r > 0x10ffff || (r >= 0xd800 && r <= 0xdfff)) r = 0xfffd;
	std::string s;
	append_rune(s, r);
	return quote_with(s, '\'');
}

} // namespace nkos::text
