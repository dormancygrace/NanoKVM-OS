#pragma once

// Shared between the files of src/recovery (not for other families).

#include "osupdate/godecode.hpp"
#include "recovery/recovery.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace nkos::recovery {

// Names of settings are paths below the settings directory. What other programs read elsewhere is there under system/
// and its path (store.cpp); of /etc/shadow, only the hash of root's password.
inline const std::string root_password_file = "system/etc/shadow";
// The largest file the directory carries over by itself; an archive takes less (max_file).
inline constexpr std::size_t any_file = 64 << 20;

// The secrets of the running server, and the sign-ins they are good for: neither is backed up, and both end with a reset
// or a restore.
inline bool no_setting(const std::string &name) { return name.starts_with(".") || name == "sign-ins.json"; }
// Whether the path outside the directory has a copy in it.
bool copied(const std::string &path);
// Traces of use outside the settings, which a reset deletes.
const std::vector<std::string> &reset_history();
Error remove_tree(const std::string &path);
// fsync of a directory: the names in it are on the disk.
Error sync_dir(const std::string &path);
std::string sha256(const std::string &data);

// The archive's files by the names of the settings, whatever its format.
std::vector<File> store_files(const Archive &a);
bool known_to_format_1(const std::string &name);
// Who may sign in, which a reset keeps when asked to.
bool users(const std::string &name);
// Set for the board by hand, not in the web interface: neither a reset nor a restore without them drops them.
bool board_policy(const std::string &name);
// What migration to another device takes along.
bool portable(const std::string &name);
// Settings groups: the name of the group a setting belongs to, or ""; the groups a backup of these settings covers;
// all groups, sorted; validGroups (unknown or repeated names).
std::string group(const std::string &name);
std::vector<std::string> covered_groups(const std::vector<std::string> &settings);
std::vector<std::string> all_groups();
Error valid_groups(const std::vector<std::string> &names);
// json.Unmarshal of a []string into an existing value (covers): null clears it, null elements keep the value at
// their index.
bool decode_groups(const godecode::Value &v, std::vector<std::string> &out);
// ^[A-Za-z0-9_.][A-Za-z0-9+_.-]{0,127}$
bool package_name(const std::string &s);
bool decode_archive(const godecode::Value &v, Archive &a);
// versionPattern: ^v?([0-9]+)\.([0-9]+)\.([0-9]+)(?:[-._][A-Za-z0-9.-]+)?$ with its three groups.
// Options.UnmarshalJSON on a decoded value.
bool decode_options_value(const godecode::Value &v, Options &o);
bool version_pattern(const std::string &s, std::string &major, std::string &minor, std::string &patch);

} // namespace nkos::recovery
