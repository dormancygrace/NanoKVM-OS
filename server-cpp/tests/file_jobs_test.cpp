// Copying, moving and deleting on the file page between two folders that stand for /data and the memory card: nothing
// is replaced, no link is followed, an image in a virtual drive stays, and a move removes only what it copied. Also the
// partition table and the disk names of the card.
#include "check.hpp"
#include "storage/card.hpp"
#include "storage/data_files.hpp"

#include <cerrno>
#include <chrono>
#include <cstdarg>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>

// Once, at the next flush: a change in the middle of a job.
static std::function<void()> on_sync;
static bool sync_fails = false;
extern "C" int fsync(int fd)
{
	if (auto change = std::exchange(on_sync, nullptr)) change();
	if (std::exchange(sync_fails, false)) return errno = EIO, -1;
	return static_cast<int>(::syscall(SYS_fsync, fd));
}

// Files stand in for the card's device.
static std::uint64_t device_sequence = 0;
static bool reread = true;
extern "C" int ioctl(int fd, unsigned long request, ...) noexcept
{
	va_list list;
	va_start(list, request);
	void *argument = va_arg(list, void *);
	va_end(list);
	if (request == BLKGETDISKSEQ) return *static_cast<std::uint64_t *>(argument) = device_sequence, 0;
	if (request == BLKRRPART) return reread ? 0 : (errno = EBUSY, -1);
	return static_cast<int>(::syscall(SYS_ioctl, fd, request, argument));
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

	// Only the card that was shown goes to the computer, and one that cannot be read again is not ready.
	card::dev_dir = (root / "dev").string();
	put(root / "dev/mmcblk1", std::string(4096, '\0'));
	int given = 0;
	auto give = [&](const std::string &path) {
		CHECK(fs::equivalent(path, root / "dev/mmcblk1"));
		given++;
		return Error{};
	};
	device_sequence = 10;
	CHECK(card::share(9, give).tag == "changed" && !given);
	device_sequence = 11;
	CHECK(card::share(10, give).tag == "changed" && !given);
	device_sequence = 10, reread = false;
	CHECK(!card::share(10, give) && given == 1);
	CHECK(card::status().state == "returning" && card::take_back().tag == "takeBack" && card::status().state == "returning");
	reread = true;
	CHECK(!card::take_back() && card::status().state == "unknown", card::status().state);
	// Lost writes are told once to whoever takes it back, also when they were noticed before.
	CHECK(!card::share(10, give) && given == 2);
	sync_fails = true;
	card::watch();
	CHECK(!sync_fails && card::take_back().tag == "takeBack" && !card::take_back() && card::status().state == "unknown");

	const std::string table = card::partition_table(0x03b80000);
	CHECK(table.size() == 512 && table[450] == 7 && table.substr(454, 8) == std::string("\x00\x20\x00\x00\x00\xe0\xb7\x03", 8));
	CHECK(table.substr(510) == "\x55\xaa");
	fs::remove_all(root);
	return finish("file jobs");
}
