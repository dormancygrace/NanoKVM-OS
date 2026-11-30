#include "usb/gotext.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace nkos::usb::gotext {

namespace {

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

namespace {

} // namespace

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
