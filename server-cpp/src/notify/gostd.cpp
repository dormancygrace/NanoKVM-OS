#include "notify/gostd.hpp"

#include "common/base64.hpp"
#include "common/tz.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <curl/curl.h>
#include <cstdio>
#include <ctime>
#include <format>
#include <memory>
#include <sys/random.h>

namespace nkos::notify::gostd {

namespace {

struct LowerRange {
	char32_t lo, hi;
	int step, delta;
};
#include "notify/unicode_tables.inc"

char32_t to_lower_rune(char32_t r)
{
	if (r < 0x80) return r >= 'A' && r <= 'Z' ? r + 32 : r;
	auto it = std::upper_bound(std::begin(lower_ranges), std::end(lower_ranges), r,
	                           [](char32_t v, const LowerRange &x) { return v < x.lo; });
	if (it == std::begin(lower_ranges)) return r;
	--it;
	int step = it->step ? it->step : 1;
	if (r > it->hi || (r - it->lo) % step) return r;
	return static_cast<char32_t>(static_cast<int>(r) + it->delta);
}

constexpr char lowerhex[] = "0123456789abcdef";
constexpr char upperhex[] = "0123456789ABCDEF";

} // namespace

std::string to_lower(std::string_view s)
{
	std::string out;
	for (std::size_t i = 0; i < s.size();) {
		auto [r, n] = decode_rune(s, i);
		if (r == 0xFFFD && n == 1 && static_cast<unsigned char>(s[i]) >= 0x80) {
			// strings.ToLower writes an invalid byte as U+FFFD.
			append_rune(out, 0xFFFD);
		} else {
			append_rune(out, to_lower_rune(r));
		}
		i += n;
	}
	return out;
}

bool contains_any(std::string_view s, std::string_view chars)
{
	for (std::size_t i = 0; i < s.size();) {
		auto [r, n] = decode_rune(s, i);
		for (std::size_t j = 0; j < chars.size();) {
			auto [c, m] = decode_rune(chars, j);
			if (c == r) return true;
			j += m;
		}
		i += n;
	}
	return false;
}

std::string replace(std::string_view s, const std::vector<std::pair<std::string_view, std::string_view>> &pairs)
{
	std::string out;
	for (std::size_t i = 0; i < s.size();) {
		bool matched = false;
		for (const auto &[from, to] : pairs) {
			if (s.substr(i, from.size()) == from) {
				out += to;
				i += from.size();
				matched = true;
				break;
			}
		}
		if (!matched) out += s[i++];
	}
	return out;
}

// ---- Notification URLs and form encoding ----

namespace url {

namespace {

bool ishex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

unsigned char unhex(char c)
{
	if (c >= '0' && c <= '9') return static_cast<unsigned char>(c - '0');
	if (c >= 'a' && c <= 'f') return static_cast<unsigned char>(c - 'a' + 10);
	return static_cast<unsigned char>(c - 'A' + 10);
}

std::optional<std::string> unescape(std::string_view s, bool form)
{
	std::string out;
	out.reserve(s.size());
	for (std::size_t i = 0; i < s.size(); i++) {
		char c = s[i];
		if (c == '%') {
			if (i + 2 >= s.size() || !ishex(s[i + 1]) || !ishex(s[i + 2])) return std::nullopt;
			out += static_cast<char>(unhex(s[i + 1]) << 4 | unhex(s[i + 2]));
			i += 2;
		} else {
			out += form && c == '+' ? ' ' : c;
		}
	}
	return out;
}

bool unreserved(unsigned char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
	       std::string_view("-_.~").find(c) != std::string_view::npos;
}

enum class Escape { path, segment, query };

std::string escape(std::string_view s, Escape mode)
{
	std::string_view reserved = mode == Escape::path ? "$&+,/:;=:@" : "$&+:=@";
	std::string out;
	for (unsigned char c : s) {
		if (mode == Escape::query && c == ' ') {
			out += '+';
		} else if (unreserved(c) || (mode != Escape::query && reserved.find(c) != std::string_view::npos)) {
			out += static_cast<char>(c);
		} else {
			out += '%';
			out += upperhex[c >> 4];
			out += upperhex[c & 15];
		}
	}
	return out;
}

bool valid_escaped_path(std::string_view raw)
{
	// Percent triplets have already been checked by unescape. Retain existing
	// escapes and reserved characters when all other bytes are valid in a path.
	return std::all_of(raw.begin(), raw.end(), [](unsigned char c) {
		return unreserved(c) || std::string_view("!$&'()*+,/:;=:@[]%").find(c) != std::string_view::npos;
	});
}

std::optional<std::string> part(CURLU *url, CURLUPart name, unsigned flags = 0)
{
	char *value = nullptr;
	if (curl_url_get(url, name, &value, flags) != CURLUE_OK) return std::nullopt;
	std::unique_ptr<char, decltype(&curl_free)> owned(value, curl_free);
	return std::string(value);
}

} // namespace

std::string query_escape(std::string_view s) { return escape(s, Escape::query); }
std::string path_escape(std::string_view s) { return escape(s, Escape::segment); }

std::string URL::request_uri() const
{
	std::string uri = escaped_path.empty() ? "/" : escaped_path;
	if (has_query) uri += "?" + raw_query;
	return uri;
}

std::optional<URL> parse(std::string_view raw)
{
	auto authority = raw.find("://");
	if (authority == std::string_view::npos) return std::nullopt;
	auto host_start = raw.substr(authority + 3);
	if (host_start.empty() || host_start.find_first_of("/?#") == 0) return std::nullopt;
	if (std::any_of(raw.begin(), raw.end(), [](unsigned char c) { return c < ' ' || c == 0x7f; })) return std::nullopt;

	std::unique_ptr<CURLU, decltype(&curl_url_cleanup)> url(curl_url(), curl_url_cleanup);
	if (!url || curl_url_set(url.get(), CURLUPART_URL, std::string(raw).c_str(), CURLU_PATH_AS_IS | CURLU_ALLOW_SPACE) != CURLUE_OK)
		return std::nullopt;
	auto scheme = part(url.get(), CURLUPART_SCHEME);
	auto host = part(url.get(), CURLUPART_HOST);
	if (!scheme || (*scheme != "http" && *scheme != "https") || !host || host->empty()) return std::nullopt;
	auto suffix = host_start.find_first_of("/?#");
	std::string escaped_path;
	if (suffix != std::string_view::npos && host_start[suffix] == '/') escaped_path = part(url.get(), CURLUPART_PATH).value_or("");
	auto path = unescape(escaped_path, false);
	auto fragment = part(url.get(), CURLUPART_FRAGMENT);
	if (!path || (fragment && !unescape(*fragment, false))) return std::nullopt;
	if (!valid_escaped_path(escaped_path)) escaped_path = escape(*path, Escape::path);
	auto query = part(url.get(), CURLUPART_QUERY, CURLU_GET_EMPTY);
	return URL{std::move(*path), std::move(escaped_path), query.value_or(""), query.has_value()};
}

Values parse_query(std::string_view query)
{
	Values m;
	if (std::count(query.begin(), query.end(), '&') + 1 > 10000) return m;
	while (!query.empty()) {
		std::string_view key = query;
		if (auto amp = query.find('&'); amp != std::string_view::npos) {
			key = query.substr(0, amp);
			query = query.substr(amp + 1);
		} else {
			query = {};
		}
		if (key.find(';') != std::string_view::npos || key.empty()) continue;
		std::string_view value;
		if (auto eq = key.find('='); eq != std::string_view::npos) {
			value = key.substr(eq + 1);
			key = key.substr(0, eq);
		}
		auto k = unescape(key, true);
		if (!k) continue;
		auto v = unescape(value, true);
		if (!v) continue;
		m[*k].push_back(*v);
	}
	return m;
}

std::string encode(const Values &values)
{
	std::string out;
	for (const auto &[k, vs] : values) {
		std::string key = query_escape(k);
		for (const auto &v : vs) {
			if (!out.empty()) out += '&';
			out += key + "=" + query_escape(v);
		}
	}
	return out;
}

} // namespace url

// ---- mime ----

namespace mime {

namespace {

constexpr std::size_t max_content_len = 75 - 10 - 2;  // maxEncodedWordLen - len("=?UTF-8?q?") - len("?=")

bool needs_encoding(std::string_view s)
{
	for (std::size_t i = 0; i < s.size();) {
		auto [r, n] = decode_rune(s, i);
		if ((r < ' ' || r > '~') && r != '\t') return true;
		i += n;
	}
	return false;
}

bool hexdigit(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

int hexval(char c) { return c <= '9' ? c - '0' : c <= 'F' ? c - 'A' + 10 : c - 'a' + 10; }

bool is_utf8(std::string_view charset)
{
	if (charset.size() != 5) return false;
	std::string l;
	for (char c : charset) l += static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
	return l == "utf-8";
}

void write_q(std::string &buf, std::string_view s)
{
	for (unsigned char b : s) {
		if (b == ' ') buf += '_';
		else if (b >= '!' && b <= '~' && b != '=' && b != '?' && b != '_') buf += static_cast<char>(b);
		else {
			buf += '=';
			buf += upperhex[b >> 4];
			buf += upperhex[b & 15];
		}
	}
}

} // namespace

std::string q_encode(std::string_view charset, std::string_view s)
{
	if (!needs_encoding(s)) return std::string(s);
	std::string open = "=?" + std::string(charset) + "?q?";
	std::string buf = open;
	if (!is_utf8(charset)) {
		write_q(buf, s);
		return buf + "?=";
	}
	std::size_t current = 0;
	for (std::size_t i = 0; i < s.size();) {
		unsigned char b = static_cast<unsigned char>(s[i]);
		std::size_t rune_len, enc_len;
		if (b >= ' ' && b <= '~' && b != '=' && b != '?' && b != '_') {
			rune_len = enc_len = 1;
		} else {
			rune_len = decode_rune(s, i).second;
			enc_len = 3 * rune_len;
		}
		if (current + enc_len > max_content_len) {
			buf += "?= " + open;
			current = 0;
		}
		write_q(buf, s.substr(i, rune_len));
		current += enc_len;
		i += rune_len;
	}
	return buf + "?=";
}

std::string b_encode(std::string_view charset, std::string_view s)
{
	if (!needs_encoding(s)) return std::string(s);
	std::string open = "=?" + std::string(charset) + "?b?";
	std::string buf = open;
	std::size_t max_base64 = max_content_len / 4 * 3;  // base64.StdEncoding.DecodedLen(maxContentLen)
	if (!is_utf8(charset) || (s.size() + 2) / 3 * 4 <= max_content_len) return buf + base64::encode(s) + "?=";
	std::size_t current = 0, last = 0;
	for (std::size_t i = 0; i < s.size();) {
		std::size_t n = decode_rune(s, i).second;
		if (current + n <= max_base64) {
			current += n;
		} else {
			buf += base64::encode(s.substr(last, i - last));
			buf += "?= " + open;
			last = i;
			current = n;
		}
		i += n;
	}
	return buf + base64::encode(s.substr(last)) + "?=";
}

namespace {

// mime.WordDecoder.Decode with the net/mail decoder: utf-8, iso-8859-1 and us-ascii; other charsets fail with
// charset set.
std::optional<std::string> decode_word(std::string_view word, bool &charset_error)
{
	charset_error = false;
	if (word.size() < 8 || !word.starts_with("=?") || !word.ends_with("?=") ||
	    std::count(word.begin(), word.end(), '?') != 4)
		return std::nullopt;
	word = word.substr(2, word.size() - 4);
	auto q1 = word.find('?');
	std::string_view charset = word.substr(0, q1), text = word.substr(q1 + 1);
	if (charset.empty()) return std::nullopt;
	auto q2 = text.find('?');
	std::string_view encoding = text.substr(0, q2);
	text = q2 == std::string_view::npos ? std::string_view{} : text.substr(q2 + 1);
	if (encoding.size() != 1) return std::nullopt;
	std::string content;
	if (encoding[0] == 'B' || encoding[0] == 'b') {
		auto d = base64::decode(text);
		if (!d) return std::nullopt;
		content = *d;
	} else if (encoding[0] == 'Q' || encoding[0] == 'q') {
		for (std::size_t i = 0; i < text.size(); i++) {
			char c = text[i];
			if (c == '_') {
				content += ' ';
			} else if (c == '=') {
				if (i + 2 >= text.size() || !hexdigit(text[i + 1]) || !hexdigit(text[i + 2])) return std::nullopt;
				content += static_cast<char>(hexval(text[i + 1]) << 4 | hexval(text[i + 2]));
				i += 2;
			} else if ((c <= '~' && c >= ' ') || c == '\n' || c == '\r' || c == '\t') {
				content += c;
			} else {
				return std::nullopt;
			}
		}
	} else {
		return std::nullopt;
	}
	std::string lower;
	for (char c : charset) lower += static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
	if (lower == "utf-8") return content;
	std::string out;
	if (lower == "iso-8859-1") {
		for (unsigned char c : content) append_rune(out, c);
		return out;
	}
	if (lower == "us-ascii") {
		for (unsigned char c : content) {
			if (c >= 0x80) append_rune(out, 0xFFFD);
			else out += static_cast<char>(c);
		}
		return out;
	}
	charset_error = true;
	return std::nullopt;
}

} // namespace

} // namespace mime

// ---- net/mail ----

namespace mail {

namespace {

bool is_multibyte(char32_t r) { return r >= 0x80; }
bool is_vchar(char32_t r) { return (r >= '!' && r <= '~') || is_multibyte(r); }
bool is_wsp(char32_t r) { return r == ' ' || r == '\t'; }
bool is_atext(char32_t r, bool dot)
{
	switch (r) {
	case '.': return dot;
	case '(': case ')': case '<': case '>': case '[': case ']': case ':': case ';': case '@': case '\\': case ',':
	case '"':
		return false;
	}
	return is_vchar(r);
}
bool is_qtext(char32_t r) { return r != '\\' && r != '"' && is_vchar(r); }
bool is_dtext(char32_t r) { return r != '[' && r != ']' && r != '\\' && is_vchar(r); }

std::string quote_string(std::string_view s)
{
	std::string b = "\"";
	for (std::size_t i = 0; i < s.size();) {
		auto [r, n] = decode_rune(s, i);
		i += n;
		if (is_qtext(r) || is_wsp(r)) {
			append_rune(b, r);
		} else if (is_vchar(r)) {
			b += '\\';
			append_rune(b, r);
		}
	}
	return b + "\"";
}

bool parse_ip(const std::string &s, bool &v4)
{
	unsigned char buf[16];
	if (inet_pton(AF_INET, s.c_str(), buf) == 1) {
		v4 = true;
		return true;
	}
	if (s.find('%') == std::string::npos && inet_pton(AF_INET6, s.c_str(), buf) == 1) {
		static const unsigned char mapped[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff};
		v4 = std::equal(mapped, mapped + 12, buf);
		return true;
	}
	return false;
}

struct Parser {
	std::string_view s;
	bool error = false;

