#pragma once

// rapidyaml checks some of its input only with assertions, which a release build leaves out.
#define RYML_USE_ASSERT 1
#include "ryml_all.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

namespace nkos::yaml {

struct ParseError : std::runtime_error {
	explicit ParseError(ryml::csubstr message) : std::runtime_error(std::string(message.str, message.len)) {}
};

// Per-parser callbacks are also used by the resulting tree, including during alias resolution.
inline ryml::Callbacks parser_callbacks()
{
	ryml::Callbacks callbacks;
	callbacks.set_error_basic([](ryml::csubstr msg, const ryml::ErrorDataBasic &, void *) { throw ParseError(msg); });
	callbacks.set_error_parse([](ryml::csubstr msg, const ryml::ErrorDataParse &, void *) { throw ParseError(msg); });
	callbacks.set_error_visit([](ryml::csubstr msg, const ryml::ErrorDataVisit &, void *) { throw ParseError(msg); });
	return callbacks;
}

// The text without what rapidyaml's assertions stop at although earlier releases read it: a byte order mark, and a
// carriage return that ends no line (in a comment, for example).
inline std::string readable(std::string_view text)
{
	if (text.starts_with("\xef\xbb\xbf")) text.remove_prefix(3);
	std::string out;
	out.reserve(text.size());
	for (std::size_t i = 0; i < text.size(); i++)
		if (text[i] != '\r' || i + 1 == text.size() || text[i + 1] == '\n') out += text[i];
	return out;
}

// How deep a document may be nested, dotted keys and aliases included. What reads the tree recurses, rapidyaml too, and
// a thread's stack is 128 KiB with musl. server.yaml has two levels.
inline constexpr std::size_t max_depth = 64;

// Refuses a parsed tree that is nested too deep, before anything recurses into it. An alias inside an anchor is refused
// as well: resolving a chain of them nests, and multiplies the nodes, with every link.
inline void check_nesting(const ryml::Tree &tree)
{
	using Id = ryml::id_type;
	std::size_t depth = 1, anchored = 0;  // anchored: the depth of the outermost anchor around the node
	for (Id id = tree.root_id();;) {
		if (depth > max_depth) throw ParseError("nested too deep");
		if (!anchored && tree.has_anchor(id)) anchored = depth;
		if (anchored && tree.is_ref(id)) throw ParseError("an alias inside an anchor");
		if (Id child = tree.first_child(id); child != ryml::NONE) {
			id = child;
			depth++;
			continue;
		}
		for (;;) {
			if (anchored == depth) anchored = 0;
			if (depth == 1) return;
			if (Id next = tree.next_sibling(id); next != ryml::NONE) {
				id = next;
				break;
			}
			id = tree.parent(id);
			depth--;
		}
	}
}

} // namespace nkos::yaml
