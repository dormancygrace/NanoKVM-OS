// The settings directory: the move from /etc/kvm, the copies at other places, backup, restore and reset.
#include "check.hpp"
#include "common/fs.hpp"
#include "config/config.hpp"
#include "config/yaml.hpp"
#include "recovery/recovery.hpp"
#include "recovery/yaml_edit.hpp"

#include <cerrno>
#include <filesystem>
#include <fstream>
#include <pthread.h>
#include <sys/syscall.h>
#include <unistd.h>

using namespace nkos::recovery;
namespace stdfs = std::filesystem;

// A directory whose next syncs fail, and how many of them.
static std::string unsynced;
static int sync_errors;

extern "C" int fsync(int fd)
{
	std::error_code ec;
	if (sync_errors > 0 && stdfs::read_symlink("/proc/self/fd/" + std::to_string(fd), ec) == unsynced) {
		sync_errors--;
		errno = EIO;
		return -1;
	}
	return static_cast<int>(::syscall(SYS_fsync, fd));
}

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
	put("usr/share/nanokvm/first-settings", "ssh_stop\nmdns_disabled\nusb/usb.dev\nusb/usb.disk0\n");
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
	put("etc/kvm/sign-ins.json", "{}");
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
	CHECK(nkos::config::settings_path("/etc/kvm/server.crt") == nkos::config::default_cert_file, "in the server.yaml of earlier releases");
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

	// The mount point of the settings after a package update: a link to the former directory until the next start.
	Engine image = e;
	image.root = root + "/image";
	put("image/etc/kvm/cron/crontabs/root", "image\n");
	stdfs::create_directory_symlink("kvm", image.root + "/etc/nkos");
	CHECK(image.layout(true).empty() && !stdfs::is_symlink(image.root + "/etc/nkos") && stdfs::read_symlink(image.root + "/etc/kvm") == "nkos");
	CHECK(get("image/etc/nkos/cron/crontabs/root") == "image\n");

	// The program of acme.sh moves to another file system as well, with its modes.
	const std::string other = "/dev/shm/recovery_test." + std::to_string(::getpid());
	stdfs::create_directories(other);
	put("image/etc/nkos/acme/bin/dnsapi/dns.sh", "hook");
	stdfs::permissions(image.root + "/etc/nkos/acme/bin/dnsapi/dns.sh", stdfs::perms::owner_all);
	stdfs::create_directories(image.root + "/var/lib/nanokvm");
	stdfs::create_directory_symlink(other, image.root + "/var/lib/nanokvm/acme");
	CHECK(image.layout(true).empty() && get("image/var/lib/nanokvm/acme/bin/dnsapi/dns.sh") == "hook");
	CHECK(stdfs::status(other + "/bin/dnsapi/dns.sh").permissions() == stdfs::perms::owner_all);
	CHECK(!stdfs::exists(image.root + "/etc/nkos/acme/bin") && !stdfs::exists(other + "/bin.staging"));
	stdfs::remove_all(other);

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
	CHECK(get("etc/nkos/sign-ins.json") == "{}");
	for (const auto &f : *backup->files) CHECK(f.path != "etc/nkos/.jwt_secret" && f.path != "etc/nkos/sign-ins.json");

	put("etc/nkos/web-title", "Other\n");
	put("etc/nkos/later-setting", "1\n");
	put("boot/eth.nodhcp", "198.51.100.1/24\n");
	put("etc/shadow", "root:$new:1::::::\n");
	CHECK(apply(e, &*opened, {"restore", "device"}).empty());
	CHECK(get("etc/nkos/web-title") == "Rack\n" && get("etc/nkos/later-setting") == "-" && get("boot/eth.nodhcp") == "192.0.2.5/24\n");
	CHECK(get("etc/shadow") == "root:$hash:1::::::\n" && get("etc/nkos/.jwt_secret") == "-" && get("etc/nkos/sign-ins.json") == "-");

	// Another device takes the title, not the network, and an archive names only what belongs in the directory.
	put("boot/eth.nodhcp", "198.51.100.1/24\n");
	CHECK(apply(e, &*opened, {"restore", "migrate"}).empty() && get("boot/eth.nodhcp") == "198.51.100.1/24\n");
	for (const char *bad : {"etc/passwd", "etc/nkos/../passwd", "etc/nkos/system/etc/passwd", "etc/nkos/.jwt_secret", "etc/nkos/sign-ins.json"}) {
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
	put("etc/nkos/mouse-jiggler.json", "{}\n");
	put("etc/nkos/atx", "on\n");
	error = apply(e, &old, {"restore", "device"});
	CHECK(error.empty(), error);
	CHECK(get("etc/nkos/web-title") == "Old\n" && get("etc/nkos/wifi.ssid") == "card" && get("kvmapp/kvm/fps") == "30");
	CHECK(get("boot/eth.nodhcp") == "203.0.113.1/24\n" && get("etc/shadow") == "root:$old:1::::::\n");
	CHECK(get("etc/nkos/kvm-switch.json") == "{}\n" && get("etc/nkos/rtsp.json") == "{}\n" && get("etc/nkos/atx") == "-");
	CHECK(get("etc/nkos/mouse-jiggler.json") == "{}\n", "5.4.0 had no schedule");
	old.files->push_back({"etc/kvm/mouse-jiggler.json", "{\"x\":1}\n", 0600});
	CHECK(apply(e, &old, {"restore", "device"}).empty() && get("etc/nkos/mouse-jiggler.json") == "{\"x\":1}\n");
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
	Error large;
	CHECK(!e.snapshot(large) && large.find("too-large is larger than 512 KiB") != std::string::npos, large);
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
	CHECK(get("etc/nkos/mdns_disabled").empty() && get("etc/nkos/usb/usb.disk0").empty(), "as a new installation");
	CHECK(!stdfs::exists(root + "/var/lib/nanokvm-recovery/push"));
}

