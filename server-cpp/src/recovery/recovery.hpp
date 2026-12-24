#pragma once

// Settings recovery (docs/SETTINGS-RECOVERY.md): the settings directory /etc/nkos, bounded, authenticated archives of
// it (NKOSBACKUP1, PBKDF2-SHA256 600000 rounds, AES-256-GCM; or on request NKOSPLAIN1, unencrypted), and the preview,
// staging and status of a restore or reset. A staged plan (/var/lib/nanokvm-recovery/pending.json) is applied at the
// next boot by nkos-update settings-boot; the server never applies it. Blocking: call off the event loop.

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace nkos::recovery {

inline constexpr std::size_t max_archive = 4 << 20;
inline constexpr std::size_t max_data = 2 << 20;
inline constexpr std::size_t max_file = 512 << 10;
inline constexpr std::size_t max_files = 1024;
inline constexpr const char *pending_path = "var/lib/nanokvm-recovery/pending.json";

using Error = std::string;  // empty: no error

struct File {
	std::string path;
	std::optional<std::string> data;  // nullopt: Go's nil []byte (JSON null)
	std::uint32_t mode = 0;
};

struct Archive {
	std::int64_t format = 0;
	std::string version, board;
	std::string created;  // RFC 3339 as written
	std::optional<std::vector<File>> files;
	std::optional<std::vector<std::string>> packages;
	std::string root_hash;
	// The settings groups (groups in archive.cpp) the archive covers: those of which the device had state. Archives made before groups existed have none. JSON omitempty: none and empty alike.
	std::vector<std::string> covers;
};

struct Options {
	std::string action, mode;  // restore or reset; device or migrate
	bool keep_users = false, keep_apps = false;
};

// A restore or reset waiting for the next boot.
struct Plan {
	// The directory .old beside the settings directory is this plan's, not an earlier one's.
	bool started = false;
	// Why it failed: the settings of before come back, also after a restart.
	std::string undo;
	Options options;
	std::optional<Archive> archive;
	std::optional<std::vector<std::string>> remove_packages;
	// The source world is checked again at boot: do not execute a stale removal.
	std::optional<std::string> world;
};

struct Preview {
	std::string token;
	std::vector<std::string> changed, skipped, remove_packages;
	std::optional<std::vector<std::string>> packages;
	std::string version;
};

struct Status {
	std::string state, message;
};

// JSON exactly as Go's encoding/json writes these types.
std::string to_json(const File &f);
std::string to_json(const Archive &a);
std::string to_json(const Plan &p);
std::string to_json(const Preview &v);
std::string to_json(const Status &s);

Error validate(const Archive &a);
// Seal: the encrypted archive (random salt and nonce).
std::optional<std::string> seal(const Archive &a, const std::string &password, Error &error);
// An archive without encryption (NKOSPLAIN1: a SHA-256 of the manifest, then the manifest), only on an explicit request.
std::optional<std::string> seal_plain(const Archive &a, Error &error);
// Open takes either kind by its first bytes; the password is not read for an unencrypted one.
std::optional<Archive> open(const std::string &data, const std::string &password, Error &error);
// Open's reading of the plaintext: Go's decoding with unknown fields refused and nothing but white space after it
// ("invalid archive manifest", "trailing archive data"); not validated.
std::optional<Archive> decode_manifest(const std::string &plain, Error &error);

// The POST body of /api/system/recovery/:action as Gin binds it (json.Decoder, first value); Options as its
// UnmarshalJSON reads them (a reset needs explicit keepUsers and keepApps). False when Go's decoding fails.
struct Request {
	std::string password, archive_password, token;
	bool unencrypted = false;  // export: no encryption, only when asked for
	std::optional<std::string> archive;
	Options options;
};
bool decode_request(const std::string &body, Request &r);
// json.Unmarshal into Options.
bool decode_options(const std::string &json, Options &o);

struct Engine {
	std::string root = "/";
	std::string version, board;
	// The settings directory below root.
	std::string store = "etc/nkos";
	// False when another system on the device owns root's password.
	bool root_password = true;

	// A backup of the settings directory, brought up to date first.
	std::optional<Archive> snapshot(Error &error) const;
	bool prepare(const Archive *archive, const Options &o, Plan &plan, Preview &preview, Error &error) const;
	bool pending() const;
	Status status() const;
	Error stage(const Plan &plan) const;
	// Applies a staged plan at early boot: the new directory is written beside the present one and takes its place,
	// and the other places follow. A power loss leaves the plan for the next boot; a failure leaves or brings back the
	// settings of before. remove deletes the approved APK world roots of a factory package reset (they are not undone).
	Error resume(const std::function<Error(const std::vector<std::string> &)> &remove) const;

	// The move of /etc/kvm of earlier releases, which stays as a link. Once their server has stopped, what they kept
	// there besides settings goes to /var/lib/nanokvm.
	Error layout(bool server_stopped) const;
	// layout, and a clean directory where a device lost its own: deleting or renaming it resets the settings.
	Error start() const;
	// Brings the directory and the files that other programs read elsewhere together. The one that changed since the
	// last time wins, the outer one when both did. All errors, one per line; the rest is done.
	Error sync() const;
	// The services sync has turned on (true) or off since the last call. At boot OpenRC has already chosen what it
	// starts.
	std::map<std::string, bool> changed_services() const;

private:
	std::vector<std::string> settings(Error &error) const;
	std::vector<File> fresh(const std::string &crontab, Error &error) const;
	bool build(const Plan &p, std::map<std::string, std::optional<File>> &next, std::vector<std::string> &skipped, Error &error) const;
	Error write_next(const Plan &p) const;
	Error swap(const std::string &next, const std::string &old) const;
	// Lets the directory win over every other place at the next sync, and where that sync fails, until one succeeds.
	Error push_all() const;
};

// nkos-update settings-boot, before anything reads a setting: start, a pending recovery (refused while NanoKVM-Server
// runs; a package reset runs apk del and removes the acme.sh program) and sync.
Error boot();
// nkos-update settings-layout, for the package that brings this release to a running device.
Error package_layout();

// The device: root /, the installed version, its board and where its settings are.
Engine live();
// Both halves of the upgrade: nanokvm and the boot script that applies a recovery.
bool available();
// Reboot: nkos-update recovery-reboot, detached.
Error reboot();

// A settings file under root, read or written (nullptr deletes) without following links, bounded to limit bytes.
std::optional<File> read(const std::string &root, const std::string &name, std::size_t limit, Error &error);
Error write(const std::string &root, const std::string &name, const File *value);

} // namespace nkos::recovery
