// Public update channels and the exact signed-package set used for beta -> stable.
#include "check.hpp"
#include "osupdate/files.hpp"
#include "osupdate/internal.hpp"

#include <fstream>
#include <tuple>

using namespace nkos::osupdate;

int main(int, char **argv)
{
	const std::string pages = "https://dormancygrace.github.io/NanoKVM-OS/";
	const std::string suffix = "v3.24/riscv64/Packages.adb";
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
	// The Pro: versions, the list of updates, and an archive that is authenticated as a whole.
	CHECK(image_release("v5.4.0") == "5.4.0-r0" && image_release("5.4.0-beta.3") == "5.4.0_beta3-r0" && image_release("v5.4.0-beta") == "5.4.0_beta-r0");
	for (const auto &bad : {"", "v5.4", "v5.4.0-beta.", "v5.4.0-rc.1", "v5.4.a0", "v5.4.0 ", "v5..0"}) CHECK(image_release(bad).empty(), bad);
	const std::string url = "https://github.com/dormancygrace/NanoKVM-OS/releases/download/v5.5.0/NanoKVM-OS-Pro-v5.5.0-update.tar";
	auto list = [](const std::string &address) { return R"({"version":"v5.5.0","url":")" + address + R"(","size":7})"; };
	auto offer = parse_image_offer(list(url), error);
	CHECK(offer && offer->version == "v5.5.0" && offer->url == url && offer->size == 7);
	CHECK(parse_image_offer("{}", error)->version.empty());
	for (const auto &bad : {std::string("[]"), list("https://example.org/NanoKVM-OS-Pro-v5.5.0-update.tar"), list(url + "?x")})
		CHECK(!parse_image_offer(bad, error), bad);

	const std::filesystem::path pro = std::filesystem::path(argv[1]) / "pro", out = pro / "out", changed = pro / "changed.tar";
	auto extract = [&](const std::filesystem::path &bundle, const std::filesystem::path &keys) {
		std::filesystem::remove_all(out);
		std::filesystem::create_directory(out);
		branch.clear();
		return extract_image(bundle, out, keys, branch);
	};
	CHECK(extract(pro / "update.tar", pro / "keys").empty() && branch == "v5.5.0-beta.2" && files::read(out / "kernel.img") == "kernel.img\n");
	CHECK(!extract(pro / "update.tar", argv[1]).empty() && branch.empty(), "without the key");
	CHECK(!extract(pro / "unsigned.tar", pro / "keys").empty() && branch.empty(), "unsigned");
	auto data = *files::read(pro / "update.tar");
	data[data.find("kernel.img\n")] = 'K';
	std::ofstream(changed, std::ios::binary) << data;
	CHECK(!extract(changed, pro / "keys").empty() && branch.empty(), "a changed member");
	return finish("osupdate");
}
