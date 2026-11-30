#include "notify/mail.hpp"

#include "common/base64.hpp"
#include "notify/gostd.hpp"

#include <chrono>

namespace nkos::notify::mail {

namespace {

bool printable(std::string_view s)
{
	for (unsigned char c : s)
		if (c < 0x20 || c > 0x7e) return false;
	return true;
}

// The characters of a local part or a host label: a letter, a digit, one of the signs RFC 5322 allows in an atom, or
// a byte of a UTF-8 character.
bool atom(std::string_view s, std::string_view signs)
{
	if (s.empty()) return false;
	for (unsigned char c : s) {
		bool ok = c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
		          signs.find(static_cast<char>(c)) != std::string_view::npos;
		if (!ok) return false;
	}
	return true;
}

// Dot-separated atoms.
bool dotted(std::string_view s, std::string_view signs)
{
	for (;;) {
		auto dot = s.find('.');
		if (!atom(s.substr(0, dot), signs)) return false;
		if (dot == std::string_view::npos) return true;
		s.remove_prefix(dot + 1);
	}
}

bool utf8(std::string_view s)
{
	for (std::size_t i = 0; i < s.size();) {
		auto [r, n] = gostd::decode_rune(s, i);
		if (r == 0xfffd && n == 1) return false;
		i += n;
	}
	return true;
}

bool valid(std::string_view address)
{
	auto at = address.rfind('@');
	if (at == std::string_view::npos || address.size() > 254 || !utf8(address)) return false;
	return dotted(address.substr(0, at), "!#$%&'*+-/=?^_`{|}~") && dotted(address.substr(at + 1), "-");
}

} // namespace

std::optional<Address> parse(std::string_view text)
{
	std::string s = gostd::trim_space(text);
	Address a;
	if (s.empty() || s.back() != '>') {
		a.address = s;
	} else {
		auto open = s.rfind('<');
		if (open == std::string::npos) return std::nullopt;
		a.address = s.substr(open + 1, s.size() - open - 2);
		std::string name = gostd::trim_space(std::string_view(s).substr(0, open));
		if (name.size() >= 2 && name.front() == '"' && name.back() == '"') {
			for (std::size_t i = 1; i + 1 < name.size(); i++) {
				if (name[i] == '"') return std::nullopt;
				if (name[i] == '\\' && ++i + 1 >= name.size()) return std::nullopt;
				a.name += name[i];
			}
		} else {
			if (name.find_first_of("\"<>()[]:;@\\,") != std::string::npos) return std::nullopt;
			a.name = name;
		}
		for (unsigned char c : a.name)
			if (c < 0x20 || c == 0x7f) return std::nullopt;
		if (!utf8(a.name)) return std::nullopt;
	}
	if (!valid(a.address)) return std::nullopt;
	return a;
}

std::string encoded(std::string_view text)
{
	if (printable(text)) return std::string(text);
	// 45 bytes make 60 base64 characters: with "=?utf-8?b?" and "?=" a word of 72. A character is not split.
	std::string out;
	for (std::size_t i = 0; i < text.size();) {
		std::size_t n = 0;
		while (i + n < text.size()) {
			std::size_t len = gostd::decode_rune(text, i + n).second;
			if (n + len > 45) break;
			n += len;
		}
		out += (out.empty() ? "" : " ") + std::string("=?utf-8?b?") + base64::encode(text.substr(i, n)) + "?=";
		i += n;
	}
	return out;
}

std::string Address::header() const
{
	std::string s = "<" + address + ">";
	if (name.empty()) return s;
	if (!printable(name)) return encoded(name) + " " + s;
	std::string quoted = "\"";
	for (char c : name) {
		if (c == '"' || c == '\\') quoted += '\\';
		quoted += c;
	}
	return quoted + "\" " + s;
}

std::vector<std::string> headers(const Address &from, const std::vector<std::string> &to, const Rendered &r,
                                 const std::string &message_id)
{
	std::string domain = "nanokvm";
	if (auto at = from.address.rfind('@'); at != std::string::npos) domain = from.address.substr(at + 1);
	std::string list;
	for (std::size_t i = 0; i < to.size(); i++) list += (i ? ", " : "") + to[i];
	auto secs = std::chrono::floor<std::chrono::seconds>(r.time.time_since_epoch()).count();
	return {
		"From: " + from.header(),
		"To: " + list,
		"Subject: " + encoded("[" + r.device + "] " + r.title),
		"Date: " + gostd::format_rfc1123z(r.time),
		"Message-ID: <" + (message_id.empty() ? new_id() : message_id) + "." + std::to_string(secs) + "@" + domain + ">",
		// Out-of-office replies are not sent to it (RFC 3834).
		"Auto-Submitted: auto-generated",
	};
}

} // namespace nkos::notify::mail
