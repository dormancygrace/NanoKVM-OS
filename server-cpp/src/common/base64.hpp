#pragma once

// Standard base64 with padding, as Go's base64.StdEncoding: decoding skips \r and \n and refuses anything else that
// is not of the alphabet, a missing or misplaced '=', and data after the padding.
//
// Written for the large values that still travel as base64 (a screenshot in an MCP answer, a picture in a webhook):
// the output is sized once, two characters come from one table entry, eight characters are stored as one aligned
// word, and decoding reads the text as it is, without a cleaned copy. append() encodes straight into a string that
// is being built: on the device the memory for a result costs more than the encoding, so the result is best
// written where it is needed.

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>

namespace nkos::base64 {

// (eight characters are put together as one word, the first in its lowest byte)
static_assert(std::endian::native == std::endian::little);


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

// Eight characters for six bytes, the first character in the lowest byte.
inline std::uint64_t eight(const unsigned char *in)
{
	std::uint64_t v = (static_cast<std::uint64_t>(in[0]) << 40) | (static_cast<std::uint64_t>(in[1]) << 32) | (static_cast<std::uint64_t>(in[2]) << 24) |
	                  (static_cast<std::uint64_t>(in[3]) << 16) | (static_cast<std::uint64_t>(in[4]) << 8) | in[5];
	return pairs[v >> 36] | (static_cast<std::uint64_t>(pairs[(v >> 24) & 4095]) << 16) | (static_cast<std::uint64_t>(pairs[(v >> 12) & 4095]) << 32) |
	       (static_cast<std::uint64_t>(pairs[v & 4095]) << 48);
}

// Stores eight characters at out, which is word-aligned, and returns where the next ones go. The output is a
// string's storage: an array of char, not of words, so it is written as bytes. A copy of this fixed size to an
// address known to be aligned is one word store in the compiled code (sd on the C906), which is the point of
// aligning it.
inline char *store(char *out, std::uint64_t w)
{
	std::memcpy(__builtin_assume_aligned(out, alignof(std::uint64_t)), &w, sizeof w);
	return out + sizeof w;
}
} // namespace detail

inline std::size_t encoded_size(std::size_t n) { return (n + 2) / 3 * 4; }

// Writes the encoding of data at out (encoded_size(data.size()) characters). The characters are made eight at a
// time and stored as whole aligned words wherever out points: storing them a byte or two at a time is what this
// costs on a processor without fast unaligned stores.
inline void encode_to(char *out, std::string_view data)
{
	const auto *in = reinterpret_cast<const unsigned char *>(data.data());
	std::size_t n = data.size(), i = 0;
	// The bytes to the next word boundary: characters are held back by that many, so that every store is aligned.
	std::size_t lead = static_cast<std::size_t>(-reinterpret_cast<std::uintptr_t>(out)) & 7;
	if (n >= 12) {
		std::uint64_t w = detail::eight(in);
		i = 6;
		std::memcpy(out, &w, lead);  // (at most seven bytes, once)
		out += lead;  // word-aligned from here to the end of the block below
		if (lead == 0) {
			out = detail::store(out, w);
			for (; i + 6 <= n; i += 6) out = detail::store(out, detail::eight(in + i));
		} else {
			unsigned keep = static_cast<unsigned>(8 * lead), rest = 64 - keep;
			std::uint64_t held = w >> keep;  // 8 - lead characters not yet stored
			for (; i + 6 <= n; i += 6) {
				w = detail::eight(in + i);
				out = detail::store(out, held | (w << rest));
				held = w >> keep;
			}
			std::memcpy(out, &held, 8 - lead);
			out += 8 - lead;
		}
	}
	for (; i + 3 <= n; i += 3, out += 4) {
		unsigned v = (in[i] << 16) | (in[i + 1] << 8) | in[i + 2];
		out[0] = detail::alphabet[v >> 18];
		out[1] = detail::alphabet[(v >> 12) & 63];
		out[2] = detail::alphabet[(v >> 6) & 63];
		out[3] = detail::alphabet[v & 63];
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
