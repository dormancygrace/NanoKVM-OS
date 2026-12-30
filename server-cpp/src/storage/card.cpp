#include "storage/card.hpp"

#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "osupdate/osupdate.hpp"
#include "storage/internal.hpp"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <mutex>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include <thread>
#include <unistd.h>

namespace nkos::storage::card {

using go::Error;

namespace {

constexpr std::uint64_t sector = 512;
constexpr const char *system_disk = "mmcblk0";

// Mounting, ejecting and rewriting, one at a time. A format takes seconds and an image minutes: whoever comes
// meanwhile is told so instead of waiting to the end.
std::timed_mutex mu;
constexpr auto long_change = std::chrono::seconds(3);
Error busy() { return Error::of("SD card: busy", "busy"); }
std::atomic<std::uint64_t> reading{0};   // the card that a Reading keeps in place; begins under mu, may end without it
Error checking() { return Error::of("SD card: it is being read as a whole", "checking"); }

struct Close {
	int fd;
	~Close()
	{
		if (fd >= 0) ::close(fd);
	}
};

std::string text(const std::string &path)
{
	std::string s;
	(void)go::read_file(path, s);
	return go::trim_space(s);
}

std::uint64_t number(const std::string &s)
{
	std::uint64_t n = 0;
	auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), n);
	return ec == std::errc{} && end == s.data() + s.size() ? n : 0;
}

std::vector<std::string> entries(const std::string &dir)
{
	std::vector<std::string> names;
	if (DIR *d = ::opendir(dir.c_str())) {
		while (dirent *e = ::readdir(d))
			if (std::string n = e->d_name; n != "." && n != "..") names.push_back(n);
		::closedir(d);
	}
	std::sort(names.begin(), names.end());
	return names;
}

// The disk's own device number and those of its partitions, as "179:8".
std::vector<std::string> numbers(const std::string &disk)
{
	std::vector<std::string> out;
	std::string base = sys_block + "/" + disk;
	if (auto n = text(base + "/dev"); !n.empty()) out.push_back(n);
	for (const auto &e : entries(base))
		if (e.starts_with(disk + "p"))
			if (auto n = text(base + "/" + e + "/dev"); !n.empty()) out.push_back(n);
	return out;
}

struct Mounted {
	std::string number, point;
};
std::vector<Mounted> mounts()
{
	std::vector<Mounted> out;
	std::string data;
	if (go::read_file(mountinfo_path, data)) return out;
	for (std::size_t start = 0; start < data.size();) {
		auto nl = data.find('\n', start);
		auto f = go::fields(std::string_view(data).substr(start, nl == std::string::npos ? std::string::npos : nl - start));
		if (f.size() > 4) out.push_back({f[2], f[4]});
		if (nl == std::string::npos) break;
		start = nl + 1;
	}
	return out;
}

std::uint64_t remembered(const char *what) { return number(text(state_dir + "/card-" + what)); }

Error remember(const char *what, std::uint64_t sequence)
{
	std::string path = state_dir + "/card-" + what;
	if (!sequence) return ::unlink(path.c_str()) == 0 || errno == ENOENT ? Error{} : Error::path("remove", path, errno);
	::mkdir(state_dir.c_str(), 0755);
	return go::write_file(path, std::to_string(sequence) + "\n", 0644);
}

// What is mounted at mount_point: nothing, the card in the slot, one that was pulled out, or something else. A mount
// keeps the number of its disk from being given to the next one, so a number that is gone from sysfs is a removed card.
enum class Point { free, current, stale, other };
Point point(const std::optional<Disk> &disk)
{
	Point p = Point::free;
	for (const auto &m : mounts()) {
		if (m.point != mount_point) continue;
		auto own = disk ? numbers(disk->name) : std::vector<std::string>{};
		struct stat st{};
		if (std::find(own.begin(), own.end(), m.number) != own.end()) p = Point::current;
		else p = ::lstat((sys_numbers + "/" + m.number).c_str(), &st) != 0 && errno == ENOENT ? Point::stale : Point::other;
	}
	return p;
}

// The virtual drive that has the disk itself, or -1.
int drive_of(const Disk &disk)
{
	for (int i = 0; i < image_drive_count; i++)
		if (text(image_drive(i).file) == disk.device()) return i;
	return -1;
}

