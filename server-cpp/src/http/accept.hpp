#pragma once

// Which form of an answer a request takes: the Accept header's media ranges and their quality values (RFC 9110,
// 12.5.1). For a route that has a second form beside its JSON one.

#include <string_view>

namespace nkos::http {

// The quality, in thousandths, that an Accept header gives a media type such as "image/jpeg": that of the most
// specific range that matches it (the type itself, then its type/*, then */*). 0 when no range matches it or the
// one that does refuses it (q=0). A request without the header takes everything (1000). Names are compared
// without regard to case, and a q that cannot be read counts as none. `type` is a plain media type, as the routes
// here answer with: a range that carries parameters of its own (image/jpeg;profile=x) asks for that variant only
// and does not match it. What follows q in a range (an extension) is ignored.
constexpr int accept_quality(std::string_view header, std::string_view type)
{
	constexpr auto trim = [](std::string_view s) {
		while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
		while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
		return s;
	};
	constexpr auto same = [](std::string_view a, std::string_view b) {
		if (a.size() != b.size()) return false;
		for (std::size_t i = 0; i < a.size(); i++) {
			char x = a[i], y = b[i];
			if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
			if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
			if (x != y) return false;
		}
		return true;
	};
	// Commas and semicolons inside a quoted parameter value belong to that value.
	constexpr auto separator = [](std::string_view s, char delimiter) {
		bool quoted = false;
		for (std::size_t i = 0; i < s.size(); ++i) {
			if (quoted && s[i] == '\\' && i + 1 < s.size()) ++i;
			else if (s[i] == '"') quoted = !quoted;
			else if (!quoted && s[i] == delimiter) return i;
		}
		return std::string_view::npos;
	};
	// "1", "0", "0.5", "0.125": at most three decimals.
	constexpr auto quality = [](std::string_view q) {
		if (q.empty() || (q[0] != '0' && q[0] != '1')) return 1000;
		if (q[0] == '1') return 1000;
		int value = 0, scale = 100;
		for (std::size_t i = 2; q.size() > 1 && q[1] == '.' && i < q.size() && i < 5 && q[i] >= '0' && q[i] <= '9'; i++, scale /= 10)
			value += (q[i] - '0') * scale;
		return value;
	};
	if (trim(header).empty()) return 1000;
	std::string_view major = type.substr(0, type.find('/'));
	int found = 0, specific = 0;  // how specific the range was that gave it: 3 the type, 2 type/*, 1 */*
	while (!header.empty()) {
		auto comma = separator(header, ',');
		std::string_view item = header.substr(0, comma);
		header = comma == std::string_view::npos ? std::string_view() : header.substr(comma + 1);
		auto semicolon = separator(item, ';');
		std::string_view range = trim(item.substr(0, semicolon));
		int q = 1000;
		bool variant = false, weighted = false;  // a media-type parameter before q; q was seen
		for (std::string_view rest = semicolon == std::string_view::npos ? std::string_view() : item.substr(semicolon + 1); !rest.empty();) {
			auto next = separator(rest, ';');
			std::string_view parameter = trim(rest.substr(0, next));
			rest = next == std::string_view::npos ? std::string_view() : rest.substr(next + 1);
			auto equals = parameter.find('=');
			if (equals != std::string_view::npos && same(trim(parameter.substr(0, equals)), "q")) {
				if (!weighted) q = quality(trim(parameter.substr(equals + 1)));
				weighted = true;
			} else if (!weighted && !parameter.empty()) {
				variant = true;
			}
		}
		if (variant) continue;
		int how = same(range, type) ? 3 : range.ends_with("/*") && same(range.substr(0, range.size() - 2), major) ? 2 : range == "*/*" || range == "*" ? 1 : 0;
		if (how > specific) {
			specific = how;
			found = q;
		}
	}
	return found;
}

// The request takes `type` rather than the route's JSON form: it gives the type a higher quality than JSON. A
// request that names no preference between the two (no header, */*, both alike) gets JSON, as before the second
// form existed; one that refuses the type (q=0) never gets it.
constexpr bool prefers_over_json(std::string_view header, std::string_view type)
{
	return accept_quality(header, type) > accept_quality(header, "application/json");
}

static_assert(accept_quality("", "image/jpeg") == 1000 && !prefers_over_json("", "image/jpeg") && !prefers_over_json("*/*", "image/jpeg"));
static_assert(prefers_over_json("image/jpeg", "image/jpeg") && prefers_over_json("image/jpeg, application/json;q=0.9", "image/jpeg"));
static_assert(!prefers_over_json("application/json, image/jpeg;q=0", "image/jpeg") && !prefers_over_json("application/json, image/jpeg", "image/jpeg"));
static_assert(accept_quality("image/*;q=0.8, IMAGE/JPEG ; Q=0.25, */*;q=0.1", "image/jpeg") == 250 && accept_quality("image/*;q=0.8, */*;q=0.1", "image/jpeg") == 800);
static_assert(!prefers_over_json("image/jpeg;profile=alternate, image/jpeg;q=0, application/json;q=0.8", "image/jpeg"));
static_assert(accept_quality("image/jpeg;profile=x", "image/jpeg") == 0 && accept_quality("image/jpeg;q=0.5;ext=1", "image/jpeg") == 500);
static_assert(!prefers_over_json(R"(text/plain;note="quote\", image/jpeg, a;b", image/jpeg;q=0, application/json;q=0.8)", "image/jpeg"));
static_assert(accept_quality("text/html, */*;q=0.125", "application/octet-stream") == 125 && accept_quality("text/html", "application/octet-stream") == 0);

} // namespace nkos::http
