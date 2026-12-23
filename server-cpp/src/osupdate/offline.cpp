// An offline release is an uncompressed USTAR of one signed repository and its
// signed inventory. Only flat regular files can be materialized in the private
// staging directory. Authenticate every byte before running the APK solver.
#include "osupdate/internal.hpp"

#include "osupdate/files.hpp"
#include "osupdate/gostr.hpp"

#include <openssl/evp.h>
#include <openssl/pem.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sys/statvfs.h>

namespace nkos::osupdate {
namespace fs = std::filesystem;
using Digest = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;

namespace {

bool zero(std::string_view data) { return data.find_first_not_of('\0') == data.npos; }

bool tar_number(std::string_view field, std::uint64_t &out)
{
	auto first = field.find_first_not_of(' ');
	if (first == field.npos) return false;
	field.remove_prefix(first);
	auto n = field.find_first_not_of("01234567");
	if (!n || n == field.npos || field.substr(n).find_first_not_of(std::string_view("\0 ", 2)) != field.npos) return false;
	return std::from_chars(field.data(), field.data() + n, out, 8).ec == std::errc{};
}

} // namespace

namespace detail {

bool enough_space(const fs::path &where, std::uintmax_t bytes)
{
	struct statvfs st{};
	return ::statvfs(where.c_str(), &st) == 0 && st.f_bavail * std::uint64_t(st.f_frsize) >= bytes;
}

bool verify_signature(const fs::path &keys, const std::string &sums, const std::string &signature)
{
	std::error_code ec;
	for (fs::directory_iterator it(keys, ec), end; !ec && it != end; it.increment(ec)) {
		auto name = it->path().filename().string();
		if (!name.starts_with("nkos-release-ec-") || !name.ends_with(".pub")) continue;
		std::unique_ptr<BIO, decltype(&BIO_free)> file(BIO_new_file(it->path().c_str(), "r"), BIO_free);
		if (!file) continue;
		std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(PEM_read_bio_PUBKEY(file.get(), nullptr, nullptr, nullptr), EVP_PKEY_free);
		Digest ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
		if (key && EVP_PKEY_is_a(key.get(), "EC") && ctx &&
		    EVP_DigestVerifyInit(ctx.get(), nullptr, EVP_sha256(), nullptr, key.get()) == 1 &&
		    EVP_DigestVerify(ctx.get(), reinterpret_cast<const unsigned char *>(signature.data()), signature.size(),
		                     reinterpret_cast<const unsigned char *>(sums.data()), sums.size()) == 1) return true;
	}
	return false;
}

Error next_member(std::ifstream &in, std::uint64_t size, std::string &name, std::uint64_t &length)
{
	std::array<char, 65536> buf{};
	std::array<char, 512> header{};
	name.clear();
	if (!in.read(header.data(), header.size())) return "incomplete offline release";
	std::string_view h(header.data(), header.size());
	if (zero(h)) {
		// POSIX tar ends with two zero blocks; optional record padding must also be zero.
		if (!in.read(header.data(), header.size()) || !zero(h)) return "invalid offline archive trailer";
		while (in.read(buf.data(), buf.size()) || in.gcount()) {
			if (!zero({buf.data(), static_cast<std::size_t>(in.gcount())})) return "unexpected data after offline archive";
		}
		return in.eof() ? "" : "incomplete offline release";
	}
	std::uint64_t check = 0;
	unsigned sum = 0;
	for (unsigned char c : h) sum += c;
	for (unsigned char c : h.substr(148, 8)) sum -= c;
	if (h.substr(257, 8) != std::string_view("ustar\0" "00", 8) || h[156] != '0' ||
	    !zero(h.substr(157, 100)) || !zero(h.substr(345, 155)) || !tar_number(h.substr(124, 12), length) ||
	    length == 0 || length > size || !tar_number(h.substr(148, 8), check) || check != sum + 8 * ' ')
		return "invalid offline archive header";
	auto name_field = h.substr(0, 100);
	auto count = name_field.find('\0');
	if (count == 0 || (count != name_field.npos && !zero(name_field.substr(count)))) return "invalid offline archive filename";
	name = name_field.substr(0, count);
	return {};
}

Error unpack_member(std::ifstream &in, const fs::path &path, std::uint64_t length, std::string &hash)
{
	std::array<char, 65536> buf{};
	Digest digest(EVP_MD_CTX_new(), EVP_MD_CTX_free);
	if (!digest || EVP_DigestInit_ex(digest.get(), EVP_sha256(), nullptr) != 1) return "cannot initialize SHA-256";
	std::ofstream out(path, std::ios::binary);
	for (auto left = length; left;) {
		auto n = std::min<std::uint64_t>(left, buf.size());
		if (!in.read(buf.data(), n) || !out.write(buf.data(), n)) return "cannot unpack offline repository";
		if (EVP_DigestUpdate(digest.get(), buf.data(), n) != 1) return "cannot hash offline package";
		left -= n;
	}
	out.close();
	unsigned char bytes[32];
	if (!out || EVP_DigestFinal_ex(digest.get(), bytes, nullptr) != 1) return "cannot finish offline package";
	static constexpr char hex[] = "0123456789abcdef";
	hash.clear();
	for (auto c : bytes) {
		hash.push_back(hex[c >> 4]);
		hash.push_back(hex[c & 15]);
	}
	return {};
}

Error skip_padding(std::ifstream &in, std::uint64_t length)
{
	std::array<char, 512> buf{};
	const auto padding = (512 - length % 512) % 512;
	if (!in.read(buf.data(), padding) || !zero({buf.data(), static_cast<std::size_t>(padding)})) return "invalid offline archive padding";
	return {};
}

} // namespace detail

namespace {

using detail::enough_space;

Error extract_repository(const fs::path &bundle, const fs::path &repo, const fs::path &keys, std::string &release)
{
	std::error_code ec;
	auto size = fs::file_size(bundle, ec);
	if (ec || size == 0 || size % 512 || size > max_offline_bytes) return "invalid offline bundle size";
	if (!enough_space(repo, size + (16ULL << 20))) return "not enough system storage to unpack the offline update";
	std::ifstream in(bundle, std::ios::binary);
	std::map<std::string, std::string> hashes;
	std::string sums, signature;
	for (;;) {
		std::string name;
		std::uint64_t length = 0;
		if (auto e = detail::next_member(in, size, name, length); !e.empty()) return e;
		if (name.empty()) break;
		bool metadata = name == "SHA256SUMS" || name == "SHA256SUMS.sig";
		if (metadata) {
			auto &dest = name == "SHA256SUMS" ? sums : signature;
			if (!dest.empty() || length > (name == "SHA256SUMS" ? 1024 * 1024u : 80u)) return "invalid offline signature files";
			dest.resize(length);
			if (!in.read(dest.data(), dest.size())) return "truncated offline signature files";
		} else {
			if (name == "minimum-version" && length > 128) return "invalid offline minimum version";
			constexpr std::string_view state_prefix = "installed-db.";
			const bool solver_state = name.starts_with(state_prefix) && name.size() > state_prefix.size() &&
			                          name.find_first_not_of("0123456789", state_prefix.size()) == name.npos;
			const bool inventory = name == "installed-db" || solver_state;
			if (inventory && length > 256 * 1024) return "offline package inventory too large";
			if (name != "Packages.adb" && name != "minimum-version" && !inventory) {
				std::string package, version;
				if (!name.ends_with(".apk") || !detail::apk_package_version(name.substr(0, name.size() - 4), package, version) ||
				    !valid_package_name(package))
					return "unexpected offline repository file";
				if (package == "nanokvm-release") {
					if (!release.empty()) return "multiple OS releases in the offline bundle";
					release = version;
				}
			}
			if (hashes.size() >= 4096 || hashes.contains(name)) return "invalid offline package inventory";
			if (auto e = detail::unpack_member(in, repo / name, length, hashes[name]); !e.empty()) return e;
		}
		if (auto e = detail::skip_padding(in, length); !e.empty()) return e;
	}
	if (!hashes.contains("Packages.adb") || !hashes.contains("minimum-version") ||
	    !hashes.contains("installed-db") || release.empty()) return "incomplete offline release";
	std::string expected;
	for (const auto &[name, hash] : hashes) expected += hash + "  " + name + "\n";
	if (sums != expected || !detail::verify_signature(keys, sums, signature)) return "offline release checksum or signature verification failed";
	return {};
}

bool stable_os_version(std::string_view version)
{
	for (const std::string_view separator : {".", ".", "-r"}) {
		const auto n = version.find_first_not_of("0123456789");
		if (!n || n == version.npos || !version.substr(n).starts_with(separator)) return false;
		version.remove_prefix(n + separator.size());
	}
	return !version.empty() && version.find_first_not_of("0123456789") == version.npos;
}

Error validate_plan(const std::string &plan, const std::map<std::string, std::string> &installed,
                    const std::map<std::string, std::string> &expected, const std::string &to, std::vector<std::string> &packages)
{
	auto projected = installed;
	bool updates_release = false;
	for (const auto &line : gostr::split(plan, "\n")) {
		std::string action, name, change;
		if (!detail::parse_apk_step(line, action, name, change)) {
			if (detail::step_number(gostr::trim_space(line))) return "unrecognized offline package transaction";
			continue;
		}
		if (action != "Upgrading" && action != "Installing" && action != "Reinstalling" && action != "Updating pinning")
			return "offline update would " + action + " " + name + "; inspect installed packages before updating";
		packages.push_back(name);
		if (action == "Installing") projected[name] = change;
		if (action == "Upgrading") {
			const auto arrow = change.find(" -> ");
			if (arrow == change.npos) return "invalid offline APK upgrade plan";
			projected[name] = change.substr(arrow + 4);
			if (name == "nanokvm-release" && projected[name] == to) updates_release = true;
		}
	}
	if (!updates_release) return "installed package selections prevent this offline release from being applied";
	for (const auto &[name, version] : expected) {
		if (name != "nanokvm" && !name.starts_with("nanokvm-")) continue;
		auto it = projected.find(name);
		if (it != projected.end() && compare_apk_versions(it->second, version) < 0)
			return "offline update requires " + name + " " + version + " but the package plan keeps " + it->second;
	}
	return {};
}

} // namespace

Error offline_eligibility(const std::string &installed, const std::string &minimum, const std::string &target, const ChannelStatus &channel)
{
	if (!channel.offline_available() || !stable_os_version(installed) || !stable_os_version(target))
		return "Offline updates require Stable releases on the Stable channel";
	if (!stable_os_version(minimum) || compare_apk_versions(minimum, "5.0.0-r0") < 0 ||
	    compare_apk_versions(minimum, target) >= 0) return "invalid offline minimum version";
	if (compare_apk_versions(installed, minimum) < 0)
		return "This offline update requires NanoKVM OS " + minimum + " or newer; installed: " + installed;
	if (compare_apk_versions(installed, target) >= 0) return "the offline release must be newer than the installed release";
	return {};
}

Error run_offline()
{
	struct Cleanup {
		~Cleanup() { std::error_code ec; fs::remove_all(offline_directory(), ec); }
	} cleanup;
	auto repo = fs::path(offline_directory()) / "repo";
	if (::mkdir(repo.c_str(), 0700) != 0) return "cannot create the offline package repository";
	std::string target;
	if (auto e = extract_repository(offline_bundle(), repo, "/etc/apk/keys", target); !e.empty()) return e;
	if (::unlink(offline_bundle().c_str()) != 0) return "cannot release offline upload storage";
	Error e;
	auto versions = installed_versions(e);
	if (!versions) return e;
	auto current = versions->find("nanokvm-release");
	auto minimum = files::read((repo / "minimum-version").string());
	if (!minimum || !minimum->ends_with('\n')) return "invalid offline minimum version";
	minimum->pop_back();
	if (auto err = offline_eligibility(current == versions->end() ? "" : current->second, *minimum, target, get_channel()); !err.empty())
		return err;

	apkrun::Cmd cmd;
	cmd.path = apk_executable;
	cmd.args = {"--no-network", "--no-cache", "--repositories-file=/dev/null", "--repository=" + (repo / "Packages.adb").string(),
	            "upgrade", "--no-self-upgrade"};
	// Eligibility above requires an installed nanokvm-release, so this never
	// degenerates into an unscoped upgrade of all available Alpine packages.
	for (const auto &[name, version] : *versions)
		if (name == "nanokvm" || name.starts_with("nanokvm-")) cmd.args.push_back(name);
	cmd.args.push_back("--simulate");
	cmd.deadline = apkrun::Clock::now() + std::chrono::minutes(30);
	auto plan = apkrun::output_split(cmd);
	if (!plan.ok) return "offline APK dependency check failed: " + gostr::trim_space(plan.stderr_output);
	std::vector<std::string> packages;
	const auto expected = parse_installed_db(files::read((repo / "installed-db").string()).value_or(""));
	auto release = expected.find("nanokvm-release");
	if (release == expected.end() || release->second != target) return "offline target package inventory mismatch";
	if (auto err = validate_plan(plan.output, *versions, expected, target, packages); !err.empty()) return err;

	// Bound peak storage conservatively: allow all selected new files and 16 MiB for
	// package metadata, before relying on space freed by replacing an older file.
	auto query = cmd;
	query.args.resize(4); // the same private, network-disabled repository
	query.args.insert(query.args.end(), {"query", "--from=repositories", "--fields=installed-size", "--format=default"});
	query.args.insert(query.args.end(), packages.begin(), packages.end());
	auto sizes = apkrun::output_split(query);
	if (!sizes.ok) return "cannot check offline package storage requirements: " + gostr::trim_space(sizes.stderr_output);
	std::uint64_t required = 16ULL << 20;
	for (const auto &line : gostr::split(sizes.output, "\n")) {
		if (line.empty()) continue; // virtual packages have no installed-size field
		constexpr std::string_view prefix = "Installed-Size: ";
		std::uint64_t bytes;
		if (!line.starts_with(prefix)) return "invalid offline package size";
		auto end = line.data() + line.size();
		auto parsed = std::from_chars(line.data() + prefix.size(), end, bytes);
		if (parsed.ec != std::errc{} || parsed.ptr != end || bytes > UINT64_MAX - required) return "invalid offline package size";
		required += bytes;
	}
	if (!enough_space(offline_directory(), required)) return "not enough system storage for the selected offline packages";
	cmd.args.pop_back();
	auto r = apkrun::run(cmd);
	if (!r.ok) return "offline APK transaction failed: " + r.error;
	versions = installed_versions(e);
	if (!versions || (*versions)["nanokvm-release"] != target) return "the offline transaction did not install the selected release";
	return {};
}

} // namespace nkos::osupdate
