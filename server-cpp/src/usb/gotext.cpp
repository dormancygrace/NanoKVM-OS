#include "usb/gotext.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace nkos::usb::gotext {

namespace {

constexpr std::pair<char32_t, char32_t> print_ranges[] = {
#include "usb/unicode_print.inc"
};

constexpr char hex_digits[] = "0123456789abcdef";

} // namespace

char32_t decode_rune(std::string_view s, std::size_t &size)
{
	if (s.empty()) {
		size = 0;
		return 0xfffd;
	}
	auto [r, n] = text::decode_rune(s, 0);
	size = n;
	return r;
}

bool is_print(char32_t r)
{
	auto it = std::upper_bound(std::begin(print_ranges), std::end(print_ranges), r,
	                           [](char32_t v, const std::pair<char32_t, char32_t> &range) { return v < range.first; });
	return it != std::begin(print_ranges) && r <= std::prev(it)->second;
}

namespace {

std::string quote_with(std::string_view s, char q)
{
	std::string out(1, q);
	for (std::size_t i = 0; i < s.size();) {
		std::size_t width;
		char32_t r = decode_rune(s.substr(i), width);
		if (width == 1 && r == 0xfffd) {
			unsigned char c = static_cast<unsigned char>(s[i]);
			out += "\\x";
			out += hex_digits[c >> 4];
			out += hex_digits[c & 15];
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
		if (r < ' ' || r == 0x7f) {
			out += "\\x";
			out += hex_digits[r >> 4];
			out += hex_digits[r & 15];
		} else if (r < 0x10000) {
			out += "\\u";
			for (int shift = 12; shift >= 0; shift -= 4) out += hex_digits[(r >> shift) & 15];
		} else {
			out += "\\U";
			for (int shift = 28; shift >= 0; shift -= 4) out += hex_digits[(r >> shift) & 15];
		}
	}
	return out + q;
}

} // namespace

std::string quote(std::string_view s) { return quote_with(s, '"'); }

std::string quote_rune(char32_t r)
{
	if (r > 0x10ffff || (r >= 0xd800 && r <= 0xdfff)) r = 0xfffd;
	std::string s;
	append_rune(s, r);
	return quote_with(s, '\'');
}

std::string json_string(std::string_view s)
{
	std::string out = "\"";
	for (std::size_t i = 0; i < s.size();) {
		unsigned char c = static_cast<unsigned char>(s[i]);
		if (c < 0x80) {
			i++;
			switch (c) {
			case '\\': out += "\\\\"; continue;
			case '"': out += "\\\""; continue;
			case '\b': out += "\\b"; continue;
			case '\f': out += "\\f"; continue;
			case '\n': out += "\\n"; continue;
			case '\r': out += "\\r"; continue;
			case '\t': out += "\\t"; continue;
			}
			if (c < 0x20 || c == '<' || c == '>' || c == '&') {
				out += "\\u00";
				out += hex_digits[c >> 4];
				out += hex_digits[c & 15];
			} else {
				out += static_cast<char>(c);
			}
			continue;
		}
		std::size_t n;
		char32_t r = decode_rune(s.substr(i), n);
		// Go 1.27's encoder (json/v2 underneath) replaces invalid UTF-8 with U+FFFD.
		if (r == 0xfffd && n == 1) out += "\xef\xbf\xbd";
		else if (r == 0x2028 || r == 0x2029) out += r == 0x2028 ? "\\u2028" : "\\u2029";
		else out.append(s.substr(i, n));
		i += n;
	}
	return out + "\"";
}

std::string pad_right(std::string_view s, std::size_t width)
{
	std::size_t runes = rune_count(s);
	std::string out(s);
	if (runes < width) out.append(width - runes, ' ');
	return out;
}

std::string json_float(double f)
{
	char buf[64];
	double abs = std::fabs(f);
	bool exp = abs != 0 && (abs < 1e-6 || abs >= 1e21);
	auto r = std::to_chars(buf, buf + sizeof buf, f, exp ? std::chars_format::scientific : std::chars_format::fixed);
	std::string out(buf, r.ptr);
	if (exp) {
		std::size_t n = out.size();
		if (n >= 4 && out[n - 4] == 'e' && out[n - 3] == '-' && out[n - 2] == '0') out.erase(n - 2, 1);
	}
	return out;
}

} // namespace nkos::usb::gotext
