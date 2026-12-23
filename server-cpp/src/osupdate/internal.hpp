#pragma once

// Shared between the files of src/osupdate (not for other families).

#include "osupdate/apkrun.hpp"
#include "osupdate/osupdate.hpp"

#include <chrono>
#include <functional>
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
// Before the first package change of an update; an error stops it there.
using BeforeChange = std::function<Error()>;
Error run_offline(const BeforeChange &before_change);
Error offline_eligibility(const std::string &installed, const std::string &minimum, const std::string &target, const ChannelStatus &channel);
Error save_apk_status_idle();
Error save_apk_status(const ApkStatus &s);
Error remove_rollback_recovery();
// exec.Command(argv...).Run(): stdin, stdout and stderr /dev/null; Go's error text.
Error run_wait(const std::vector<std::string> &argv);
Error save_software_status(const SoftwareStatus &s);

// lockNotice: the notice transaction's lock (/run/nanokvm-apk-ui/notice.lock). Without wait, a lock held elsewhere
// gives nullopt with no error.
std::optional<UpdateLock> lock_notice(bool wait, bool &busy, Error &error);

// The update lock as start_detached passes it to the helper.
inline constexpr int inherited_lock_fd = 3;

// An update in the helper: on trial between begin and end where the device and the setting allow it, otherwise both
// do nothing.
class Trial {
public:
	static bool possible();
	// The guard keeps the update lock.
	Error begin(int lock_fd);
	// Opens the time to keep the update, or undoes a failed one. Returns the result.
	Error end(Error result);

private:
	bool running_ = false;
};

using apkrun::run_quiet;

namespace json {
std::string str(std::string_view s);
std::string boolean(bool b);
std::string strings(const std::optional<std::vector<std::string>> &list);
} // namespace json

namespace detail {
bool apk_package_name(std::string_view s);
bool apk_bare_version(std::string_view s);
bool apk_package_version(std::string_view s, std::string &name, std::string &version);
bool apk_versioned_name(std::string_view s, std::string &name);
std::size_t step_number(std::string_view s);
bool parse_apk_step(const std::string &raw, std::string &action, std::string &name, std::string &detail);
} // namespace detail

} // namespace nkos::osupdate
