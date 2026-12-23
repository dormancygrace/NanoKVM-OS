// Updates of the NanoKVM Pro: one signed archive with the boot images and the root file system image, instead of
// packages (soc/ax630c/update.md). The page, the notice and the channel are those of the package updates. This finds
// the newest archive of the channel, authenticates it and hands it to nkos-slots, which installs it beside the running
// system and returns to that one if the new one does not work.
#include "osupdate/internal.hpp"

#include "common/process.hpp"
#include "osupdate/files.hpp"
#include "osupdate/godecode.hpp"
#include "osupdate/gostr.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>

namespace nkos::osupdate {
namespace {

namespace fs = std::filesystem;

constexpr const char *slots = "/usr/sbin/nkos-slots";
constexpr const char *update_state = "/media/stock/nkos/update-state";
constexpr const char *update_result = "/media/stock/nkos/update-result";
constexpr const char *channel_path = "/etc/kvm/update-channel";
constexpr const char *reboot_required = "/run/reboot-required";
constexpr const char *index_url = "https://dormancygrace.github.io/NanoKVM-OS/pro/";
constexpr std::string_view downloads = "https://github.com/dormancygrace/NanoKVM-OS/releases/download/";
constexpr std::array<std::string_view, 8> members{"release", "atf.img", "dtb.img",       "kernel.img",
                                                  "rootfs",  "uboot.img", "rootfs.img.gz", "optee.template"};

void say(const std::string &text) { (void)!::write(1, text.data(), text.size()); }

// The version of an update that waits for the restart, or is being tried after it.
std::string pending_version()
{
	const auto words = gostr::fields(files::read(update_state).value_or(""));
	return words.size() < 2 ? "" : words[1];
}

std::optional<ImageOffer> newest(Error &error)
{
	process::Options options;
	options.timeout = std::chrono::seconds(60);
	auto r = process::run({"/usr/bin/wget", "-q", "-T", "20", "-O", "-", index_url + get_channel().channel + ".json"}, options);
	if (!r.ok()) return error = "cannot read the list of updates: " + gostr::trim_space(r.error.empty() ? r.output : r.error), std::nullopt;
	return parse_image_offer(r.output, error);
}

Error install_bundle()
{
	const auto dir = fs::path(offline_directory()) / "repo";
	if (::mkdir(dir.c_str(), 0700) != 0) return "cannot create the update directory";
	std::string version;
	say("Verifying the update\n");
	if (auto e = extract_image(offline_bundle(), dir, "/etc/apk/keys", version); !e.empty()) return e;
	if (::unlink(offline_bundle().c_str()) != 0) return "cannot release the update storage";
	if (compare_apk_versions(image_release(version), image_release(installed_version())) <= 0)
		return "the update is not newer than the installed release";
	if (auto e = run_wait({slots, "stage", dir, version}, true); !e.empty()) return "the update was not installed; see the log";
	return write_atomic(reboot_required, "", 0644);
}

Error download()
{
	Error error;
	auto offer = newest(error);
	if (!offer) return error;
	if (offer->version.empty() || compare_apk_versions(image_release(offer->version), image_release(installed_version())) <= 0)
		return "no newer release is available";
	if (offer->size > max_offline_bytes) return "the update is too large";
	std::error_code ec;
	fs::remove_all(offline_directory(), ec);
	if (::mkdir(offline_directory().c_str(), 0700) != 0) return "cannot create the update directory";
	if (!detail::enough_space(offline_directory(), offer->size + (16ULL << 20))) return "not enough free storage for the update";
	say("Downloading NanoKVM OS " + offer->version + " (" + std::to_string(offer->size >> 20) + " MiB)\n");
	process::Options options;
	options.timeout = std::chrono::hours(1);
	auto r = process::run({"/usr/bin/wget", "-q", "-T", "60", "-O", offline_bundle(), offer->url}, options);
	return r.ok() ? "" : "the download failed: " + gostr::trim_space(r.error.empty() ? r.output : r.error);
}

} // namespace

bool image_updates() { return files::exists(slots); }

std::string offline_directory() { return image_updates() ? "/media/stock/nkos/update" : "/kvmapp/.os-update/offline"; }
std::string offline_bundle() { return offline_directory() + "/bundle"; }

// A release tag as the version of the packages; empty for anything else.
std::string image_release(std::string_view tag)
{
	std::string version;
	auto literal = [&](std::string_view text, std::string_view as) {
		if (!tag.starts_with(text)) return false;
		tag.remove_prefix(text.size());
		version += as;
		return true;
	};
	auto number = [&] {
		const auto n = std::min(tag.find_first_not_of("0123456789"), tag.size());
		version += tag.substr(0, n);
		tag.remove_prefix(n);
		return n > 0;
	};
	literal("v", "");
	if (!number() || !literal(".", ".") || !number() || !literal(".", ".") || !number()) return "";
	if (literal("-beta", "_beta") && literal(".", "") && !number()) return "";
	return tag.empty() ? version + "-r0" : "";
}

std::map<std::string, std::string> image_installed()
{
	const auto pending = pending_version();
	return {{"nanokvm", image_release(pending.empty() ? installed_version() : pending)}};
}

std::optional<ImageOffer> parse_image_offer(const std::string &data, Error &error)
{
	auto doc = godecode::parse_document(data);
	if (!doc || doc->kind != godecode::Value::Kind::object) return error = "invalid list of updates", std::nullopt;
	ImageOffer offer;
	for (const auto &[k, v] : doc->members) {
		if (k == "version") godecode::get(v, offer.version);
		else if (k == "url") godecode::get(v, offer.url);
		else if (k == "size") godecode::get_uint(v, offer.size, UINT64_MAX);
	}
	if (doc->members.empty()) return offer;  // no update has been published yet
	const std::string file = "NanoKVM-OS-Pro-" + offer.version + "-update.tar";
	if (image_release(offer.version).empty() || !offer.size || offer.url != std::string(downloads) + offer.version + "/" + file)
		return error = "invalid list of updates", std::nullopt;
	return offer;
}

std::optional<std::vector<SoftwareUpdate>> check_image(Error &error)
{
	auto offer = newest(error);
	if (!offer) return std::nullopt;
	const auto installed = image_installed().at("nanokvm"), available = image_release(offer->version);
	if (offer->version.empty() || compare_apk_versions(available, installed) <= 0) return std::vector<SoftwareUpdate>{};
	return std::vector<SoftwareUpdate>{{"nanokvm", installed, available}};
}

ChannelStatus image_channel()
{
	ChannelStatus status;
	status.channel = gostr::trim_space(files::read(channel_path).value_or(""));
	if (status.channel != "stable" && status.channel != "beta")
		status.channel = prerelease(image_release(installed_version())) ? "beta" : "stable";
	status.available = status.image = true;
	return status;
}

Error set_image_channel(const std::string &channel) { return write_atomic(channel_path, channel + "\n", 0644); }

std::string image_failure()
{
	const auto words = gostr::fields(files::read(update_result).value_or(""));
	if (words.size() != 2 || words[0] != "failed") return "";
	return "NanoKVM OS " + words[1] + " did not start properly. The device returned to the previous version.";
}

Error extract_image(const fs::path &bundle, const fs::path &dir, const fs::path &keys, std::string &version)
{
	std::error_code ec;
	const auto size = fs::file_size(bundle, ec);
	if (ec || size == 0 || size % 512 || size > max_offline_bytes) return "invalid update size";
	if (!detail::enough_space(dir, size + (16ULL << 20))) return "not enough free storage to unpack the update";
	std::ifstream in(bundle, std::ios::binary);
	std::map<std::string, std::string> hashes;
	std::string sums, signature;
	for (;;) {
		std::string name;
		std::uint64_t length = 0;
		if (auto e = detail::next_member(in, size, name, length); !e.empty()) return e;
		if (name.empty()) break;
		if (name == "SHA256SUMS" || name == "SHA256SUMS.sig") {
			auto &dest = name == "SHA256SUMS" ? sums : signature;
			if (!dest.empty() || length > 4096) return "invalid update signature files";
			dest.resize(length);
			if (!in.read(dest.data(), static_cast<std::streamsize>(length))) return "truncated update signature files";
		} else {
			if (std::find(members.begin(), members.end(), name) == members.end() || hashes.contains(name))
				return "this file is not an update of the NanoKVM Pro";
			if (auto e = detail::unpack_member(in, dir / name, length, hashes[name]); !e.empty()) return e;
		}
		if (auto e = detail::skip_padding(in, length); !e.empty()) return e;
	}
	// The order of the checksums is the release's; each member has one, and there are no others.
	std::size_t listed = 0;
	for (const auto &line : gostr::split(gostr::trim_space(sums), "\n")) {
		auto it = line.size() > 66 ? hashes.find(line.substr(66)) : hashes.end();
		if (it == hashes.end() || line != it->second + "  " + it->first) return "update checksum verification failed";
		listed++;
	}
	if (hashes.size() != members.size() || listed != hashes.size()) return "incomplete update";
	if (!detail::verify_signature(keys, sums, signature)) return "update signature verification failed";
	const auto release = gostr::split(files::read((dir / "release").string()).value_or(""), "\n");
	if (release.size() != 3 || release[0] != "nanokvm-pro 1" || image_release(release[1]).empty())
		return "this update needs a newer NanoKVM OS or another device";
	version = release[1];
	return {};
}

Error run_image(const std::string &action)
{
	ApkStatus s;
	if (action == "check") {
		if (auto e = check_updates(true); !e.empty()) return e;
		s.state = "up-to-date";
		const auto notice = get_notice();
		for (const auto &u : *notice.updates) {
			s.state = "ready";
			s.upgrades = u.name + "-" + u.installed + " < " + u.available;
		}
		return save_apk_status(s);
	}
	if (action != "install" && action != "offline") return "invalid package operation";
	struct Cleanup {
		~Cleanup() { std::error_code ec; fs::remove_all(offline_directory(), ec); }
	} cleanup;
	if (!pending_version().empty()) return "an update is waiting; restart the device first";
	if (action == "install")
		if (auto e = download(); !e.empty()) return e;
	if (auto e = install_bundle(); !e.empty()) return e;
	s.state = "installed";
	return save_apk_status(s);
}

} // namespace nkos::osupdate
