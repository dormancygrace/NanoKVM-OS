// Copying, moving and deleting on the file page between two folders that stand for /data and the memory card: nothing
// is replaced, no link is followed, an image in a virtual drive stays, and a move removes only what it copied. Also the
// card itself: its partition table, a virtual drive that has it, and an image written to it.
#include "check.hpp"
#include "storage/card.hpp"
#include "storage/card_copies.hpp"
#include "storage/card_image.hpp"
#include "storage/data_files.hpp"
#include "system/storage_health.hpp"

#include <chrono>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>

// Once, at the next flush: a change in the middle of a job.
static std::function<void()> on_sync;
extern "C" int fsync(int fd)
{
	if (auto change = std::exchange(on_sync, nullptr)) change();
	return static_cast<int>(::syscall(SYS_fsync, fd));
}

using namespace nkos::storage;
using namespace nkos::storage::files;
namespace fs = std::filesystem;

namespace {

fs::path data, sd;

void put(const fs::path &path, const std::string &text)
{
	fs::create_directories(path.parent_path());
	std::ofstream(path, std::ios::binary) << text;
}

std::string get(const fs::path &path)
{
	std::ifstream in(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(in), {}};
}

// The job's result.
std::string run(Operation operation, std::vector<std::string> names, Where folder = {}, Place from = Place::data)
{
	Job job{operation, {}, folder};
	for (const auto &name : names) job.items.push_back({from, name});
	run_job(job);
	return job_status();
}

bool ok(const std::string &status) { return status.contains("\"state\":\"done\"") && status.contains("\"failed\":0"); }
bool failed(const std::string &status, const std::string &reason) { return status.contains("\"reason\":\"" + reason + "\""); }

} // namespace

