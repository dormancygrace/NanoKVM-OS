#pragma once

// UTF-8 text as the server reads and writes it: runes decoded as utf8.DecodeRuneInString does (an invalid or
// incomplete sequence is U+FFFD of one byte), and white space as unicode.IsSpace sees it, so names, SSIDs, package
// lists and settings are trimmed and split the same way everywhere; and text quoted for messages as fmt's %q does.

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nkos::text {

// The rune at s[i] and its length (i < s.size()).
std::pair<char32_t, std::size_t> decode_rune(std::string_view s, std::size_t i);
// r in UTF-8; a surrogate or a value beyond U+10FFFF as U+FFFD.
void append_rune(std::string &out, char32_t r);
bool valid_utf8(std::string_view s);
std::size_t rune_count(std::string_view s);

// Unicode white space: ASCII \t \n \v \f \r and space, U+0085, U+00A0, U+1680, U+2000-U+200A, U+2028, U+2029,
// U+202F, U+205F and U+3000.
bool is_space(char32_t r);
// s without leading and trailing white space runes.
std::string trim_space(std::string_view s);
// The runs of s between white space runes.
std::vector<std::string> fields(std::string_view s);

// unicode.IsPrint: letters, marks, numbers, punctuation, symbols and the ASCII space (Unicode 17.0.0).
bool is_print(char32_t r);
// strconv.Quote (fmt's %q): s in double quotes, printable runes as they are, \" \\ \a \b \f \n \r \t \v, other
// runes as \xNN, \uNNNN or \UNNNNNNNN, and each byte of invalid UTF-8 as \xNN.
std::string quote(std::string_view s);
// strconv.QuoteRune: the same for one rune, in single quotes.
std::string quote_rune(char32_t r);

} // namespace nkos::text