// Takes what taken() says out of the virtual drives: the computer sees them empty.
void clear_drives(const std::function<bool(const std::string &file)> &taken)
{
	for (int i = 0; i < image_drive_count; i++) {
		auto dead = [&] {
			std::string file = text(image_drive(i).file);
			return !file.empty() && taken(file);
		};
		// A USB reconnect holds the lock for seconds: only for a drive to empty.
		if (!dead()) continue;
		std::lock_guard lock(gadget_mutex());
		if (!dead()) continue;
		if (auto e = eject_local_image(true, i)) log::warn("SD card: drive {}: {}", i + 1, e.text);
		else log::info("SD card: removed, drive {} is empty now", i + 1);
	}
}

// A card pulled out while the computer had it, or while it was mounted, leaves a dead medium and a mount nothing can
// flush. Holds mu.
void drop_stale(const std::optional<Disk> &disk)
{
	clear_drives([](const std::string &file) {
		if (!file.starts_with(dev_dir + "/")) return false;
		// "/dev/mmcblk1 (deleted)" once the disk is gone.
		std::string name = file.substr(dev_dir.size() + 1);
		name = name.substr(0, name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789"));
		return disk_name(name) && name != system_disk && (file.ends_with(" (deleted)") || !go::exists(sys_block + "/" + name));
	});
	if (point(disk) == Point::stale) clear_drives([](const std::string &file) { return file.starts_with(mount_point + "/"); });
	for (int i = 0; i < 8 && point(disk) == Point::stale; i++) {
		if (::umount2(mount_point.c_str(), MNT_DETACH) != 0) {
			log::warn("SD card: cannot release the mount of a removed card: {}", go::errno_text(errno));
			return;
		}
		log::info("SD card: removed without ejecting it");
	}
}

// The name may have gone to another card since it was looked up; what is open stays the same disk.
Error is(int fd, const Disk &disk)
{
	__u64 sequence = 0;
	if (::ioctl(fd, BLKGETDISKSEQ, &sequence) != 0 || sequence != disk.sequence)
		return Error::of("SD card: another card is in the slot", "changed");
	return {};
}

// The card whose lost writes the user has been told about.
std::uint64_t told_unflushed = 0;
// What the computer did to the card is on it, and its partitions are read again. The kernel tells about lost writes only
// once, so that is remembered until the user has seen it: again. Holds mu.
Error take_back(const std::optional<Disk> &disk, bool again)
{
	if (!disk || remembered("shared") != disk->sequence || drive_of(*disk) >= 0) return {};
	auto failed = [](const char *op, int e) {
		return Error{"SD card: after the computer had it: " + std::string(op) + ": " + go::errno_text(e), e, "takeBack"};
	};
	if (remembered("unflushed") == disk->sequence && (!again || told_unflushed != disk->sequence)) {
		if (again) told_unflushed = disk->sequence;
		return failed("sync", EIO);
	}
	Close c{::open(disk->device().c_str(), O_RDONLY | O_CLOEXEC)};
	if (c.fd < 0) return failed("open", errno);
	if (auto e = is(c.fd, *disk)) return e;
	if (::fsync(c.fd) != 0) {
		auto e = failed("sync", errno);
		if (auto f = remember("unflushed", disk->sequence)) log::warn("SD card: {}", f.text);
		if (again) told_unflushed = disk->sequence;
		return e;
	}
	if (::ioctl(c.fd, BLKRRPART) != 0) return failed("read the partition table", errno);
	if (auto e = remember("unflushed", 0)) return e;
	told_unflushed = 0;
	return remember("shared", 0);
}

// The card in the slot, after what became of an earlier one is put right. Holds mu.
std::optional<Disk> look()
{
	auto disk = find();
	drop_stale(disk);
	static std::uint64_t told = 0;   // this comes every few seconds
	if (auto e = take_back(disk, false); e && told != disk->sequence) {
		told = disk->sequence;
		log::warn("{}", e.text);
	}
	return disk;
}

Error unavailable(std::string why) { return Error::of("SD card: " + std::move(why), "unavailable"); }

// Holds mu.
Error mount_volume(const Disk &disk)
{
	bool system = false;
	auto v = volume(disk, system);
	if (!v) return unavailable(system ? "it starts NanoKVM OS" : "no exFAT or FAT file system");
	if (auto used = uses(disk); !used.empty()) return unavailable("in use by " + used.front());
	// The kernel may still have the partitions from before the computer had it.
	if (remembered("shared") == disk.sequence) return unavailable("its partitions could not be read again");
	if (point(disk) != Point::free) return unavailable(mount_point + " is taken");
	std::string dir;
	for (std::size_t at = 0; at != std::string::npos;) {
		at = mount_point.find('/', at + 1);
		dir = mount_point.substr(0, at);
		if (::mkdir(dir.c_str(), 0755) != 0 && errno != EEXIST) return Error::path("mkdir", dir, errno);
	}
	unsigned long flags = MS_NOATIME | MS_NODEV | MS_NOSUID | MS_NOEXEC | (disk.read_only ? MS_RDONLY : 0);
	const char *options = v->type == "exfat" ? "iocharset=utf8,umask=0077" : "utf8=1,umask=0077";
	if (::mount(v->device().c_str(), mount_point.c_str(), v->type.c_str(), flags, options) != 0)
		return unavailable("mount " + v->name + ": " + go::errno_text(errno));
	log::info("SD card: {} ({}) mounted", v->name, v->type);
	return {};
}

// Never a lazy unmount: the page says that the card may be taken out. Holds mu.
Error unmount()
{
	if (::umount2(mount_point.c_str(), 0) == 0) return {};
	int e = errno;
	if (e == EBUSY) return Error{"SD card: a file on it is in use", e, "inUse"};
	return Error{"SD card: unmount: " + go::errno_text(e), e, {}};
}

Error write_at(int fd, std::uint64_t offset, std::string_view data)
{
	while (!data.empty()) {
		ssize_t n = ::pwrite(fd, data.data(), data.size(), static_cast<off_t>(offset));
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) return Error{"SD card: write: " + go::errno_text(n < 0 ? errno : EIO), n < 0 ? errno : EIO, {}};
		data.remove_prefix(static_cast<std::size_t>(n));
		offset += static_cast<std::uint64_t>(n);
	}
	return {};
}

