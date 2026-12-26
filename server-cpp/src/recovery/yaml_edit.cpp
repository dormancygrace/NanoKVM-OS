#include "recovery/yaml_edit.hpp"

#include "common/yaml_parser.hpp"
#include "config/yaml.hpp"

#include <cctype>
#include <set>

namespace nkos::recovery::yamledit {

namespace {

using Id = ryml::id_type;

std::string_view view(ryml::csubstr s) { return s.str ? std::string_view(s.str, s.len) : std::string_view{}; }

bool has_anchors(const ryml::Tree &tree, Id id)
{
	if (tree.has_anchor(id) || tree.is_ref(id)) return true;
	for (Id child = tree.first_child(id); child != ryml::NONE; child = tree.next_sibling(child))
		if (has_anchors(tree, child)) return true;
	return false;
}

// Every key of the mapping is a scalar and given once.
bool plain_keys(const ryml::Tree &tree, Id map)
{
	std::set<std::string_view> seen;
	for (Id child = tree.first_child(map); child != ryml::NONE; child = tree.next_sibling(child))
		if (!tree.has_key(child) || !seen.insert(view(tree.key(child))).second) return false;
	return true;
}

// The same below the node, for every mapping.
bool plain_keys_below(const ryml::Tree &tree, Id id)
{
	if (tree.is_map(id) && !plain_keys(tree, id)) return false;
	for (Id child = tree.first_child(id); child != ryml::NONE; child = tree.next_sibling(child))
		if (!plain_keys_below(tree, child)) return false;
	return true;
}

// Whether the server reads a top-level key as the setting `name` or as something below it: it lower-cases keys and
// takes a dotted key ("jwt.secretKey") for a path.
bool names_setting(std::string_view key, std::string_view name)
{
	if (key.size() < name.size() || (key.size() > name.size() && key[name.size()] != '.')) return false;
	for (std::size_t i = 0; i < name.size(); i++)
		if (std::tolower(static_cast<unsigned char>(key[i])) != name[i]) return false;
	return true;
}

// Parses text and calls use(tree, root) with the document's node, or with NONE for a file without a document.
// False with error set on a syntax error. anchors, when given, tells whether the text has an anchor or an alias.
template <class Use>
bool with_document(std::string_view text, std::string &error, bool *anchors, Use &&use)
{
	try {
		const std::string document = yaml::readable(text);
		ryml::EventHandlerTree handler(yaml::parser_callbacks());
		ryml::Parser parser(&handler);
		ryml::Tree tree = ryml::parse_in_arena(&parser, ryml::csubstr(document.data(), document.size()));
		yaml::check_nesting(tree);
		if (anchors) *anchors = has_anchors(tree, tree.root_id());
		tree.resolve();
		Id root = tree.root_id();
		if (tree.is_stream(root)) root = tree.first_child(root);  // the first document, as the server reads it
		if (root != ryml::NONE && !tree.is_map(root) && !tree.is_seq(root) &&
		    (!tree.has_val(root) || tree.val(root).str == nullptr || tree.val_is_null(root)))
			root = ryml::NONE;
		use(tree, root);
		return true;
	} catch (const yaml::ParseError &e) {
		error = e.what();
		return false;
	}
}

// The entries of a block mapping, one below the other, each level four spaces deeper: the layout the server writes
// server.yaml in, which its edits of single settings (TLS, WebRTC) look for. rapidyaml writes every entry by itself
// (the key, a scalar in the style it had, a sequence or a flow mapping as a whole); only the nesting is done here.
void emit_entries(const ryml::Tree &tree, Id map, std::size_t depth, std::string &out)
{
	const std::string pad(depth * 4, ' ');
	for (Id child = tree.first_child(map); child != ryml::NONE; child = tree.next_sibling(child)) {
		std::string entry = ryml::emitrs_yaml<std::string>(tree, child);
		std::size_t line_end = entry.find('\n');
		std::string_view first = std::string_view(entry).substr(0, line_end);
		if (tree.is_map(child) && tree.has_children(child) && first.ends_with(':')) {
			out += pad;
			out += first;
			out += '\n';
			emit_entries(tree, child, depth + 1, out);
			continue;
		}
		for (std::size_t start = 0; start < entry.size();) {
			std::size_t end = entry.find('\n', start);
			if (end == std::string::npos) end = entry.size();
			if (end > start) out += pad;
			out.append(entry, start, end - start);
			out += '\n';
			start = end + 1;
		}
	}
}

// Use block mappings for the settings editors. Quote block scalars even when their decoded value is
// one line: re-indenting a literal or folded block can turn indentation into content.
void set_styles(ryml::Tree &tree, Id id)
{
	if (tree.is_map(id) && tree.has_children(id)) tree.set_container_style(id, ryml::BLOCK);
	if (tree.has_key(id) && (tree.is_key_literal(id) || tree.is_key_folded(id) || view(tree.key(id)).find('\n') != std::string_view::npos))
		tree.set_key_style(id, ryml::KEY_DQUO);
	if (tree.has_val(id) && (tree.is_val_literal(id) || tree.is_val_folded(id) || view(tree.val(id)).find('\n') != std::string_view::npos))
		tree.set_val_style(id, ryml::VAL_DQUO);
	for (Id child = tree.first_child(id); child != ryml::NONE; child = tree.next_sibling(child)) set_styles(tree, child);
}

std::string emit(ryml::Tree &tree, Id root)
{
	std::string out;
	set_styles(tree, root);
	if (tree.is_map(root) && tree.has_children(root)) {
		emit_entries(tree, root, 0, out);
	} else {
		out = ryml::emitrs_yaml<std::string>(tree, root);
		if (out.empty() || out.back() != '\n') out += '\n';
	}
	return out;
}

// A new "key: value" entry of the mapping after the entry `after` (NONE: first).
Id add_entry(ryml::Tree &tree, Id map, Id after, ryml::csubstr key, ryml::csubstr value)
{
	Id entry = tree.insert_child(map, after);
	tree.set_key(entry, key);
	tree.set_val(entry, value);
	return entry;
}

void hide(ryml::Tree &tree, Id id, const std::function<bool(std::string_view)> &secret)
{
	for (Id child = tree.first_child(id); child != ryml::NONE; child = tree.next_sibling(child)) {
		if (tree.is_map(id) && secret(view(tree.key(child)))) {
			// A new entry in the old one's place: whatever the old one held goes with it.
			Id hidden = add_entry(tree, id, child, tree.key(child), "<hidden>");
			tree.remove(child);
			child = hidden;
		} else {
			hide(tree, child, secret);
		}
	}
}

} // namespace

bool valid_ports(std::string_view data)
{
	std::string error;
	// A key given twice is refused here, before a restore, as the reset of the web settings refuses it.
	bool unique = false, dotted = false;
	if (!with_document(data, error, nullptr, [&](const ryml::Tree &tree, Id root) {
		    unique = root != ryml::NONE && plain_keys_below(tree, root);
		    if (!unique || !tree.is_map(root)) return;
		    for (Id child = tree.first_child(root); child != ryml::NONE; child = tree.next_sibling(child)) {
			    std::string_view key = view(tree.key(child));
			    if (!names_setting(key, "port")) continue;
			    if (key.size() > 4) dotted = true;
			    for (Id port = tree.first_child(child); port != ryml::NONE; port = tree.next_sibling(port))
				    if (tree.has_key(port) && view(tree.key(port)).find('.') != std::string_view::npos) dotted = true;
		    }
	    }) || !unique)
		return false;
	auto settings = yaml::parse(data, error);
	if (!settings) return false;
	// The ports are a "port" mapping, as the server writes them: its edits of single settings do not find
	// "port.http: 80".
	if (dotted) return false;
	for (const char *key : {"port.http", "port.https"}) {
		auto value = yaml::as_int(settings->path(key));
		if (!value || *value < 1 || *value > 65535) return false;
	}
	return true;
}

std::optional<std::string> reset_web_settings(std::string_view data, std::string &error)
{
	std::optional<std::string> out;
	std::string parse_error;
	bool parsed = with_document(data, parse_error, nullptr, [&](ryml::Tree &tree, Id root) {
		if (root == ryml::NONE || !tree.is_map(root)) {
			error = "server.yaml is not a mapping";
			return;
		}
		if (!plain_keys_below(tree, root)) {
			error = "server.yaml names a key twice";
			return;
		}
		for (Id child = tree.first_child(root); child != ryml::NONE;) {
			Id next = tree.next_sibling(child);
			std::string_view key = view(tree.key(child));
			if (names_setting(key, "jwt") || names_setting(key, "authentication")) tree.remove(child);
			child = next;
		}
		add_entry(tree, root, tree.last_child(root), "authentication", "enable");
		out = emit(tree, root);
	});
	if (!parsed) error = "server.yaml: " + parse_error;
	if (!out) return out;
	// What the server will read from the result is what the reset promises.
	std::string read_error;
	auto settings = yaml::parse(*out, read_error);
	auto authentication = settings ? settings->path("authentication") : nullptr;
	if (!settings || settings->path("jwt") || !authentication || authentication->text != "enable") {
		error = "server.yaml: the web settings could not be reset";
		return std::nullopt;
	}
	return out;
}

std::optional<std::string> redact(std::string_view data, const std::function<bool(std::string_view key)> &secret)
{
	// rapidyaml reads "key:<TAB>value" as one plain scalar where other parsers read a mapping, which would leave
	// a credential's value unhidden. The server never writes a tab outside an escape: such a file is refused.
	if (data.find('\t') != std::string_view::npos) return std::nullopt;
	std::optional<std::string> out;
	std::string error;
	bool anchors = false;
	with_document(data, error, &anchors, [&](ryml::Tree &tree, Id root) {
		if (anchors) return;
		if (root == ryml::NONE) {
			out = "null\n";
			return;
		}
		if (!plain_keys_below(tree, root)) return;
		hide(tree, root, secret);
		out = emit(tree, root);
	});
	return out;
}

} // namespace nkos::recovery::yamledit
