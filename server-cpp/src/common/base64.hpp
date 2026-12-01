#pragma once

// Standard base64 with padding, as Go's base64.StdEncoding: decoding skips \r and \n and refuses anything else that
// is not of the alphabet, a missing or misplaced '=', and data after the padding.
//
// Written for the large values that still travel as base64 (a screenshot in an MCP answer, a picture in a webhook):
// the output is sized once and written through a pointer, two characters come from one table entry, and decoding
// reads the text as it is, without a cleaned copy. append() encodes straight into a string that is being built.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>

namespace nkos::base64 {


namespace detail {
inline constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
// Two characters for 12 bits: one load and one 16-bit store per 12 bits instead of two of each.
inline constexpr auto pairs = [] {
	std::array<std::uint16_t, 4096> t{};
	for (unsigned v = 0; v < 4096; v++)
		t[v] = static_cast<std::uint16_t>(static_cast<unsigned char>(alphabet[v >> 6]) | (static_cast<unsigned char>(alphabet[v & 63]) << 8));
	return t;
}();
// A character's value; 64 for '=', 65 for \r and \n, 255 for what is not of the alphabet.
inline constexpr auto values = [] {
	std::array<std::uint8_t, 256> t{};
	for (auto &x : t) x = 255;
	for (unsigned i = 0; i < 64; i++) t[static_cast<unsigned char>(alphabet[i])] = static_cast<std::uint8_t>(i);
	t['='] = 64;
	t['\r'] = t['\n'] = 65;
	return t;
}();
} // namespace detail

inline std::size_t encoded_size(std::size_t n) { return (n + 2) / 3 * 4; }

// Writes the encoding of data at out (encoded_size(data.size()) characters).
inline void encode_to(char *out, std::string_view data)
{
	const auto *in = reinterpret_cast<const unsigned char *>(data.data());
	std::size_t n = data.size(), i = 0;
	for (; i + 3 <= n; i += 3, out += 4) {
		unsigned v = (in[i] << 16) | (in[i + 1] << 8) | in[i + 2];
		std::uint16_t a = detail::pairs[v >> 12], b = detail::pairs[v & 4095];
		std::memcpy(out, &a, 2);
		std::memcpy(out + 2, &b, 2);
	}
	if (std::size_t rest = n - i) {
		unsigned v = in[i] << 16;
		if (rest == 2) v |= in[i + 1] << 8;
		out[0] = detail::alphabet[v >> 18];
		out[1] = detail::alphabet[(v >> 12) & 63];
		out[2] = rest == 2 ? detail::alphabet[(v >> 6) & 63] : '=';
		out[3] = '=';
	}
}

// Appends the encoding of data to out: no string in between.
inline void append(std::string &out, std::string_view data)
{
	std::size_t at = out.size(), n = encoded_size(data.size());
	out.resize_and_overwrite(at + n, [&](char *p, std::size_t size) {
		encode_to(p + at, data);
		return size;
	});
}

inline std::string encode(std::string_view data)
{
	std::string out;
	append(out, data);
	return out;
}

inline std::optional<std::string> decode(std::string_view text)
{
	std::string out;
	bool ok = true;
	out.resize_and_overwrite(text.size() / 4 * 3 + 3, [&](char *p, std::size_t) -> std::size_t {
		const auto *in = reinterpret_cast<const unsigned char *>(text.data());
		const auto *end = in + text.size();
		char *o = p;
		// Whole groups of four characters of the alphabet: the usual case, without a branch per character.
		while (end - in >= 4) {
			unsigned a = detail::values[in[0]], b = detail::values[in[1]], c = detail::values[in[2]], d = detail::values[in[3]];
			if ((a | b | c | d) > 63) break;
			unsigned v = (a << 18) | (b << 12) | (c << 6) | d;
			o[0] = static_cast<char>(v >> 16);
			o[1] = static_cast<char>(v >> 8);
			o[2] = static_cast<char>(v);
			o += 3;
			in += 4;
		}
		// What is left: line ends, the padding, or something refused. Character by character.
		unsigned q[4];
		int have = 0, pad = 0;
		bool ended = false;
		for (; in < end; in++) {
			unsigned x = detail::values[*in];
			if (x == 65) continue;
			if (x == 255 || ended) return ok = false, 0;
			if (x == 64) {
				if (have < 2) return ok = false, 0;
				pad++;
			} else {
				if (pad) return ok = false, 0;
			}
			q[have++] = x == 64 ? 0 : x;
			if (have == 4) {
				unsigned v = (q[0] << 18) | (q[1] << 12) | (q[2] << 6) | q[3];
				*o++ = static_cast<char>(v >> 16);
				if (pad < 2) *o++ = static_cast<char>(v >> 8);
				if (pad < 1) *o++ = static_cast<char>(v);
				have = 0;
				if (pad) ended = true;
				pad = 0;
			}
		}
		if (have != 0) return ok = false, 0;
		return static_cast<std::size_t>(o - p);
	});
	if (!ok) return std::nullopt;
	return out;
}

} // namespace nkos::base64
