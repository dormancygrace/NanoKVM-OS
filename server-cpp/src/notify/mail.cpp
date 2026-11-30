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

// A local part in double quotes: any character but a control one, a quote or a backslash only after a backslash.
bool quoted_local(std::string_view s)
{
	if (s.size() < 3 || s.front() != '"' || s.back() != '"') return false;
	for (std::size_t i = 1; i + 1 < s.size(); i++) {
		unsigned char c = static_cast<unsigned char>(s[i]);
		if (c == '"') return false;
		// The character after a backslash is checked like any other.
		if (c == '\\') {
			if (++i + 1 >= s.size()) return false;
			c = static_cast<unsigned char>(s[i]);
		}
		if ((c < 0x20 && c != '\t') || c == 0x7f) return false;
	}
	return true;
}

// A display name: words and quoted strings, in any mix ('Operations "Night Shift"'), joined by single spaces.
std::optional<std::string> display_name(std::string_view s)
{
	std::string name;
	for (std::size_t i = 0; i < s.size();) {
		if (s[i] == ' ' || s[i] == '\t') {
			i++;
			continue;
		}
		std::string word;
		if (s[i] == '"') {
			for (i++;; i++) {
				if (i >= s.size()) return std::nullopt;
				if (s[i] == '"') break;
				if (s[i] == '\\' && ++i >= s.size()) return std::nullopt;
				word += s[i];
			}
			i++;
		} else {
			auto end = s.find_first_of(" \t\"", i);
			if (end == std::string_view::npos) end = s.size();
			word = s.substr(i, end - i);
			if (word.find_first_of("<>()[]:;@\\,") != std::string::npos) return std::nullopt;
			i = end;
		}
		name += (name.empty() ? "" : " ") + word;
	}
	for (unsigned char c : name)
		if (c < 0x20 || c == 0x7f) return std::nullopt;
	if (!utf8(name)) return std::nullopt;
	return name;
}

// An address literal: "[192.0.2.1]", "[IPv6:2001:db8::1]".
bool literal(std::string_view s)
{
	if (s.size() < 3 || s.front() != '[' || s.back() != ']') return false;
	for (unsigned char c : s.substr(1, s.size() - 2))
		if (c <= 0x20 || c >= 0x7f || c == '[' || c == ']' || c == '\\') return false;
	return true;
}

bool valid(std::string_view address)
{
	auto at = address.rfind('@');
	if (at == std::string_view::npos || address.size() > 254 || !utf8(address)) return false;
	std::string_view local = address.substr(0, at), domain = address.substr(at + 1);
	constexpr std::string_view signs = "!#$%&'*+-/=?^_`{|}~";
	return (dotted(local, signs) || quoted_local(local)) && (dotted(domain, signs) || literal(domain));
}

// The text without its comments ("(...)", nested or not) outside a quoted string; nullopt when one is not closed.
std::optional<std::string> without_comments(std::string_view s)
{
	std::string out;
	int depth = 0;
	bool quoted = false;
	for (std::size_t i = 0; i < s.size(); i++) {
		char c = s[i];
		if (c == '\\' && i + 1 < s.size() && (quoted || depth)) {
			if (!depth) out += c, out += s[i + 1];
			i++;
		} else if (quoted) {
			out += c;
			if (c == '"') quoted = false;
		} else if (c == '(') {
			depth++;
		} else if (c == ')') {
			if (--depth < 0) return std::nullopt;
		} else if (!depth) {
			out += c;
			if (c == '"') quoted = true;
		}
	}
	if (depth || quoted) return std::nullopt;
	return out;
}

} // namespace

std::optional<Address> parse(std::string_view text)
{
	auto bare = without_comments(text);
	if (!bare) return std::nullopt;
	std::string s = gostd::trim_space(*bare);
	// A group with one member: "name: member;".
	if (!s.empty() && s.back() == ';' && s.front() != '"' && s.find('<') > s.find(':')) {
		s = gostd::trim_space(std::string_view(s).substr(s.find(':') + 1, s.size() - s.find(':') - 2));
		if (s.find(',') != std::string::npos && s.find('<') == std::string::npos && s.find('"') == std::string::npos)
			return std::nullopt;
	}
	Address a;
	if (s.empty() || s.back() != '>') {
		a.address = s;
	} else {
		auto open = s.rfind('<');
		if (open == std::string::npos) return std::nullopt;
		a.address = s.substr(open + 1, s.size() - open - 2);
		auto name = display_name(std::string_view(s).substr(0, open));
		if (!name) return std::nullopt;
		a.name = *name;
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
	// A name that was entered as RFC 2047 words stays as it is: in quotes a reader would show it undecoded.
	if (name.starts_with("=?") && name.ends_with("?=") && name.find_first_of("\"\\<>(),;:@[]") == std::string::npos)
		return name + " " + s;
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
