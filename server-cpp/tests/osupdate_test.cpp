// Public update channels and the exact signed-package set used for beta -> stable.
#include "check.hpp"
#include "device/soc.hpp"
#include "osupdate/internal.hpp"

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

	CHECK(channel_line(stable, pages + "addons/" + suffix, branch, channel) == 0 && channel.available);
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
	return finish("osupdate");
}