	bool empty() const { return s.empty(); }
	char peek() const { return s[0]; }
	bool consume(char c)
	{
		if (empty() || peek() != c) return false;
		s.remove_prefix(1);
		return true;
	}
	void skip_space()
	{
		while (!s.empty() && (s[0] == ' ' || s[0] == '\t')) s.remove_prefix(1);
	}
	std::optional<std::string> consume_comment()
	{
		int depth = 1;
		std::string comment;
		while (!empty() && depth != 0) {
			if (peek() == '\\' && s.size() > 1) s.remove_prefix(1);
			else if (peek() == '(') depth++;
			else if (peek() == ')') depth--;
			if (depth > 0) comment += s[0];
			s.remove_prefix(1);
		}
		if (depth != 0) return std::nullopt;
		return comment;
	}
	bool skip_cfws()
	{
		skip_space();
		while (consume('(')) {
			if (!consume_comment()) return false;
			skip_space();
		}
		return true;
	}
	std::optional<std::string> consume_quoted_string()
	{
		std::size_t i = 1;
		std::string out;
		bool escaped = false;
		for (;;) {
			if (i >= s.size()) return std::nullopt;
			auto [r, n] = decode_rune(s, i);
			if (n == 1 && r == 0xFFFD) return std::nullopt;
			if (escaped) {
				if (!is_vchar(r) && !is_wsp(r)) return std::nullopt;
				append_rune(out, r);
				escaped = false;
			} else if (is_qtext(r) || is_wsp(r)) {
				append_rune(out, r);
			} else if (r == '"') {
				break;
			} else if (r == '\\') {
				escaped = true;
			} else {
				return std::nullopt;
			}
			i += n;
		}
		s.remove_prefix(i + 1);
		return out;
	}
	std::optional<std::string> consume_atom(bool dot, bool permissive)
	{
		std::size_t i = 0;
		for (;;) {
			if (i >= s.size()) break;
			auto [r, n] = decode_rune(s, i);
			if (n == 1 && r == 0xFFFD) return std::nullopt;
			if (!is_atext(r, dot)) break;
			i += n;
		}
		if (i == 0) return std::nullopt;
		std::string atom(s.substr(0, i));
		s.remove_prefix(i);
		if (!permissive && (atom.starts_with(".") || atom.find("..") != std::string::npos || atom.ends_with(".")))
			return std::nullopt;
		return atom;
	}
	std::optional<std::string> consume_domain_literal()
	{
		if (!consume('[')) return std::nullopt;
		std::string_view dtext = s;
		std::size_t len = 0;
		for (;;) {
			if (empty()) return std::nullopt;
			if (peek() == ']') break;
			auto [r, n] = decode_rune(s, 0);
			if (n == 1 && r == 0xFFFD) return std::nullopt;
			if (!is_dtext(r)) return std::nullopt;
			len += n;
			s.remove_prefix(n);
		}
		std::string text(dtext.substr(0, len));
		if (!consume(']')) return std::nullopt;
		bool v4 = false;
		if (text.starts_with("IPv6:")) {
			if (!parse_ip(text.substr(5), v4)) return std::nullopt;
		} else if (!parse_ip(text, v4) || !v4) {
			return std::nullopt;
		}
		return "[" + text + "]";
	}
	// consumeAddrSpec; restores the input when it fails.
	std::optional<std::string> consume_addr_spec()
	{
		std::string_view orig = s;
		auto fail = [&] {
			s = orig;
			return std::nullopt;
		};
		skip_space();
		if (empty()) return fail();
		std::optional<std::string> local;
		if (peek() == '"') {
			local = consume_quoted_string();
			if (local && local->empty()) local.reset();
		} else {
			local = consume_atom(true, false);
		}
		if (!local || !consume('@')) return fail();
		skip_space();
		if (empty()) return fail();
		auto domain = peek() == '[' ? consume_domain_literal() : consume_atom(true, false);
		if (!domain) return fail();
		return *local + "@" + *domain;
	}
	// decodeRFC2047Word: the word, whether it was encoded; error on an unknown charset.
	std::string decode_rfc2047(const std::string &word, bool &encoded, bool &failed)
	{
		bool charset_error = false;
		auto d = mime::decode_word(word, charset_error);
		failed = false;
		if (d) {
			encoded = true;
			return *d;
		}
		if (charset_error) {
			encoded = true;
			failed = true;
			return word;
		}
		encoded = false;
		return word;
	}
	std::optional<std::string> consume_phrase()
	{
		std::vector<std::string> words;
		std::string sb;
		bool failed = false;
		for (;;) {
			if (!words.empty() && !skip_cfws()) return std::nullopt;
			skip_space();
			if (empty()) break;
			bool encoded = false;
			std::optional<std::string> word;
			if (peek() == '"') {
				word = consume_quoted_string();
			} else {
				word = consume_atom(true, true);
				if (word) {
					bool bad = false;
					word = decode_rfc2047(*word, encoded, bad);
					if (bad) word.reset();
				}
			}
			if (!word) {
				failed = true;
				break;
			}
			if (encoded) {
				sb += *word;
			} else if (!sb.empty()) {
				words.push_back(sb);
				sb.clear();
				words.push_back(*word);
			} else {
				words.push_back(*word);
			}
		}
		if (!sb.empty()) words.push_back(sb);
		if (failed && words.empty()) return std::nullopt;
		std::string phrase;
		for (std::size_t i = 0; i < words.size(); i++) phrase += (i ? " " : "") + words[i];
		return phrase;
	}
	std::optional<std::string> consume_display_name_comment()
	{
		if (!consume('(')) return std::nullopt;
		auto comment = consume_comment();
		if (!comment) return std::nullopt;
		std::vector<std::string> words;
		std::string cur;
		for (char c : *comment) {
			if (c == ' ' || c == '\t') {
				if (!cur.empty()) words.push_back(cur), cur.clear();
			} else {
				cur += c;
			}
		}
		if (!cur.empty()) words.push_back(cur);
		std::string out;
		for (std::size_t i = 0; i < words.size(); i++) {
			bool encoded = false, bad = false;
			std::string d = decode_rfc2047(words[i], encoded, bad);
			if (bad) return std::nullopt;
			out += (i ? " " : "") + (encoded ? d : words[i]);
		}
		return out;
	}
	// parseAddress: the addresses (a group may hold several or none); nullopt on an error.
	std::optional<std::vector<Address>> parse_address(bool handle_group)
	{
		skip_space();
		if (empty()) return std::nullopt;
		if (auto spec = consume_addr_spec()) {
			std::string display;
			skip_space();
			if (!empty() && peek() == '(') {
				auto d = consume_display_name_comment();
				if (!d) return std::nullopt;
				display = *d;
			}
			return std::vector<Address>{{display, *spec}};
		}
		std::string display;
		if (peek() != '<') {
			auto d = consume_phrase();
			if (!d) return std::nullopt;
			display = *d;
		}
		skip_space();
		if (handle_group && consume(':')) return consume_group_list();
		if (!consume('<')) return std::nullopt;
		auto spec = consume_addr_spec();
		if (!spec || !consume('>')) return std::nullopt;
		return std::vector<Address>{{display, *spec}};
	}
	std::optional<std::vector<Address>> consume_group_list()
	{
		std::vector<Address> group;
		skip_space();
		if (consume(';')) {
			if (!skip_cfws()) return std::nullopt;
			return group;
		}
		for (;;) {
			skip_space();
			auto addrs = parse_address(false);
			if (!addrs) return std::nullopt;
			group.insert(group.end(), addrs->begin(), addrs->end());
			if (!skip_cfws()) return std::nullopt;
			if (consume(';')) {
				if (!skip_cfws()) return std::nullopt;
				break;
			}
			if (!consume(',')) return std::nullopt;
		}
		return group;
	}
};

} // namespace

std::optional<Address> parse_address(std::string_view text)
{
	Parser p{text};
	auto addrs = p.parse_address(true);
	if (!addrs || !p.skip_cfws() || !p.empty() || addrs->size() != 1) return std::nullopt;
	return (*addrs)[0];
}

std::string Address::string() const
{
	auto at = address.rfind('@');
	std::string local = at == std::string::npos ? address : address.substr(0, at);
	std::string domain = at == std::string::npos ? "" : address.substr(at + 1);
	bool quote_local = false;
	for (std::size_t i = 0; i < local.size();) {
		auto [r, n] = decode_rune(local, i);
		if (!is_atext(r, false)) {
			if (!(r == '.' && i > 0 && local[i - 1] != '.' && i < local.size() - 1)) {
				quote_local = true;
				break;
			}
		}
		i += n;
	}
	if (quote_local) local = quote_string(local);
	std::string s = "<" + local + "@" + domain + ">";
	if (name.empty()) return s;
	bool printable = true;
	for (std::size_t i = 0; i < name.size();) {
		auto [r, n] = decode_rune(name, i);
		if ((!is_vchar(r) && !is_wsp(r)) || is_multibyte(r)) {
			printable = false;
			break;
		}
		i += n;
	}
	if (printable) return quote_string(name) + " " + s;
	if (contains_any(name, "\"#$%&'(),.:;<>@[]^`{|}~")) return mime::b_encode("utf-8", name) + " " + s;
	return mime::q_encode("utf-8", name) + " " + s;
}

} // namespace mail

// ---- mime/multipart ----

Multipart::Multipart(std::string boundary) : boundary_(std::move(boundary))
{
	if (boundary_.empty()) boundary_ = random_hex(30);
}

std::string Multipart::form_data_content_type() const
{
	std::string b = boundary_;
	if (b.find_first_of("()<>@,;:\\\"/[]?= ") != std::string::npos) b = "\"" + b + "\"";
	return "multipart/form-data; boundary=" + b;
}

void Multipart::part(std::vector<std::pair<std::string, std::string>> header, std::string_view content)
{
	body_ += first_ ? "--" + boundary_ + "\r\n" : "\r\n--" + boundary_ + "\r\n";
	first_ = false;
	std::stable_sort(header.begin(), header.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	for (const auto &[k, v] : header) body_ += k + ": " + v + "\r\n";
	body_ += "\r\n";
	body_ += content;
}

namespace {
std::string escape_quotes(std::string_view s)
{
	return replace(s, {{"\\", "\\\\"}, {"\"", "\\\""}, {"\r", "%0D"}, {"\n", "%0A"}});
}
} // namespace

void Multipart::field(std::string_view name, std::string_view value)
{
	part({{"Content-Disposition", "form-data; name=\"" + escape_quotes(name) + "\""}}, value);
}

void Multipart::file(std::string_view field, std::string_view filename, std::string_view data)
{
	part({{"Content-Disposition", "form-data; name=\"" + escape_quotes(field) + "\"; filename=\"" + escape_quotes(filename) + "\""},
	      {"Content-Type", "application/octet-stream"}},
	     data);
}

std::string Multipart::close()
{
	body_ += "\r\n--" + boundary_ + "--\r\n";
	return std::move(body_);
}

// ---- time ----

namespace {
std::tm broken(Clock::time_point t, bool utc)
{
	std::time_t secs = Clock::to_time_t(t);
	// to_time_t truncates toward zero; Go's layouts take the second the instant is in.
	if (t < Clock::from_time_t(secs)) secs--;
	std::tm tm{};
	if (utc) gmtime_r(&secs, &tm);
	else localtime_r(&secs, &tm);
	return tm;
}

std::string zone_offset(const std::tm &tm, bool colon)
{
	long off = tm.tm_gmtoff;
	int a = static_cast<int>((off < 0 ? -off : off) / 60);
	char sign = off < 0 ? '-' : '+';
	return colon ? std::format("{}{:02}:{:02}", sign, a / 60, a % 60) : std::format("{}{:02}{:02}", sign, a / 60, a % 60);
}
} // namespace

std::string format_datetime_zone(Clock::time_point t)
{
	const auto zone = tz::hold();
	std::tm tm = broken(t, false);
	char buf[64];
	std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S ", &tm);
	std::string out = buf;
	// Go writes the zone's abbreviation; a zone without one (abbreviation empty) as -0700.
	if (tm.tm_zone && *tm.tm_zone) out += tm.tm_zone;
	else out += zone_offset(tm, false);
	return out;
}

std::string format_rfc3339(Clock::time_point t, bool utc)
{
	std::tm tm = broken(t, utc);
	char buf[32];
	std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%S", &tm);
	return buf + (tm.tm_gmtoff == 0 ? std::string("Z") : zone_offset(tm, true));
}

std::string format_rfc1123z(Clock::time_point t)
{
	static const char *days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
	static const char *months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	std::tm tm = broken(t, false);
	char buf[64];
	std::snprintf(buf, sizeof buf, "%s, %02d %s %04d %02d:%02d:%02d ", days[tm.tm_wday], tm.tm_mday, months[tm.tm_mon],
	              tm.tm_year + 1900, tm.tm_hour, tm.tm_min, tm.tm_sec);
	return buf + zone_offset(tm, false);
}

std::string format_clock(Clock::time_point t)
{
	std::tm tm = broken(t, false);
	char buf[8];
	std::snprintf(buf, sizeof buf, "%02d:%02d", tm.tm_hour, tm.tm_min);
	return buf;
}

// ---- random and base64url ----

std::string random_hex(std::size_t n)
{
	std::string bytes(n, '\0');
	for (std::size_t got = 0; got < n;) {
		ssize_t r = getrandom(bytes.data() + got, n - got, 0);
		if (r > 0) got += static_cast<std::size_t>(r);
	}
	std::string out;
	for (unsigned char c : bytes) {
		out += lowerhex[c >> 4];
		out += lowerhex[c & 15];
	}
	return out;
}

std::string base64url_raw(std::string_view data)
{
	std::string s = base64::encode(data);
	while (!s.empty() && s.back() == '=') s.pop_back();
	for (char &c : s) {
		if (c == '+') c = '-';
		else if (c == '/') c = '_';
	}
	return s;
}

std::optional<std::string> base64url_raw_decode(std::string_view text)
{
	std::string s;
	for (char c : text) {
		if (c == '+' || c == '/' || c == '=' || c == '\r' || c == '\n') return std::nullopt;
		s += c == '-' ? '+' : c == '_' ? '/' : c;
	}
	if (s.size() % 4 == 1) return std::nullopt;
	while (s.size() % 4) s += '=';
	return base64::decode(s);
}

std::string random_base64url(std::size_t n)
{
	std::string bytes(n, '\0');
	for (std::size_t got = 0; got < n;) {
		ssize_t r = getrandom(bytes.data() + got, n - got, 0);
		if (r > 0) got += static_cast<std::size_t>(r);
	}
	return base64url_raw(bytes);
}

} // namespace nkos::notify::gostd