// The disk for writing, while nothing else holds it or one of its partitions.
Error open_disk(const Disk &disk, Close &c)
{
	c.fd = ::open(disk.device().c_str(), O_RDWR | O_EXCL | O_CLOEXEC);
	if (c.fd < 0) return Error{"SD card: open: " + go::errno_text(errno), errno, errno == EBUSY ? "inUse" : ""};
	return is(c.fd, disk);
}

// The partition table alone on an otherwise blank start and end: no signature of the previous file system or of a
// GPT is left, and the space where the new file system starts is blank too.
Error write_table(int fd, const Disk &disk)
{
	std::string blank(1 << 20, '\0');
	const std::uint64_t end = first_sector * sector + blank.size();
	for (std::uint64_t at = 0; at < end; at += blank.size())
		if (auto e = write_at(fd, at, blank)) return e;
	if (auto e = write_at(fd, disk.bytes - blank.size(), blank)) return e;
	if (::fsync(fd) != 0) return Error{"SD card: sync: " + go::errno_text(errno), errno, {}};
	return write_at(fd, 0, partition_table(disk.bytes / sector));
}

// The card of this sequence, unmounted, rewritten by write, and its partitions read again. Holds mu; update is
// for the caller to keep.
Error replace(std::uint64_t sequence, const std::function<Error(int fd, const Disk &disk)> &write, std::optional<Disk> &disk,
              std::optional<osupdate::UpdateLock> &update)
{
	disk = look();
	if (!disk) return unavailable("none in the slot");
	if (disk->sequence != sequence) return Error::of("SD card: another card is in the slot", "changed");
	if (reading == sequence) return checking();
	if (disk->read_only) return Error::of("SD card: it is write-protected", "readOnly");
	// The table counts sectors in 32 bits.
	if (disk->bytes < (64ull << 20) || disk->bytes / sector > 0xffffffffull)
		return unavailable("a card of " + std::to_string(disk->bytes) + " bytes");
	if (auto used = uses(*disk); !used.empty()) return Error::of("SD card: in use by " + used.front(), "inUse");
	// Neither an update, which may restart the server, nor a settings recovery runs meanwhile.
	std::string why;
	update = osupdate::lock(why);
	if (!update) return Error::of("SD card: " + why, "busy");
	if (point(disk) != Point::free)
		if (auto e = unmount()) return e;
	Close c{-1};
	if (auto e = open_disk(*disk, c)) return e;
	log::info("SD card: rewriting {} ({} bytes)", disk->name, disk->bytes);
	auto e = write(c.fd, *disk);
	if (!e && ::fsync(c.fd) != 0) e = Error{"SD card: sync: " + go::errno_text(errno), errno, {}};
	// Also after a failure: the old partitions are gone either way.
	if (::ioctl(c.fd, BLKRRPART) != 0 && !e) e = Error{"SD card: read the partition table: " + go::errno_text(errno), errno, {}};
	if (e) return e;
	for (const char *what : {"unflushed", "shared"})
		if (auto f = remember(what, 0)) return f;
	return remember("ejected", 0);
}

} // namespace