int main(int, char **argv)
{
	const fs::path root = fs::path(argv[1]) / "files";
	fs::remove_all(root);
	data = root / "data", sd = root / "card";
	fs::create_directories(data);
	fs::create_directories(sd);
	const fs::path outside = root / "outside", gadget = root / "gadget";
	put(outside / "secret", "secret");
	put(gadget / "lun.0/file", (data / "drive/used.iso").string() + "\n");
	mount_device = (gadget / "lun.0/file").string();
	usb_flags_dir = (root / "flags").string();
	root_for_check = [](Fd &fd, Place place) {
		fd.fd = ::open((place == Place::card ? sd : data).c_str(), O_PATH | O_DIRECTORY | O_CLOEXEC);
		return Failure{};
	};
	put(data / "drive/used.iso", "used");
	put(data / "a/one", std::string(3 << 20, '1'));
	put(data / "a/b/two", "2");
	put(sd / ".nanokvm-uploads/left/over", "of a crash");

	const Where card_root{Place::card, "."};
	CHECK(ok(run(Operation::copy, {"a"}, card_root)), job_status());
	CHECK(get(sd / "a/one") == get(data / "a/one") && get(sd / "a/b/two") == "2");
	CHECK(fs::is_empty(sd / ".nanokvm-uploads"));

	put(data / "a/b/two", "new");
	CHECK(failed(run(Operation::copy, {"a"}, card_root), "exists") && get(sd / "a/b/two") == "2");
	CHECK(failed(run(Operation::move, {"a"}, card_root), "exists") && get(data / "a/b/two") == "new");
	CHECK(failed(run(Operation::move, {"a"}, {Place::data, "a/b"}), "inside") && fs::exists(data / "a/b"));

	// An image in a virtual drive stays, also below a folder; the next item goes on.
	CHECK(failed(run(Operation::move, {"drive", "a/b/two"}, card_root), "inUse"));
	CHECK(get(data / "drive/used.iso") == "used" && get(sd / "two") == "new" && !fs::exists(data / "a/b/two"));
	CHECK(failed(run(Operation::remove, {"drive"}), "inUse") && fs::exists(data / "drive/used.iso"));
	CHECK(failed(run(Operation::move, {"drive"}, {Place::data, "a"}), "inUse") && fs::exists(data / "drive"));

	// Links are not followed: neither copied nor, with a move, removed.
	fs::create_directory_symlink(outside, data / "a/link");
	CHECK(failed(run(Operation::move, {"a/link/secret"}, card_root), "io") || failed(job_status(), "missing"), job_status());
	CHECK(failed(run(Operation::move, {"a"}, {Place::card, "a"}), "partial"), job_status());
	CHECK(fs::is_symlink(data / "a/link") && !fs::exists(data / "a/one") && !fs::exists(sd / "a/a/link") && fs::exists(sd / "a/a/one"));
	CHECK(ok(run(Operation::remove, {"a"})) && !fs::exists(data / "a") && get(outside / "secret") == "secret", job_status());

	// What took the source's place during a move stays; the same bytes, as after exFAT read an entry anew, do not.
	for (const std::string text : {"theirs", "source"}) {
		put(data / "m/x", "source");
		on_sync = [&] {
			auto time = fs::last_write_time(data / "m/x");
			fs::remove(data / "m/x");
			put(data / "m/x", text);
			fs::last_write_time(data / "m/x", time);
		};
		run(Operation::move, {"m/x"}, card_root);
		CHECK(text == "source" ? ok(job_status()) && !fs::exists(data / "m/x") : failed(job_status(), "partial") && get(data / "m/x") == text, job_status());
		CHECK(get(sd / "x") == "source" && fs::remove(sd / "x"));
	}
	put(data / "m/x", "source");
	on_sync = [&] { fs::rename(data / "m", data / "renamed"); };
	CHECK(failed(run(Operation::move, {"m"}, card_root), "partial") && fs::exists(data / "renamed/x") && fs::remove_all(sd / "m"), job_status());
	fs::create_directories(data / "n");
	std::this_thread::sleep_for(std::chrono::milliseconds(20));
	on_sync = [&] { fs::remove(data / "n"), fs::create_directory(data / "n"); };
	CHECK(failed(run(Operation::move, {"n"}, card_root), "partial") && fs::exists(data / "n") && fs::remove(sd / "n"), job_status());

	// Another card in the slot after the job opened the first one. More names than are read at once.
	const fs::path first = sd, second = root / "second";
	for (const auto &card : {first, second})
		for (int i = 0; i < 600; i++) put(card / "many" / std::to_string(i), "x");
	put(first / "last", "x"), put(second / "last", "x");
	const auto usual = root_for_check;
	root_for_check = [&](Fd &fd, Place place) {
		auto f = usual(fd, place);
		sd = second;
		return f;
	};
	CHECK(ok(run(Operation::remove, {"many", "last"}, {}, Place::card)) && !fs::exists(first / "many") && !fs::exists(first / "last"), job_status());
	CHECK(fs::exists(second / "many/599") && fs::exists(second / "last"));
	root_for_check = usual, sd = first;

	// The capture settings' name at the top of /data belongs to the NanoKVM.
	put(sd / "x/sensor_cfg.ini", "x");
	CHECK(failed(run(Operation::copy, {"x/sensor_cfg.ini"}, {}, Place::card), "path") && !fs::exists(data / "sensor_cfg.ini"));

	Where where;
	for (const char *name : {"..", "a/../b", "/a", "a//b", "a.", ".nanokvm", "a/.."}) CHECK(!parse_path(name, where), name);
	CHECK(parse_path("a/b c", where) && where.name == "a/b c");

	CHECK(card::disk_name("mmcblk1") && !card::disk_name("mmcblk1p1") && !card::disk_name("mmcblk1boot0") && !card::disk_name("mmcblk"));
	// A card the computer has, then pulled out: its drive is emptied, the others stay.
	card::sys_block = (root / "sys").string();
	card::state_dir = (root / "run").string();
	for (const auto &[name, text] : {std::pair{"mmcblk0/device/type", "MMC"}, {"mmcblk1/device/type", "SD"}, {"mmcblk1/diskseq", "9"}, {"mmcblk1/size", "204800"}})
		put(root / "sys" / name, text);
	put(gadget / "lun.3/file", "/dev/mmcblk1\n");
	put(gadget / "lun.3/ro", "0");
	CHECK(card::status().state == "shared" && card::status().drive == 1);
	CHECK(card::eject().tag == "shared" && card::format(9).tag == "inUse" && card::format(8).tag == "changed");
	// Another card is in the slot already, under the same name.
	put(root / "sys/mmcblk1/diskseq", "10");
	put(gadget / "lun.3/file", "/dev/mmcblk1 (deleted)\n");
	card::watch();
	CHECK(get(gadget / "lun.3/file") == "\n" && get(gadget / "lun.0/file").contains("used.iso"));

	// An image is all there or its start is blank.
	const fs::path disk = root / "disk";
	auto write_image = [&](const std::string &image, bool on = true) {
		put(disk, std::string(4 << 20, 'o'));
		Fd fd(::open(disk.c_str(), O_RDWR | O_CLOEXEC));
		card::ImageWriter writer(fd.fd, 4 << 20, [&](std::uint64_t) { return on; });
		auto e = writer.start();
		for (std::size_t at = 0; at < image.size() && !e; at += 70001) e = writer.put(std::string_view(image).substr(at, 70001));
		return e ? e.tag : (e = writer.finish([](std::uint64_t) {})) ? e.tag : "written";
	};
	std::string image(4 << 20, 'i');
	image[5] = 'x';
	CHECK(write_image(image) == "written" && get(disk) == image);
	CHECK(write_image(image.substr(0, 5000)) == "written" && get(disk).starts_with(image.substr(0, 5000) + std::string(1000, '\0')));
	const std::string blank(1 << 20, '\0');
	CHECK(write_image(image + "i") == "imageTooLarge" && get(disk).starts_with(blank));
	CHECK(write_image(image, false) == "canceled" && get(disk).starts_with(blank) && get(disk).ends_with(blank));

	// Copies of crashes: each once, whole, and one that the user deleted on the NanoKVM stays on the card.
	const copies::Target to{(sd / "NanoKVM").string(), 1};
	const auto videos = root / "recordings", dumps = root / "dumps", there = sd / "NanoKVM/crashes";
	put(videos / "1798600329-bsod-1.mp4", "video");
	put(videos / "1798600329-bsod-2.mp4.part", "unfinished");
	put(dumps / "000001-20261230T031209Z/dmesg", "oops");
	// The user's own file is never one of the copies that make room, nor is what comes first by its name.
	put(there / "mine.mp4", "mine");
	for (int i = 10; i < 32; i++) put(there / ("202501" + std::to_string(i) + "T000000Z-panic-1.mp4"), "old");
	CHECK(copies::copy_crashes(videos.string(), dumps.string(), to).empty());
	fs::remove(videos / "1798600329-bsod-1.mp4");
	CHECK(copies::copy_crashes(videos.string(), dumps.string(), to).empty());
	CHECK(std::distance(fs::directory_iterator(there), {}) == 21 && get(there / "mine.mp4") == "mine" && get(there / "20261230T031209Z-bsod-1.mp4") == "video");
	CHECK(get(sd / "NanoKVM/kernel-crashes/000001-20261230T031209Z/dmesg") == "oops");

	// The disks and their tests.
	namespace health = nkos::system::storage_health;
	const std::string sys = (root / "disks").string();
	for (const auto &[name, text] : {std::pair{"mmcblk0/device/type", "MMC"}, {"mmcblk0/size", "61071360"}, {"mmcblk0/device/life_time", "0x02 0x0b"},
	                                 {"mmcblk0/device/pre_eol_info", "0x01"}, {"mmcblk0boot0/device/type", "MMC"}, {"mmcblk0boot0/size", "8192"},
	                                 {"mmcblk1/device/type", "MMC"}, {"mmcblk1/size", "8192"}})
		put(root / "disks" / name, text);
	auto found = health::disks(sys);
	CHECK(found.size() == 1 && found[0].type == "eMMC" && found[0].system && found[0].life_a == 2 && found[0].life_b == 11 && found[0].spare == 1);
	const health::Progress on = [](std::uint64_t) { return true; }, off = [](std::uint64_t) { return false; };
	Fd folder(::open(sd.c_str(), O_PATH | O_DIRECTORY | O_CLOEXEC)), whole(::open(disk.c_str(), O_RDONLY | O_CLOEXEC));
	const auto before = std::distance(fs::directory_iterator(sd), {});
	auto speed = health::measure(folder.fd, on, on);
	CHECK((speed.reason.empty() && speed.write && speed.read) || speed.reason == "space", speed.reason);
	CHECK(health::measure(folder.fd, on, off).reason != "" && std::distance(fs::directory_iterator(sd), {}) == before);
	CHECK(health::read_all(whole.fd, 4 << 20, on, [] { return true; }).bad == 0 && health::read_all(whole.fd, 6 << 20, on, [] { return true; }).bad == 2);
	CHECK(health::read_all(whole.fd, 6 << 20, on, [] { return false; }).reason == "gone");

	const std::string table = card::partition_table(0x03b80000);
	CHECK(table.size() == 512 && table[450] == 7 && table.substr(454, 8) == std::string("\x00\x20\x00\x00\x00\xe0\xb7\x03", 8));
	CHECK(table.substr(510) == "\x55\xaa");
	fs::remove_all(root);
	return finish("file jobs");
}
