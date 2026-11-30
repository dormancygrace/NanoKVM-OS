#pragma once

// JSON text read into a struct by glaze. The struct's members carry the JSON names; a name the struct does not have
// is passed over, a member the text does not name keeps its value. A member that may arrive as null is a
// std::optional: null for any other member fails the read.

#include "common/json_depth.hpp"

#include <glaze/glaze.hpp>

#include <string_view>

namespace nkos::json {

struct ReadOptions : glz::opts {
	bool validate_skipped = false;
	bool validate_trailing_whitespace = true;
};

// The whole text is one value (space around it allowed). A value that is passed over is not checked.
template <class T> bool read(T &out, std::string_view text)
{
	return !glz::read<ReadOptions{{.error_on_unknown_keys = false}}>(out, text);
}

// As read, and what is passed over must be valid JSON too (nested at most 256 deep, which takes stack): for the
// output of a system tool, whose every part has to be what it seems.
template <class T> bool read_checked(T &out, std::string_view text)
{
	return !glz::read<ReadOptions{{.error_on_unknown_keys = false}, true}>(out, text);
}

// As read_checked for text from outside: nothing in it, read or passed over, is nested deeper than max_json_depth,
// so the check needs little stack.
template <class T> bool read_bounded(T &out, std::string_view text)
{
	int depth = 0;
	bool in_string = false;
	for (std::size_t i = 0; i < text.size(); i++) {
		char c = text[i];
		if (in_string) {
			if (c == '\\') i++;
			else if (c == '"') in_string = false;
		} else if (c == '"') {
			in_string = true;
		} else if (c == '{' || c == '[') {
			if (++depth > max_json_depth) return false;
		} else if (c == '}' || c == ']') {
			depth--;
		}
	}
	return read_checked(out, text);
}

// As read, and every name must be one of the struct's.
template <class T> bool read_exact(T &out, std::string_view text)
{
	return !glz::read<ReadOptions{{.error_on_unknown_keys = true}}>(out, text);
}

} // namespace nkos::json
