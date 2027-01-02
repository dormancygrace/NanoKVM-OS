// Public update channels and the exact signed-package set used for beta -> stable.
#include "check.hpp"
#include "device/soc.hpp"
#include "osupdate/internal.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <tuple>

using namespace nkos::osupdate;

int main()
{
	const std::string pages = "https://dormancygrace.github.io/NanoKVM-OS/";
	const std::string suffix = std::string("v3.24/") + nkos::soc::chip.system.package_directory.c_str() + "/Packages.adb";
	const auto stable = pages + "stable/alpine/" + suffix;
	const auto beta = pages + "beta/alpine/" + suffix;
	std::string branch;
	ChannelStatus channel;
	CHECK(channel_line("# test\n" + stable + "\n" + pages + "addons/" + suffix, "", branch, channel) == 1);
	CHECK(channel.available && channel.channel == "stable" && branch == "v3.24");
	CHECK(channel_line(beta + "/\nhttps://example.org/alpine/v3.24/main", "", branch, channel) == 0);
	CHECK(channel.available && channel.channel == "beta" && branch == "v3.24");
	CHECK(channel_line(pages + "testing/alpine/" + suffix, "", branch, channel) == 0 && channel.channel == "beta");
	for (const auto &bad : {pages + "alpine/" + suffix, pages + "legacy/alpine/" + suffix,
	                       stable + "\n" + beta, stable + "\nhttps://example.org/nanokvm", stable + "?v=1"})
		CHECK(channel_line(bad, "", branch, channel) == -1 && !channel.available && branch.empty(), bad);

	// The add-on repository has one address without an Alpine branch, and an earlier one with it.
	const std::string directory = nkos::soc::chip.system.package_directory.c_str();
	for (const auto &addons : {"addons/" + suffix, "addons/" + directory + "/Packages.adb", "addons/" + directory})
		CHECK(channel_line(stable, pages + addons, branch, channel) == 0 && channel.available && branch == "v3.24", addons);
	for (const auto &addons : {std::string("addons/other/Packages.adb"), "addons/" + directory + "x/Packages.adb", "addons" + directory})
		CHECK(channel_line(stable, pages + addons, branch, channel) == -1 && !channel.available, addons);
	CHECK(channel_line(stable, beta, branch, channel) == -1 && !channel.available);
	CHECK(channel_line("", stable, branch, channel) == -1 && !channel.available);

	std::string components;
	for (const auto &name : core_packages)
		if (name != "nanokvm-release") components += name + "-1.2.3-r1\n";
	Error error;
	auto targets = stable_package_targets(components + "nanokvm-release-5.0.1-r0", error);
	CHECK(error.empty() && targets.size() == core_packages.size());
	for (const auto &old : {"nanokvm-app", "nanokvm-exfatprogs", "nanokvm-i2c-tools", "nanokvm-openssl"})
		CHECK(!is_core_package(old));
	for (const auto &release : {"", "nanokvm-release-4.3.2-r0", "nanokvm-release-5.1.0_beta-r0",
	                           "nanokvm-release-5.0.1-r0 nanokvm-release-5.0.2-r0"}) {
		error.clear();
		CHECK(stable_package_targets(components + release, error).empty() && !error.empty(), release);
	}
	const ChannelStatus stable_channel{"stable", true}, beta_channel{"beta", true};
	CHECK(offline_eligibility("5.0.1-r0", "5.0.1-r0", "5.0.2-r0", stable_channel).empty());
	for (const auto &from : {"5.3.0-r0", "5.3.0-r1", "5.4.0-r0", "5.10.0-r0"})
		CHECK(offline_eligibility(from, "5.3.0-r0", "6.0.0-r0", stable_channel).empty(), from);
	for (const auto &[installed, base, to, selected] : std::vector<std::tuple<std::string, std::string, std::string, ChannelStatus>>{
	         {"5.0.1-r0", "5.0.1-r0", "5.0.2_beta1-r0", beta_channel},
	         {"5.0.1-r0", "5.0.1-r0", "5.0.2-r0", beta_channel},
	         {"5.1.0_beta-r0", "5.1.0_beta-r0", "5.1.0-r0", stable_channel},
	         {"5.0.1-r0", "5.0.1-r0", "5.0.2-r0", {"stable", true, true}},
	         {"5.1.2-r0", "5.3.0-r0", "6.0.0-r0", stable_channel},
	         {"5.0.1-r0", "5.0.1-r0", "5.0.1-r0", stable_channel},
	         {"5.1.0-r0", "5.1.0-r0", "5.0.9-r0", stable_channel},
	         {"4.3.2-r0", "4.3.2-r0", "5.0.2-r0", stable_channel},
	         {"6.0.0-r0", "5.3.0-r0", "6.0.0-r0", stable_channel},
	         {"6.1.0-r0", "5.3.0-r0", "6.0.0-r0", stable_channel},
	         {"5.0.1-r0", "5.0.1-r0", "5.0.2_beta1-r0", stable_channel},
	         {"5.0.1-r0", "5.0.1-r0", "5.0.2-r0", {}}})
		CHECK(!offline_eligibility(installed, base, to, selected).empty(), to);

	// What apk's exit status and output prove about an upgrade (output of apk-tools 3.0.15).
	const std::string plan = "(1/3) Upgrading a (1-r0 -> 2-r0)\n(2/3) Installing b (3-r0)\n(3/3) Purging c (1-r0)\n";
	const std::string end = "2 errors; 49.4 MiB in 53 packages\n";
	CHECK(simulation_complete(true, "", 0) && simulation_complete(false, plan + end, 2));
	CHECK(!simulation_complete(false, plan + end, 1) && !simulation_complete(false, "ERROR: unable to select packages:\n", 2) &&
	      !simulation_complete(false, "", 2) && !simulation_complete(false, end + "ERROR: index\n", 2));
	CHECK(changes_installed(plan, {{"a", "2-r0"}, {"b", "3-r0"}}) && !changes_installed(plan, {{"a", "1-r0"}, {"b", "3-r0"}}));
	CHECK(!changes_installed(plan, {{"a", "2-r0"}}) && !changes_installed(plan, {{"a", "2-r0"}, {"b", "3-r0"}, {"c", "1-r0"}}));
	CHECK(!changes_installed(end, {{"a", "2-r0"}}) && !changes_installed("(1/1) Unknown a (1-r0)", {{"a", "1-r0"}}));

	// The state of an update on trial, from the files of nkos-safe-update.
	char dir[] = "/tmp/nkos-trial.XXXXXX";
	const std::string root = ::mkdtemp(dir), state = root + "/var/lib/nkos-safe-update/", run = root + "/run/nkos-safe-update/";
	std::filesystem::create_directories(state);
	std::filesystem::create_directories(run);
	auto put = [](const std::string &path, const std::string &text) { std::ofstream(path) << text; };
	auto trial = [&](std::int64_t uptime) { return trial_progress(root, "this-boot", uptime); };
	CHECK(trial(100).state == "none" && trial(100).last.empty());
	put(state + "pending", "id=t1\nstarted=1\nboot=this-boot\n");
	put(run + "deadline", "1000\n");
	CHECK(trial(100).state == "applying");
	CHECK(trial_progress(root, "next-boot", 5).state == "none");
	put(state + "applied", "id=t1\n");
	CHECK(trial(100).state == "waiting" && trial(100).remaining == 900);
	CHECK(trial(1000).state == "undoing");
	put(run + "decision", "rollback 990\n");
	CHECK(trial(100).state == "undoing");
	put(run + "decision", "confirm 990\n");
	put(state + "activate-failed", " kernel\n");
	CHECK(trial(1000).state == "keeping");
	std::filesystem::remove(state + "pending");
	std::filesystem::remove(state + "applied");
	put(state + "last", "result=kept\nid=t1\ntime=1\n");
	CHECK(trial(1000).state == "keeping");
	put(run + "confirmed", "");
	CHECK(trial(1000).state == "none" && trial(1000).last == "kept" && trial(1000).last_id == "t1" && trial(1000).boot_files_failed);
	std::filesystem::remove_all(root);
	return finish("osupdate");
}