bool disk_name(const std::string &name)
{
	return name.size() > 6 && name.starts_with("mmcblk") &&
	       std::all_of(name.begin() + 6, name.end(), [](char c) { return c >= '0' && c <= '9'; });
}

bool slot() { return text(sys_block + "/" + system_disk + "/device/type") == "MMC"; }

std::optional<Disk> find()
{
	if (!slot()) return std::nullopt;
	for (const auto &name : entries(sys_block)) {
		if (!disk_name(name) || name == system_disk) continue;
		std::string base = sys_block + "/" + name;
		if (text(base + "/device/type") != "SD") continue;
		Disk d{name, number(text(base + "/diskseq")), number(text(base + "/size")) * sector, text(base + "/ro") == "1"};
		// Being inserted, or on its way out.
		if (!d.sequence || !d.bytes) continue;
		return d;
	}
	return std::nullopt;
}

std::optional<Volume> volume(const Disk &disk, bool &system)
{
	system = false;
	auto head = [](const std::string &device) {
		std::string s(sector, '\0');
		Close c{::open(device.c_str(), O_RDONLY | O_CLOEXEC)};
		if (c.fd < 0 || ::pread(c.fd, s.data(), s.size(), 0) != static_cast<ssize_t>(s.size())) s.clear();
		return s;
	};
	auto type = [&](const std::string &device) -> std::string {
		std::string s = head(device);
		if (s.empty()) return {};
		if (s.compare(3, 8, "EXFAT   ") == 0) return "exfat";
		if (s.compare(510, 2, "\x55\xaa") != 0) return {};
		return s.compare(82, 5, "FAT32") == 0 || s.compare(54, 4, "FAT1") == 0 ? "vfat" : "";
	};
	// soc/ax630c/build-image.sh signs the card it makes.
	if (std::string s = head(disk.device()); !s.empty() && s.compare(440, 4, "NKOS") == 0) {
		system = true;
		return std::nullopt;
	}
	std::optional<Volume> best;
	bool partitions = false;
	std::string base = sys_block + "/" + disk.name;
	for (const auto &name : entries(base)) {
		if (!name.starts_with(disk.name + "p")) continue;
		partitions = true;
		Volume v{name, type(dev_dir + "/" + name), number(text(base + "/" + name + "/size")) * sector};
		if (!v.type.empty() && (!best || v.bytes > best->bytes)) best = v;
	}
	if (!partitions)
		if (auto t = type(disk.device()); !t.empty()) best = Volume{disk.name, t, disk.bytes};
	return best;
}

std::vector<std::string> uses(const Disk &disk)
{
	std::vector<std::string> out;
	auto own = numbers(disk.name);
	for (const auto &m : mounts())
		if (m.point != mount_point && std::find(own.begin(), own.end(), m.number) != own.end()) out.push_back(m.point);
	std::string swaps;
	(void)go::read_file("/proc/swaps", swaps);
	if (swaps.find("/" + disk.name) != std::string::npos) out.push_back("swap");
	for (const auto &name : entries(sys_block)) {
		std::string file = text(sys_block + "/" + name + "/loop/backing_file");
		if (file.starts_with(disk.device()) || file.starts_with(mount_point + "/")) out.push_back(name);
	}
	if (int drive = drive_of(disk); drive >= 0) out.push_back("virtual drive " + std::to_string(drive + 1));
	std::string base = sys_block + "/" + disk.name;
	for (const auto &h : entries(base + "/holders")) out.push_back(h);
	for (const auto &p : entries(base))
		if (p.starts_with(disk.name + "p"))
			for (const auto &h : entries(base + "/" + p + "/holders")) out.push_back(h);
	return out;
}

std::string partition_table(std::uint64_t sectors)
{
	std::string s(sector, '\0');
	auto put = [&](std::size_t at, std::uint32_t v) {
		for (int i = 0; i < 4; i++) s[at + static_cast<std::size_t>(i)] = static_cast<char>(v >> (8 * i));
	};
	// One partition of the type exFAT has, without CHS addresses (FE FF FF).
	const char entry[] = {0, '\xfe', '\xff', '\xff', 7, '\xfe', '\xff', '\xff'};
	std::memcpy(s.data() + 446, entry, sizeof entry);
	put(454, static_cast<std::uint32_t>(first_sector));
	put(458, static_cast<std::uint32_t>(sectors - first_sector));
	s[510] = '\x55';
	s[511] = '\xaa';
	return s;
}