// The disk fails while a restore takes the place of the settings, or while it writes them elsewhere.
void test_disk_errors()
{
	const Engine e = device(root);
	const auto nothing = [](const auto &) { return Error(); };
	const auto kept = [](const char *address) {
		return get("etc/nkos/web-title") == "Current\n" && get("boot/eth.nodhcp") == address && get("etc/nkos/system/boot/eth.nodhcp") == address;
	};
	const std::string now = "192.0.2.20/24\n", etc = stdfs::canonical(root + "/etc"), boot = stdfs::canonical(root + "/boot");
	Error error;
	const auto backup = e.snapshot(error);
	CHECK(backup.has_value(), error);
	if (!backup) return;
	put("etc/nkos/web-title", "Current\n");
	put("boot/eth.nodhcp", now);
	put("boot/hostname", "desk\n");
	Plan plan;
	Preview preview;
	const auto stage = [&] {
		CHECK(e.sync().empty() && e.prepare(&*backup, {"restore", "device"}, plan, preview, error) && e.stage(plan).empty(), error);
	};

	// One error, after both renames and at another place.
	for (const auto &place : {etc, boot}) {
		stage();
		unsynced = place, sync_errors = 1;
		error = e.resume(nothing);
		CHECK(error.empty() && sync_errors == 0, error);
		CHECK(e.status().state == "failed" && e.status().message.starts_with("Settings restored") && kept(now.c_str()), place);
		CHECK(!stdfs::exists(root + "/etc/nkos.old") && !stdfs::exists(root + "/etc/nkos.next"));
		CHECK(!stdfs::exists(root + "/var/lib/nanokvm-recovery/push") && e.sync().empty() && kept(now.c_str()));
	}

	// The way back fails too: the plan stays, and the next boot goes on with the way back.
	for (const auto &place : {etc, boot}) {
		stage();
		unsynced = place, sync_errors = 1000;
		CHECK(!e.resume(nothing).empty() && e.pending(), place);
		sync_errors = 0;
		// Something still running saves the settings before the restart.
		CHECK(e.sync().empty());
		CHECK(e.start().empty() && e.resume(nothing).empty() && e.status().state == "failed" && !e.pending() && kept(now.c_str()), place);
	}

	// Power lost on the way back, before and after the previous directory is in place again.
	for (const bool after : {false, true}) {
		stage();
		plan.started = true;
		plan.undo = "no";
		stdfs::remove(root + "/" + pending_path);
		CHECK(e.stage(plan).empty());
		stdfs::copy(root + "/etc/nkos", root + (after ? "/etc/nkos.next" : "/etc/nkos.old"), stdfs::copy_options::recursive);
		put(after ? "etc/nkos.next/web-title" : "etc/nkos/web-title", "Rack\n");
		if (after) put("var/lib/nanokvm-recovery/push", "");
		put("boot/eth.nodhcp", "192.0.2.5/24\n");
		CHECK(e.resume(nothing).empty() && e.status().state == "failed" && kept(now.c_str()));
	}

	// Only the place that failed waits for the directory; a later change of another one counts.
	put("var/lib/nanokvm-recovery/push", "");
	put("etc/nkos/system/boot/eth.nodhcp", "192.0.2.21/24\n");
	unsynced = boot, sync_errors = 1;
	CHECK(!e.sync().empty() && get("var/lib/nanokvm-recovery/push") == "boot/eth.nodhcp\n");
	put("boot/eth.nodhcp", "192.0.2.5/24\n");
	put("etc/hostname", "rack\n");
	CHECK(e.sync().empty() && kept("192.0.2.21/24\n") && get("etc/nkos/system/etc/hostname") == "rack\n");
	CHECK(!stdfs::exists(root + "/var/lib/nanokvm-recovery/push"));

	// A reset stands, and the next start finishes what it could not write.
	stage();
	stdfs::remove(root + "/" + pending_path);
	CHECK(e.prepare(nullptr, {"reset", "", false, true}, plan, preview, error) && e.stage(plan).empty());
	unsynced = boot, sync_errors = 1000;
	CHECK(e.resume(nothing).empty() && e.status().state == "failed" && get("etc/nkos/web-title") == "-");
	sync_errors = 0;
	CHECK(e.sync().empty() && get("boot/eth.nodhcp") == "-" && get("etc/nkos/system/boot/eth.nodhcp") == "-");
}

