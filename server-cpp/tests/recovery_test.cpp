// The settings directory: the move from /etc/kvm, the copies at other places, backup, restore and reset.
#include "check.hpp"
#include "common/fs.hpp"
#include "recovery/recovery.hpp"

#include <filesystem>
#include <fstream>
#include <unistd.h>

using namespace nkos::recovery;
namespace stdfs = std::filesystem;

namespace {

using Services = std::map<std::string, bool>;

std::string root;

void put(const std::string &name, const std::string &data)
{
	stdfs::create_directories(stdfs::path(root + "/" + name).parent_path());
	std::ofstream(root + "/" + name, std::ios::binary) << data;
}

// The contents, or "-" for no file.
std::string get(const std::string &name) { return nkos::fs::read_file(root + "/" + name).value_or("-"); }

// A device of an earlier release.
Engine device(const std::string &name)
{
	root = name;
	stdfs::remove_all(root);
	put("usr/share/zoneinfo/UTC", "TZif");
	put("etc/shadow", "root:$hash:1::::::\nnut:!:1::::::\n");
	put("etc/apk/world", "nanokvm-release\ntailscale\n");
	put("etc/hostname", "kvm-1234\n");
	put("etc/init.d/tailscale", "");
	put("boot/eth.nodhcp", "192.0.2.5/24\n");
	put("etc/kvm/hw", "beta\n");
	put("etc/kvm/acme/bin/acme.sh", "program");
	put("etc/kvm/web-title", "Rack\n");
	put("etc/kvm/oled", "1\n");
	put("etc/kvm/.jwt_secret", "secret");
	put("etc/nut/nut.conf", "MODE=none\n");
	put("var/lib/nanokvm/events.jsonl", "{}\n");
	stdfs::create_directories(root + "/etc/runlevels/default");
	Engine e;
	e.root = root;
	e.version = "5.0.0";
	e.board = "beta";
	CHECK(e.start().empty());
	const auto error = e.sync();
	CHECK(error.empty(), error);
	return e;
}

Error apply(const Engine &e, const Archive *a, const Options &o)
{
	Plan plan;
	Preview preview;
	Error error;
	if (!e.prepare(a, o, plan, preview, error)) return error;
	if (error = e.stage(plan); error.empty()) error = e.resume([](const auto &) { return Error(); });
	return error.empty() && e.status().state != "complete" ? e.status().message : error;
}

void test_layout_and_copies()
{
	const Engine e = device(root);
	CHECK(stdfs::read_symlink(root + "/etc/kvm") == "nkos" && get("etc/kvm/web-title") == "Rack\n");
	CHECK(get("var/lib/nanokvm/device/hw") == "beta\n" && get("etc/nkos/hw") == "-");
	CHECK(get("var/lib/nanokvm/acme/bin/acme.sh") == "program" && !stdfs::exists(root + "/etc/nkos/acme/bin"));
	CHECK(get("etc/nkos/system/boot/eth.nodhcp") == "192.0.2.5/24\n" && get("etc/nkos/system/etc/shadow") == "$hash\n");
	CHECK(get("etc/nkos/system/etc/nut/nut.conf") == "-", "the package's default is no setting");

	// A change at either place reaches the other; when both changed, the one outside is the setting.
	put("boot/eth.nodhcp", "192.0.2.6/24\n");
	put("etc/nkos/system/etc/hostname", "desk\n");
	CHECK(e.sync().empty() && get("etc/nkos/system/boot/eth.nodhcp") == "192.0.2.6/24\n" && get("etc/hostname") == "desk\n");
	put("boot/eth.nodhcp", "192.0.2.7/24\n");
	put("etc/nkos/system/boot/eth.nodhcp", "192.0.2.8/24\n");
	CHECK(e.sync().empty() && get("etc/nkos/system/boot/eth.nodhcp") == "192.0.2.7/24\n");
	stdfs::remove(root + "/boot/eth.nodhcp");
	CHECK(e.sync().empty() && get("etc/nkos/system/boot/eth.nodhcp") == "-");
	put("etc/nkos/system/etc/runlevels/default/tailscale", "on\n");
	put("etc/nkos/system/etc/runlevels/default/snmpd", "on\n");
	CHECK(e.sync().empty() && stdfs::is_symlink(root + "/etc/runlevels/default/tailscale"));
	CHECK((e.changed_services() == Services{{"tailscale", true}}) && e.changed_services().empty());
	CHECK(e.sync().empty() && get("etc/nkos/system/etc/runlevels/default/snmpd") == "on\n", "a service not installed yet stays wanted");

	// A volume in fstab that is not mounted does not lose its settings.
	put("etc/nkos/system/boot/hostname", "desk\n");
	CHECK(e.sync().empty() && get("boot/hostname") == "desk\n");
	put("etc/fstab", "/dev/mmcblk0p1 /boot vfat noauto 0 0\n");
	stdfs::remove(root + "/boot/hostname");
	CHECK(e.sync().empty() && get("etc/nkos/system/boot/hostname") == "desk\n");

	// A new system image that kept the directory takes everything from it.
	stdfs::remove_all(root + "/var/lib/nanokvm-recovery");
	put("etc/hostname", "image\n");
	CHECK(e.sync().empty() && get("etc/hostname") == "desk\n");
}

void test_backup_and_restore()
{
	const Engine e = device(root);
	Error error;
	const auto backup = e.snapshot(error);
	CHECK(backup && backup->format == 2, error);
	if (!backup) return;
	const auto plain = seal_plain(*backup, error);
	const auto opened = open(plain.value_or(""), "", error);
	CHECK(opened && opened->files->size() == backup->files->size(), error);
	for (const auto &f : *backup->files) CHECK(f.path != "etc/nkos/.jwt_secret");

	put("etc/nkos/web-title", "Other\n");
	put("etc/nkos/later-setting", "1\n");
	put("boot/eth.nodhcp", "198.51.100.1/24\n");
	put("etc/shadow", "root:$new:1::::::\n");
	CHECK(apply(e, &*opened, {"restore", "device"}).empty());
	CHECK(get("etc/nkos/web-title") == "Rack\n" && get("etc/nkos/later-setting") == "-" && get("boot/eth.nodhcp") == "192.0.2.5/24\n");
	CHECK(get("etc/shadow") == "root:$hash:1::::::\n" && get("etc/nkos/.jwt_secret") == "-");

	// Another device takes the title, not the network, and an archive names only what belongs in the directory.
	put("boot/eth.nodhcp", "198.51.100.1/24\n");
	CHECK(apply(e, &*opened, {"restore", "migrate"}).empty() && get("boot/eth.nodhcp") == "198.51.100.1/24\n");
	for (const char *bad : {"etc/passwd", "etc/nkos/../passwd", "etc/nkos/system/etc/passwd", "etc/nkos/.jwt_secret"}) {
		Archive a = *backup;
		a.files->push_back({bad, "x", 0600});
		CHECK(!validate(a).empty(), bad);
	}

	// A backup of an earlier release: its files go to their new places, and what it could not hold stays.
	Archive old{.format = 1, .version = "4.2.1", .board = "beta", .created = "2026-01-01T00:00:00Z"};
	old.files = std::vector<File>{{"boot/eth.nodhcp", "203.0.113.1/24\n", 0600}, {"boot/wifi.ssid", "card", 0600}, {"etc/kvm/web-title", "Old\n", 0600},
	                              {"etc/kvm/wifi.ssid", "stored", 0600}, {"kvmapp/kvm/fps", "30", 0600}, {"kvmapp/kvm/ap.pass", "x", 0600}};
	old.root_hash = "$old";
	put("etc/nkos/kvm-switch.json", "{}\n");
	put("etc/nkos/rtsp.json", "{}\n");
	put("etc/nkos/atx", "on\n");
	error = apply(e, &old, {"restore", "device"});
	CHECK(error.empty(), error);
	CHECK(get("etc/nkos/web-title") == "Old\n" && get("etc/nkos/wifi.ssid") == "card" && get("kvmapp/kvm/fps") == "30");
	CHECK(get("boot/eth.nodhcp") == "203.0.113.1/24\n" && get("etc/shadow") == "root:$old:1::::::\n");
	CHECK(get("etc/nkos/kvm-switch.json") == "{}\n" && get("etc/nkos/rtsp.json") == "{}\n" && get("etc/nkos/atx") == "-");
	old.files->push_back({"var/lib/tailscale/tailscaled.state", "{}", 0600});
	Plan plan;
	Preview preview;
	CHECK(e.prepare(&old, {"restore", "device"}, plan, preview, error) && preview.skipped.size() == 1 && preview.skipped[0] == "etc/runlevels/default/tailscale");
	old.files->push_back({"etc/kvm/kvm-switch.json", "{}", 0600});
	CHECK(!validate(old).empty(), "format 1 holds what it held");
}

void test_reset()
{
	const std::string task = "# nanokvm-task {}\n5 4 * * * /usr/libexec/nanokvm/run-task t12345678\n";
	Engine e = device(root);
	put("etc/nkos/pwd", "accounts");
	put("etc/nkos/too-large", std::string(max_file + 1, 'x'));
	put("etc/nkos/cron/crontabs/root", "0 1 * * * mine\n" + task);
	CHECK(apply(e, nullptr, {"reset", "", true, true}).empty());
	CHECK(get("etc/nkos/pwd") == "accounts" && get("etc/nkos/web-title") == "-" && get("etc/nkos/too-large") == "-" && get("etc/nkos/oled") == "1\n");
	CHECK(get("boot/eth.nodhcp") == "-" && get("etc/shadow").starts_with("root:$hash:") && get("etc/nkos/cron/crontabs/root") == "0 1 * * * mine\n");
	CHECK(get("var/lib/nanokvm/events.jsonl") == "-" && get("var/lib/nanokvm/device/hw") == "beta\n" && get("etc/nkos/ssh_stop") == "-");
	CHECK(apply(e, nullptr, {"reset", "", false, false}).empty());
	CHECK(get("etc/nkos/pwd") == "-" && get("etc/shadow").starts_with("root:!:") && get("etc/nkos/ssh_stop").empty());
	CHECK(get("etc/nkos.old/pwd") == "accounts", "the earlier settings stay until the server runs");

	// A package that cannot be removed leaves the settings as they were.
	put("etc/nkos/web-title", "Rack\n");
	Plan plan;
	Preview preview;
	Error error;
	CHECK(e.prepare(nullptr, {"reset", "", false, false}, plan, preview, error) && e.stage(plan).empty());
	CHECK(e.resume([](const auto &names) { return Error(names.size() == 1 && names[0] == "tailscale" ? "no" : ""); }).empty());
	CHECK(e.status().state == "failed" && get("etc/nkos/web-title") == "Rack\n" && !e.pending());

	// Power lost between the two renames, and after them.
	for (const bool after : {false, true}) {
		put("etc/nkos/web-title", "Rack\n");
		put("boot/eth.nodhcp", "192.0.2.5/24\n");
		CHECK(e.prepare(nullptr, {"reset", "", false, true}, plan, preview, error));
		plan.started = true;
		CHECK(e.sync().empty() && e.stage(plan).empty());
		stdfs::remove_all(root + "/etc/nkos.old");
		stdfs::rename(root + "/etc/nkos", root + "/etc/nkos.old");
		put(after ? "etc/nkos/ssh_stop" : "etc/nkos.next/ssh_stop", "");
		CHECK(e.start().empty() && e.resume([](const auto &) { return Error(); }).empty());
		CHECK(e.status().state == "complete" && get("etc/nkos/web-title") == "-" && get("boot/eth.nodhcp") == "-" && get("etc/nkos/ssh_stop").empty());
	}

	// A plan of another release is given up.
	put("var/lib/nanokvm-recovery/pending.json", R"({"started":false,"options":{"action":"reset","keepUsers":true,"keepApps":true},"changes":[]})");
	CHECK(e.resume([](const auto &) { return Error(); }).empty() && e.status().state == "failed" && !e.pending());

	// The directory renamed or deleted, as the emergency system does, is a reset.
	for (const bool renamed : {true, false}) {
		put("boot/eth.nodhcp", "192.0.2.9/24\n");
		put("etc/nkos/system/etc/runlevels/default/tailscale", "on\n");
		put("etc/nkos/oled", "1\n");
		CHECK(e.sync().empty());
		stdfs::remove_all(root + "/etc/nkos.old");
		if (renamed) stdfs::rename(root + "/etc/nkos", root + "/etc/nkos.old");
		else stdfs::remove_all(root + "/etc/nkos");
		CHECK(e.start().empty() && e.sync().empty());
		CHECK(get("etc/nkos/oled") == (renamed ? "1\n" : "-") && (e.changed_services() == Services{{"tailscale", false}}));
	}
	CHECK(get("boot/eth.nodhcp") == "-" && get("etc/nkos/ssh_stop").empty() && get("etc/hostname") == "nanokvm\n");
	CHECK(!stdfs::exists(root + "/var/lib/nanokvm-recovery/push"));
}

} // namespace

int main(int, char **argv)
{
	root = std::string(argv[1]) + "/recovery";
	test_layout_and_copies();
	test_backup_and_restore();
	test_reset();
	return finish("recovery_test");
}
