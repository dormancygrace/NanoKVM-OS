#include "system/storage_health.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "storage/card.hpp"
#include "storage/data_files.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <linux/fs.h>
#include <optional>
#include <sys/ioctl.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <thread>
#include <unistd.h>

namespace nkos::system::storage_health {

using Clock = std::chrono::steady_clock;
using storage::files::Fd;

namespace {

constexpr std::size_t block = 1 << 20;
constexpr std::uint64_t test_bytes = 64ull << 20, spare_room = 64ull << 20;
constexpr auto longest = std::chrono::seconds(15);   // of each half of the speed test
constexpr std::uint64_t most_bad = 100;              // a disk like this is not worth hours of retries

std::string text(const std::string &path)
{
	std::string data;
	(void)storage::go::read_file(path, data);
	return storage::go::trim_space(data);
}
std::uint64_t number(const std::string &s) { return std::strtoull(s.c_str(), nullptr, 0); }

// O_DIRECT wants the memory aligned too.
struct Free {
	void operator()(char *p) const { std::free(p); }
};
using Buffer = std::unique_ptr<char, Free>;
Buffer buffer() { return Buffer(static_cast<char *>(std::aligned_alloc(4096, block))); }

bool direct(int fd, bool on)
{
	int flags = ::fcntl(fd, F_GETFL);
	return flags >= 0 && ::fcntl(fd, F_SETFL, on ? flags | O_DIRECT : flags & ~O_DIRECT) == 0;
}

std::uint64_t rate(std::uint64_t bytes, Clock::duration time)
{
	auto us = std::chrono::duration_cast<std::chrono::microseconds>(time).count();
	return us > 0 ? bytes * 8 * 1000000 / static_cast<std::uint64_t>(us) : 0;
}

std::string reason_of(int e) { return e == ENOSPC || e == EFBIG ? "space" : e == EROFS ? "readOnly" : "io"; }

} // namespace

std::vector<Disk> disks(const std::string &sys_block)
{
	std::vector<Disk> out;
	std::error_code e;
	for (std::filesystem::directory_iterator it(sys_block, e), end; !e && it != end; it.increment(e)) {
		Disk d{.name = it->path().filename().string()};
		const std::string base = sys_block + "/" + d.name, type = text(base + "/device/type");
		if (!storage::card::disk_name(d.name) || (type != "SD" && type != "MMC")) continue;
		// Old MultiMediaCards say MMC too, but only an eMMC has boot partitions.
		if (type == "MMC" && !std::filesystem::exists(sys_block + "/" + d.name + "boot0", e)) continue;
		d.type = type == "SD" ? "SD" : "eMMC";
		d.model = text(base + "/device/name");
		d.date = text(base + "/device/date");
		d.bytes = number(text(base + "/size")) * 512;
		d.sequence = number(text(base + "/diskseq"));
		d.system = d.name == "mmcblk0";
		if (!d.bytes) continue;
		if (type == "MMC") {
			// "0x01 0x02"
			auto life = storage::go::fields(text(base + "/device/life_time"));
			auto step = [](const std::string &s) { return static_cast<int>(std::min<std::uint64_t>(number(s), 11)); };
			if (life.size() == 2) d.life_a = step(std::string(life[0])), d.life_b = step(std::string(life[1]));
			auto spare = number(text(base + "/device/pre_eol_info"));
			d.spare = spare <= 3 ? static_cast<int>(spare) : 0;
		}
		out.push_back(std::move(d));
	}
	std::sort(out.begin(), out.end(), [](const Disk &a, const Disk &b) { return a.name < b.name; });
	return out;
}

Speed measure(int directory, const Progress &reading, const Progress &writing)
{
	Speed s;
	struct statvfs sv{};
	Fd here(::openat(directory, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC));
	if (here.fd < 0 || ::fstatvfs(here.fd, &sv) != 0) return {0, 0, reason_of(errno)};
	if (std::uint64_t(sv.f_bavail) * sv.f_frsize < test_bytes + spare_room) return {0, 0, "space"};
	const std::string name = ".nanokvm-speed-" + storage::files::random_text();
	Fd fd(::openat(directory, name.c_str(), O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600));
	if (fd.fd < 0) return {0, 0, reason_of(errno)};
	if (::unlinkat(directory, name.c_str(), 0) != 0) return {0, 0, reason_of(errno)};
	auto data = buffer();
	if (!data) return {0, 0, "io"};
	// Noise: a file system or a card that compresses must not look faster.
	for (std::size_t at = 0; at < block; at += 256) (void)!::getrandom(data.get() + at, 256, 0);
	// Not every file system has it; the sync and the dropped cache below do without.
	bool uncached = direct(fd.fd, true);
	auto pass = [&](bool write, const Progress &progress, std::uint64_t limit, std::uint64_t &result) -> std::uint64_t {
		std::uint64_t done = 0;
		auto from = Clock::now();
		while (done < limit && Clock::now() - from < longest) {
			ssize_t n = write ? ::pwrite(fd.fd, data.get(), block, static_cast<off_t>(done)) : ::pread(fd.fd, data.get(), block, static_cast<off_t>(done));
			if (n < 0 && errno == EINTR) continue;
			if (n < 0 && errno == EINVAL && uncached) {
				uncached = false;
				(void)direct(fd.fd, false);
				continue;
			}
			if (n != static_cast<ssize_t>(block)) {
				s.reason = n < 0 ? reason_of(errno) : write ? "space" : "io";
				return done;
			}
			done += block;
			if (!progress(done)) {
				s.reason = "canceled";
				return done;
			}
		}
		if (write && ::fsync(fd.fd) != 0) s.reason = reason_of(errno);
		result = rate(done, Clock::now() - from);
		return done;
	};
	auto written = pass(true, writing, test_bytes, s.write);
	if (!s.reason.empty()) return s;
	(void)::posix_fadvise(fd.fd, 0, 0, POSIX_FADV_DONTNEED);
	(void)pass(false, reading, written, s.read);
	return s;
}

// What the block layer answers for sectors that the disk could not read.
static bool medium_error(int e)
{
	return e == EIO || e == ENODATA || e == EILSEQ || e == ETIMEDOUT || e == EREMOTEIO || e == EBADMSG;
}

Check read_all(int disk, std::uint64_t bytes, const Progress &progress, const std::function<bool()> &there)
{
	Check c;
	auto data = buffer();
	if (!data) return {0, "io"};
	bool uncached = direct(disk, true);
	bool before = false;   // whether the area before this one was bad
	for (std::uint64_t at = 0; at < bytes;) {
		const auto size = std::min<std::uint64_t>(block, bytes - at);
		std::uint64_t have = 0;
		bool bad = false;
		while (have < size && !bad) {
			ssize_t n = ::pread(disk, data.get() + have, size - have, static_cast<off_t>(at + have));
			if (n < 0 && errno == EINTR) continue;
			if (n < 0 && errno == EINVAL && uncached) {
				uncached = false;
				(void)direct(disk, false);
				continue;
			}
			// Anything else says nothing about the medium, nor does an early end.
			bad = n < 0 && medium_error(errno);
			if (n <= 0 && !bad) return {c.bad, there() ? "io" : "gone"};
			if (n > 0) have += static_cast<std::uint64_t>(n);
		}
		if (bad) {
			// The kernel notices that a card is gone a moment after its reads begin to fail.
			if (before) std::this_thread::sleep_for(std::chrono::milliseconds(500));
			if (!there()) return {c.bad, "gone"};
			if (++c.bad >= most_bad) return c;
		}
		if (!uncached) (void)::posix_fadvise(disk, static_cast<off_t>(at), static_cast<off_t>(size), POSIX_FADV_DONTNEED);
		before = bad;
		at += size;
		if (!progress(at)) return {c.bad, "canceled"};
	}
	return c;
}

namespace {

struct Job {
	bool running = false, canceled = false;
	std::uint64_t id = 0;
	std::string kind, disk, phase, reason;   // kind: speed or check; phase of a speed test: write, read
	std::uint64_t sequence = 0;              // of the disk: another card gets the same name
	std::uint64_t done = 0, total = 0, write = 0, read = 0, bad = 0;
	Clock::time_point from, to;
};
std::mutex mu;
Job job;

Progress progress(const char *phase)
{
	return [phase](std::uint64_t bytes) {
		std::lock_guard lock(mu);
		job.phase = phase;
		job.done = bytes;
		return !job.canceled && !loop::stopping();
	};
}

// The file system of a disk that takes the test file: /data, or the memory card.
std::string open_place(const Disk &disk, Fd &root)
{
	if (disk.system) return storage::files::open_checked(root, {}) ? "unavailable" : "";
	auto card = storage::card::find();
	if (!card) return "unavailable";   // the eMMC of a Pro that runs from its card
	if (card->sequence != disk.sequence) return "gone";
	auto e = storage::card::open(root.fd);
	// Another one may have come in between.
	if (!e) return storage::card::same(root.fd, disk.sequence) ? "gone" : "";
	if (e.tag == "busy") return "cardBusy";
	auto state = storage::card::status().state;
	return state == "shared" || state == "ejected" ? state : "unavailable";
}

// The disk itself. The memory card stays in place until reading goes.
std::string open_disk(const Disk &disk, Fd &fd, storage::card::Reading &reading)
{
	if (auto card = disk.system ? std::nullopt : storage::card::find(); card && card->sequence == disk.sequence) {
		auto e = reading.take(disk.sequence, fd.fd);
		return !e ? "" : e.tag == "changed" ? "gone" : e.tag == "busy" ? "cardBusy" : e.tag.empty() ? "io" : e.tag;
	}
	fd.fd = ::open(("/dev/" + disk.name).c_str(), O_RDONLY | O_CLOEXEC);
	if (fd.fd < 0) return errno == ENOENT || errno == ENXIO ? "gone" : "io";
	std::uint64_t sequence = 0;
	return ::ioctl(fd.fd, BLKGETDISKSEQ, &sequence) != 0 ? "io" : sequence == disk.sequence ? "" : "gone";
}

void run(const Disk &disk, bool speed)
{
	Speed s;
	Check c;
	auto there = [&] { return number(text("/sys/block/" + disk.name + "/diskseq")) == disk.sequence; };
	if (speed) {
		Fd root;
		s.reason = open_place(disk, root);
		if (s.reason.empty()) s = measure(root.fd, progress("read"), progress("write"));
		if (s.reason == "io") {
			std::this_thread::sleep_for(std::chrono::milliseconds(500));
			if (!there()) s.reason = "gone";
		}
	} else {
		storage::card::Reading reading;
		Fd fd;
		c.reason = open_disk(disk, fd, reading);
		if (c.reason.empty()) c = read_all(fd.fd, disk.bytes, [step = progress("read")](std::uint64_t bytes) {
			// Room for the system, which may run from this disk.
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			return step(bytes);
		}, there);
	}
	std::lock_guard lock(mu);
	job.running = false;
	job.to = Clock::now();
	job.write = s.write;
	job.read = s.read;
	job.bad = c.bad;
	job.reason = speed ? s.reason : c.reason;
	if (speed && job.reason.empty()) log::info("{}: writes {} Mbit/s, reads {} Mbit/s", disk.name, s.write / 1000000, s.read / 1000000);
	else if (!speed && c.bad) log::error("{}: {} areas of 1 MiB cannot be read", disk.name, c.bad);
	else if (!speed && job.reason.empty()) log::info("{}: every sector can be read", disk.name);
	else log::warn("{}: the {} ended: {}", disk.name, speed ? "speed test" : "check", job.reason);
}

// sequence: of the disk that was shown.
void start(const std::string &name, std::uint64_t sequence, bool speed, http::Response &res)
{
	Disk disk;
	for (auto &d : disks())
		if (d.name == name && d.sequence == sequence) disk = std::move(d);
	if (disk.name.empty()) return api::err(res, -1, "gone");
	{
		std::lock_guard lock(mu);
		if (job.running) return api::err(res, -2, "busy");
		job = Job{.running = true, .id = job.id + 1, .kind = speed ? "speed" : "check", .disk = disk.name, .phase = speed ? "write" : "read", .sequence = disk.sequence,
		          .total = speed ? test_bytes : disk.bytes, .from = Clock::now()};
	}
	loop::blocking([disk, speed] { run(disk, speed); });
	api::ok(res);
}

std::string status_json()
{
	std::string list;
	const auto finished = [] {
		std::lock_guard lock(mu);
		return job.running ? 0 : job.id;
	}();
	const auto card = storage::card::slot() ? storage::card::status() : storage::card::Status{};
	// Where open_place() finds room for the test file.
	auto writable = [&](const Disk &d) {
		struct statvfs sv{};
		if (d.system) {
			Fd root;
			return open_place(d, root).empty() && ::fstatvfs(root.fd, &sv) == 0 && !(sv.f_flag & ST_RDONLY);
		}
		if (!card.disk || card.disk->sequence != d.sequence || card.disk->read_only) return false;
		// A status read must not mount the card. A mounted volume can be read-only even on a writable disk.
		if (card.state == "ready") return true;
		return card.state == "mounted" && ::statvfs(storage::card::mount_point.c_str(), &sv) == 0 && !(sv.f_flag & ST_RDONLY);
	};
	for (const auto &d : disks())
		list += std::format(R"({}{{"name":"{}","sequence":{},"type":"{}","model":{},"date":{},"size":{},"system":{},"speed":{},"life":[{},{}],"spare":{}}})", list.empty() ? "" : ",", d.name, d.sequence,
		                    d.type, gojson::quote(d.model), gojson::quote(d.date), d.bytes, d.system, writable(d), d.life_a, d.life_b, d.spare);
	std::lock_guard lock(mu);
	// A test that was refused because of where the card was is no news once it is back.
	if (!job.running && job.id == finished && card.state != "busy" && ((job.reason == "ejected" && card.state != "ejected") || (job.reason == "shared" && card.state != "shared" && card.state != "returning")))
		job = Job{.id = job.id};
	auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>((job.running ? Clock::now() : job.to) - job.from).count();
	return std::format(R"({{"disks":[{}],"job":{{"running":{},"id":{},"kind":"{}","disk":"{}","sequence":{},"phase":"{}","done":{},"total":{},"elapsed":{},"write":{},"read":{},"bad":{},"reason":"{}"}}}})",
	                   list, job.running, job.id, job.kind, job.disk, job.sequence, job.phase, job.done, job.total, elapsed, job.write, job.read, job.bad, job.reason);
}

} // namespace

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	router.add("GET", "/api/system/storage", auth::guarded([](http::Request &req, http::Response &res) {
		res.set_header("Cache-Control", "no-store");
		http::defer(req, res, [](http::Response &out) { api::send(out, 0, "success", status_json()); });
	}, admin));
	for (bool speed : {true, false})
		router.add("POST", speed ? "/api/system/storage/speed" : "/api/system/storage/check", auth::guarded([speed](http::Request &req, http::Response &res) {
			http::defer(req, res, [speed, name = req.query_value("disk"), sequence = number(req.query_value("sequence"))](http::Response &out) { start(name, sequence, speed, out); });
		}, admin));
	router.add("POST", "/api/system/storage/cancel", auth::guarded([](http::Request &, http::Response &res) {
		{
			std::lock_guard lock(mu);
			if (job.running) job.canceled = true;
		}
		api::ok(res);
	}, admin));
}

} // namespace nkos::system::storage_health