Status status(bool shown)
{
	Status s;
	s.slot = slot();
	std::unique_lock lock(mu, long_change);
	if (!lock) {
		s.state = "busy";
		return s;
	}
	s.disk = look();
	if (!s.disk) return s;
	s.model = text(sys_block + "/" + s.disk->name + "/device/name");
	if (s.drive = drive_of(*s.disk); s.drive >= 0) {
		s.state = "shared";
		return s;
	}
	if (remembered("shared") == s.disk->sequence) {
		s.state = "returning";
		if (shown) told_unflushed = s.disk->sequence;
		return s;
	}
	bool system = false;
	auto v = volume(*s.disk, system);
	if (v) s.file_system = v->type;
	if (point(s.disk) == Point::current) {
		s.state = "mounted";
		struct statvfs sv{};
		if (::statvfs(mount_point.c_str(), &sv) == 0) {
			s.free = std::uint64_t(sv.f_bavail) * sv.f_frsize;
			s.total = std::uint64_t(sv.f_blocks) * sv.f_frsize;
		}
	} else if (system) {
		s.state = "system";
	} else if (!v) {
		s.state = "unknown";
	} else {
		s.state = remembered("ejected") == s.disk->sequence ? "ejected" : "ready";
	}
	return s;
}

Error open(int &root, bool wait)
{
	std::unique_lock lock(mu, std::defer_lock);
	if (!(wait ? lock.try_lock_for(long_change) : lock.try_lock())) return busy();
	auto disk = look();
	if (!disk) return unavailable("none in the slot");
	if (point(disk) != Point::current) {
		if (remembered("ejected") == disk->sequence) return unavailable("ejected");
		if (auto e = mount_volume(*disk)) return e;
	}
	root = ::open(mount_point.c_str(), O_PATH | O_DIRECTORY | O_CLOEXEC);
	return root < 0 ? unavailable(go::errno_text(errno)) : Error{};
}

std::uint64_t sequence_of(int root)
{
	struct stat st{};
	if (::fstat(root, &st) != 0) return 0;
	// What is mounted or open keeps its number, so this is the disk itself and not one that came to its name since.
	const std::string sys = sys_numbers + "/" + std::to_string(major(st.st_dev)) + ":" + std::to_string(minor(st.st_dev));
	auto now = number(text(sys + "/diskseq"));
	return now ? now : number(text(sys + "/../diskseq"));   // of a partition's disk
}

Error same(int root, std::uint64_t sequence)
{
	auto now = sequence_of(root);
	if (!now) return unavailable("it was taken out");
	return now == sequence ? Error{} : Error::of("SD card: another card is in the slot", "changed");
}

Error Reading::take(std::uint64_t sequence, int &fd)
{
	std::unique_lock lock(mu, long_change);
	if (!lock) return busy();
	auto disk = look();
	if (!disk || disk->sequence != sequence) return Error::of("SD card: another card is in the slot, or none", "changed");
	if (reading == sequence) return checking();
	if (drive_of(*disk) >= 0 || remembered("shared") == sequence) return Error::of("SD card: the computer has it", "shared");
	// As status() says it: a card with nothing to mount cannot be ejected, though it is remembered after an image.
	bool system = false;
	if (volume(*disk, system) && remembered("ejected") == sequence) return Error::of("SD card: ejected", "ejected");
	fd = ::open(disk->device().c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) return Error{"SD card: open: " + go::errno_text(errno), errno, {}};
	if (auto e = is(fd, *disk)) return e;
	reading = sequence_ = sequence;
	return {};
}

Reading::~Reading()
{
	// Not under mu: another card may be rewritten for minutes by now.
	if (sequence_) reading.compare_exchange_strong(sequence_, 0);
}

Error mount()
{
	std::unique_lock lock(mu, long_change);
	if (!lock) return busy();
	auto disk = look();
	if (!disk) return unavailable("none in the slot");
	if (point(disk) == Point::current) return {};
	if (auto e = mount_volume(*disk)) return e;
	return remember("ejected", 0);
}

