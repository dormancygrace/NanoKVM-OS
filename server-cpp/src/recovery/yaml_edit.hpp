#pragma once

// The three things the server does to a YAML settings file without knowing its schema: check the ports of a
// server.yaml in a settings archive, reset the web settings of one, and hide the secrets of one for the developer
// archive. The file is parsed and written by rapidyaml, the parser the server reads its settings with: an entry that
// is not touched keeps its text, quoting and place.

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace nkos::recovery::yamledit {

// True when the server would read both port.http and port.https from this file as numbers in 1..65535 (the server's
// own reader, config/yaml.hpp).
bool valid_ports(std::string_view data);

// The file without its jwt entry and with authentication set to enable; nullopt with error set for a file that is
// not one mapping, has a syntax error, or names a key twice.
std::optional<std::string> reset_web_settings(std::string_view data, std::string &error);

// The file with the value of every mapping key for which secret(key) holds, and all below it, replaced by
// "<hidden>". nullopt when the file cannot be trusted to be read the way it would be hidden: a syntax error, a tab
// outside a quoted scalar, an anchor or an alias, a key given twice, a key that is not a scalar. An empty file gives
// "null\n".
std::optional<std::string> redact(std::string_view data, const std::function<bool(std::string_view key)> &secret);

} // namespace nkos::recovery::yamledit
