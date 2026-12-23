#pragma once

// Shared between the files of src/osupdate (not for other families).

#include "osupdate/apkrun.hpp"
#include "osupdate/osupdate.hpp"

#include <chrono>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace nkos::osupdate {

extern const std::vector<std::string> core_packages;
std::string repository_lists();
bool is_core_package(const std::string &name);
bool prerelease(const std::string &version);

// CheckUpdates' context: 2 * noticeTimeout + 10 s.
inline constexpr auto check_timeout = std::chrono::seconds(130);

Error write_repositories(const std::string &data);
Error save_notice(const UpdateNotice &n);
Error run_offline();
Error offline_eligibility(const std::string &installed, const std::string &minimum, const std::string &target, const ChannelStatus &channel);
Error save_apk_status_idle();
Error save_apk_status(const ApkStatus &s);
Error remove_rollback_recovery();
// exec.Command(argv...).Run(): stdin, stdout and stderr /dev/null; Go's error text.
Error run_wait(const std::vector<std::string> &argv, bool output = false);  // output: keep stdout and stderr
Error save_software_status(const SoftwareStatus &s);

// lockNotice: the notice transaction's lock (/run/nanokvm-apk-ui/notice.lock). Without wait, a lock held elsewhere
// gives nullopt with no error.
std::optional<UpdateLock> lock_notice(bool wait, bool &busy, Error &error);

using apkrun::run_quiet;

namespace json {
std::string str(std::string_view s);
std::string boolean(bool b);
std::string strings(const std::optional<std::vector<std::string>> &list);
} // namespace json

// ---- The Pro (image.cpp) ----

struct ImageOffer {
	std::string version, url;  // empty: nothing to offer
	std::uint64_t size = 0;
};
bool image_updates();
std::string image_release(std::string_view tag);
// The release the notice compares with: an update that waits for the restart counts as installed.
std::map<std::string, std::string> image_installed();
std::optional<ImageOffer> parse_image_offer(const std::string &data, Error &error);
std::optional<std::vector<SoftwareUpdate>> check_image(Error &error);
ChannelStatus image_channel();
Error set_image_channel(const std::string &channel);
std::string image_failure();
Error extract_image(const std::filesystem::path &bundle, const std::filesystem::path &dir, const std::filesystem::path &keys, std::string &version);
Error run_image(const std::string &action);

namespace detail {
// A flat USTAR archive: the next member's name, empty behind the last one; then its contents and its padding.
Error next_member(std::ifstream &in, std::uint64_t size, std::string &name, std::uint64_t &length);
Error unpack_member(std::ifstream &in, const std::filesystem::path &path, std::uint64_t length, std::string &hash);
Error skip_padding(std::ifstream &in, std::uint64_t length);
bool verify_signature(const std::filesystem::path &keys, const std::string &sums, const std::string &signature);
bool enough_space(const std::filesystem::path &where, std::uintmax_t bytes);
bool apk_package_name(std::string_view s);
bool apk_bare_version(std::string_view s);
bool apk_package_version(std::string_view s, std::string &name, std::string &version);
bool apk_versioned_name(std::string_view s, std::string &name);
std::size_t step_number(std::string_view s);
bool parse_apk_step(const std::string &raw, std::string &action, std::string &name, std::string &detail);
} // namespace detail

} // namespace nkos::osupdate