Error eject()
{
	std::unique_lock lock(mu, long_change);
	if (!lock) return busy();
	auto disk = look();
	if (!disk) return unavailable("none in the slot");
	if (drive_of(*disk) >= 0) return Error::of("SD card: the computer has it", "shared");
	if (reading == disk->sequence) return checking();
	if (point(disk) != Point::free)
		if (auto e = unmount()) return e;
	// Without it the next look at the files would mount the card again.
	if (auto e = remember("ejected", disk->sequence)) return e;
	log::info("SD card: ejected");
	return {};
}

Error share(std::uint64_t sequence, const std::function<Error(const std::string &path)> &give)
{
	std::unique_lock lock(mu, std::try_to_lock);
	if (!lock) return busy();
	auto disk = look();
	if (!disk) return unavailable("none in the slot");
	if (disk->sequence != sequence) return Error::of("SD card: another card is in the slot", "changed");
	if (reading == sequence) return checking();
	if (auto used = uses(*disk); !used.empty()) return Error::of("SD card: in use by " + used.front(), "inUse");
	// Open until the drive has it: its number, which the path below leads to, goes to no other card.
	Close c{::open(disk->device().c_str(), O_RDONLY | O_CLOEXEC)};
	if (c.fd < 0) return Error{"SD card: open: " + go::errno_text(errno), errno, {}};
	if (auto e = is(c.fd, *disk)) return e;
	if (point(disk) != Point::free)
		if (auto e = unmount()) return e;
	// First: what the computer changes must not be read from an old partition table, whatever happens in between.
	if (auto e = remember("shared", disk->sequence)) return e;
	if (auto e = give("/proc/self/fd/" + std::to_string(c.fd))) return e;
	log::info("SD card: given to the computer");
	return remember("ejected", 0);
}

Error take_back()
{
	std::unique_lock lock(mu, long_change);
	if (!lock) return busy();
	auto disk = find();
	drop_stale(disk);
	return take_back(disk, true);
}

int shared_drive()
{
	auto disk = find();
	return disk ? drive_of(*disk) : -1;
}

void watch()
{
	// Whoever holds it looks too.
	std::unique_lock lock(mu, std::try_to_lock);
	if (lock) (void)look();
}

Error rewrite(std::uint64_t sequence, const std::function<Error(int fd, const Disk &disk)> &write)
{
	std::optional<osupdate::UpdateLock> update;
	std::unique_lock lock(mu, long_change);
	if (!lock) return busy();
	std::optional<Disk> disk;
	if (auto e = replace(sequence, write, disk, update)) return e;
	// It is for somewhere else: nothing here mounts it until the user connects it.
	return remember("ejected", sequence);
}

Error format(std::uint64_t sequence)
{
	std::optional<osupdate::UpdateLock> update;
	std::unique_lock lock(mu, long_change);
	if (!lock) return busy();
	std::optional<Disk> disk;
	if (auto e = replace(sequence, write_table, disk, update)) return e;
	// The kernel has the partition when the ioctl returns; its node appears shortly after.
	const Volume v{disk->name + "p1", "exfat", disk->bytes - first_sector * sector};
	const std::string sys = sys_block + "/" + disk->name + "/" + v.name;
	struct stat st{};
	for (int i = 0; i < 50 && ::stat(v.device().c_str(), &st) != 0; i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
	// Checked and kept open until the end. mkfs.exfat gets this descriptor and not the name, which goes to the next card:
	// it opens the same device number again, and the kernel gives that to no other disk while this one is open.
	Close partition{::open(v.device().c_str(), O_RDONLY | O_CLOEXEC)};
	__u64 bytes = 0;
	if (partition.fd < 0 || ::fstat(partition.fd, &st) != 0 || !S_ISBLK(st.st_mode))
		return Error::of("SD card: the kernel does not show the new partition");
	if (auto e = is(partition.fd, *disk)) return e;
	if (number(text(sys + "/start")) != first_sector || ::ioctl(partition.fd, BLKGETSIZE64, &bytes) != 0 || bytes != v.bytes)
		return Error::of("SD card: the kernel does not show the new partition");
	auto r = process::run({"mkfs.exfat", "-L", "NANOKVM-SD", "/proc/" + std::to_string(::getpid()) + "/fd/" + std::to_string(partition.fd)},
	                      {.timeout = std::chrono::minutes(5), .cancel = loop::stop_flag()});
	if (!r.ok()) return Error::of("SD card: mkfs.exfat: " + (r.started ? go::trim_space(r.output) : r.error));
	if (::fsync(partition.fd) != 0) return Error{"SD card: sync: " + go::errno_text(errno), errno, {}};
	return mount_volume(*disk);
}

} // namespace nkos::storage::card