// How the server reads a server.yaml it did not write: an error, whatever is wrong with it.
void test_server_yaml()
{
	const std::string ports = "port:\n    http: 80\n    https: 443\n";
	auto repeat = [](std::string_view s, int n) {
		std::string out;
		for (int i = 0; i < n; i++) out += s;
		return out;
	};
	auto refused = [&](const std::string &text) {
		std::string parse_error, reset_error;
		const bool parsed = nkos::yaml::parse(text, parse_error).has_value();
		return !parsed && !parse_error.empty() && !yamledit::valid_ports(text) &&
		       !yamledit::reset_web_settings(text, reset_error) && !reset_error.empty() &&
		       !yamledit::redact(text, [](std::string_view) { return false; });
	};
	CHECK(yamledit::valid_ports(ports));
	CHECK(yamledit::valid_ports("%YAML 1.2\n---\n" + ports + "turn: {turnAddr: \"\"}\n"));
	CHECK(yamledit::valid_ports("web: &web 80\nport: {http: *web, https: 443}\nsecurity: &s {a: [1, 2]}\nother: {<<: *s}\n"));
	CHECK(yamledit::valid_ports(ports + "a: " + repeat("[", 60) + repeat("]", 60) + "\n"));
	CHECK(refused("port: {http: " + repeat("!a ", 40) + "80, https: 443}\n"), "many tags");
	CHECK(refused("port: {http: " + repeat("&a ", 40) + "80, https: 443}\n"), "many anchors");
	CHECK(refused(ports + "a: b\rc: [\n"), "a lone carriage return");
	CHECK(refused(ports + "a: {b: c\n"), "an open mapping");

	// On a thread with the stack that musl gives one.
	auto deep = [&] {
		CHECK(refused(ports + "a: " + repeat("[", 5000) + repeat("]", 5000) + "\n"), "sequences");
		CHECK(refused(ports + "a: " + repeat("{b: ", 5000) + "1" + repeat("}", 5000) + "\n"), "mappings");
		std::string block, chain = "a0: &a0 {x: 1}\n";
		for (int i = 0; i < 2000; i++) {
			block += repeat(" ", i) + "a:\n";
			chain += "a" + std::to_string(i + 1) + ": &a" + std::to_string(i + 1) + " {x: *a" + std::to_string(i) + "}\n";
		}
		CHECK(refused(ports + block + repeat(" ", 2000) + "b: 1\n"), "a block");
		CHECK(refused(ports + chain), "aliases");
		std::string error;
		CHECK(!nkos::yaml::parse(ports + repeat("a.", 100000) + "b: 1\n", error) && !error.empty(), "a dotted key");
	};
	pthread_attr_t attributes;
	pthread_attr_init(&attributes);
	pthread_attr_setstacksize(&attributes, 128 << 10);
	pthread_t thread;
	CHECK(pthread_create(&thread, &attributes, [](void *f) -> void * { return (*static_cast<decltype(deep) *>(f))(), nullptr; }, &deep) == 0);
	pthread_join(thread, nullptr);
	pthread_attr_destroy(&attributes);
}

} // namespace

int main(int, char **argv)
{
	root = std::string(argv[1]) + "/recovery";
	test_layout_and_copies();
	test_backup_and_restore();
	test_reset();
	test_disk_errors();
	test_server_yaml();
	return finish("recovery_test");
}
