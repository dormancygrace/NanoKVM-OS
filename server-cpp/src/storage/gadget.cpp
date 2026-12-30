// The virtual drive and the images of /data, as the Go server's service/storage/image.go and image_guard.go: which
// files may go on the drive, what is on it, putting an image in or taking it out (the drive's type and name, the
// reconnection the computer needs when they change), and the check that an image being replaced or deleted is in
// no drive. Also the cancellation tokens the remote sources share.

#include "storage/card.hpp"
#include "storage/internal.hpp"

#include "common/log.hpp"
#include "common/loop.hpp"
#include "system/journal.hpp"
#include "usb/core_hooks.hpp"
#include "video/audio.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <climits>
#include <cstdlib>
#include <dirent.h>
#include <fcntl.h>
#include <format>
#include <functional>
#include <future>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace nkos::storage {

// --- Context, Event ---

std::shared_ptr<Context> Context::make(std::shared_ptr<Context> parent, SteadyClock::time_point deadline)
{
	auto c = std::make_shared<Context>();
	c->deadline_ = deadline;
	if (parent) {
		c->deadline_ = std::min(deadline, parent->deadline_);
		c->parent_ = parent;
		std::weak_ptr<Context> weak = c;
		c->parent_hook_ = parent->on_cancel([weak] {
			if (auto child = weak.lock()) child->cancel();
		});
	}
	return c;
}

Context::~Context()
{
	if (parent_ && !canceled_) parent_->stop(parent_hook_);
}

void Context::cancel()
{
	std::vector<std::pair<std::uint64_t, std::function<void()>>> hooks;
	{
		std::lock_guard lock(mu_);
		if (canceled_) return;
		canceled_ = true;
		hooks.swap(hooks_);
	}
	for (auto &[id, f] : hooks) f();
	if (parent_) parent_->stop(parent_hook_);
}

bool Context::canceled() const
{
	std::lock_guard lock(mu_);
	return canceled_;
}

std::uint64_t Context::on_cancel(std::function<void()> f)
{
	{
		std::lock_guard lock(mu_);
		if (!canceled_) {
			hooks_.emplace_back(next_, std::move(f));
			return next_++;
		}
	}
	f();
	return 0;
}

bool Context::stop(std::uint64_t id)
{
	std::function<void()> removed;  // destroyed after the lock: what a hook captured may own another context
	std::lock_guard lock(mu_);
	for (auto it = hooks_.begin(); it != hooks_.end(); ++it)
		if (it->first == id) {
			removed = std::move(it->second);
			hooks_.erase(it);
			return true;
		}
	return false;
}

void Event::fire()
{
	std::vector<std::pair<std::uint64_t, std::function<void()>>> subs;
	{
		std::lock_guard lock(mu_);
		if (fired_) return;
		fired_ = true;
		subs.swap(subs_);
	}
	cv_.notify_all();
	std::lock_guard running(fire_mu_);
	for (auto &[id, f] : subs) f();
}

bool Event::fired() const
{
	std::lock_guard lock(mu_);
	return fired_;
}

void Event::wait()
{
	std::unique_lock lock(mu_);
	cv_.wait(lock, [this] { return fired_; });
}

bool Event::wait_until(SteadyClock::time_point t)
{
	std::unique_lock lock(mu_);
	return cv_.wait_until(lock, t, [this] { return fired_; });
}

std::uint64_t Event::subscribe(std::function<void()> f)
{
	{
		std::lock_guard lock(mu_);
		if (!fired_) {
			subs_.emplace_back(next_, std::move(f));
			return next_++;
		}
	}
	f();
	return 0;
}

void Event::unsubscribe(std::uint64_t id)
{
	{
		std::lock_guard lock(mu_);
		std::erase_if(subs_, [id](const auto &s) { return s.first == id; });
	}
	// A subscriber may be running on the firing thread: it returns before what it uses can go.
	std::lock_guard running(fire_mu_);
}

// --- Gadget ---

std::mutex &gadget_mutex()
{
	static std::mutex m;
	return m;
}

namespace {

std::string read_or_empty(const std::string &path)
{
	std::string data;
	(void)go::read_file(path, data);
	return data;
}

std::string trim_right_newlines(std::string s)
{
	while (!s.empty() && s.back() == '\n') s.pop_back();
	return s;
}

bool is_symlink(const std::string &path)
{
	struct stat st{};
	return ::lstat(path.c_str(), &st) == 0 && S_ISLNK(st.st_mode);
}

} // namespace

Error hid_mode(std::string &mode)
{
	std::string data;
	if (auto e = go::read_file(gadget_dir + "/bcdDevice", data)) return e;
	std::string key = go::trim_space(data);
	static const std::map<std::string, std::string> modes{
		{"0x0510", "normal"}, {"0x0511", "normal"}, {"0x0623", "hid-only"}, {"0x0624", "hid-only"},
		{"0x0710", "normal"}, {"0x0711", "normal"}, {"0x0720", "hid-only"}, {"0x0721", "hid-only"}};
	auto it = modes.find(key);
	if (it == modes.end()) return Error::of("invalid mode flag");
	mode = it->second;
	if (mode == "hid-only") {
		std::string config = gadget_dir + "/configs/c.1";
		DIR *d = ::opendir(config.c_str());
		if (!d) return Error::of("read USB configuration: " + go::path_error("open", config, errno));
		std::vector<std::string> names;
		while (dirent *e = ::readdir(d))
			if (std::string n = e->d_name; n != "." && n != "..") names.push_back(n);
		::closedir(d);
		std::sort(names.begin(), names.end());
		for (const auto &name : names) {
			std::string path = config + "/" + name;
			if (!is_symlink(path)) continue;
			char target[PATH_MAX];
			ssize_t n = ::readlink(path.c_str(), target, sizeof target - 1);
			if (n < 0) return Error::of("read USB function: " + go::path_error("readlink", path, errno));
			std::string function = go::base(std::string(target, static_cast<std::size_t>(n)));
			for (const char *p : {"rndis.", "ncm.", "mass_storage.", "uac1."})
				if (function.starts_with(p)) {
					mode = "normal";
					return {};
				}
		}
	}
	return {};
}

std::string inquiry(const std::string &kind)
{
	auto valid = [](const std::string &s, std::size_t limit) {
		if (s.size() > limit || go::trim_space(s) != s) return false;
		for (unsigned char b : s)
			if (b < 32 || b > 126) return false;
		return true;
	};
	auto read = [&](const char *name, std::size_t limit) -> std::string {
		int fd = ::open((usb_flags_dir + "/" + name).c_str(), O_RDONLY | O_CLOEXEC);
		if (fd < 0) return {};
		std::string data;
		char buf[64];
		while (data.size() < limit + 2) {
			ssize_t n = ::read(fd, buf, std::min(sizeof buf, limit + 2 - data.size()));
			if (n < 0 && errno == EINTR) continue;
			if (n < 0) {
				::close(fd);
				return {};
			}
			if (n == 0) break;
			data.append(buf, static_cast<std::size_t>(n));
		}
		::close(fd);
		if (data.ends_with('\n')) data.pop_back();
		return valid(data, limit) ? data : std::string();
	};
	std::string vendor = read("usb.storage.vendor", 8), image = read("usb.storage.image", 16),
	            setup = read("usb.storage.setup", 16), user = read("usb.storage.user", 16);
	if (vendor.empty()) vendor = "NanoKVM";
	if (setup.empty()) setup = "Setup Disk";
	if (user.empty()) user = "User Disk";
	std::string product = image;
	if (kind == "setup") product = setup;
	else if (kind == "user") product = user;
	else if (kind == "cdrom") product = product.empty() ? "USB CD/DVD-ROM" : product;
	else if (kind == "remote") product = product.empty() ? "Remote ISO" : product;
	else product = product.empty() ? "USB Mass Storage" : product;
	auto pad = [](std::string s, std::size_t width) {
		std::size_t runes = go::runes(s).size();
		if (runes < width) s.append(width - runes, ' ');
		return s;
	};
	return pad(vendor, 8) + pad(product, 16) + "0520";
}

ImageDrivePaths image_drive(int drive)
{
	if (drive == 0) return {mount_device, cdrom_flag, ro_flag, inquiry_string, forced_eject_device,
	                       nbd_device, nbd_pid, nbd_max_sectors};
	std::string lun = go::dir(go::dir(mount_device)) + "/lun." + std::to_string(drive + 2);
	std::string nbd = "nbd" + std::to_string(drive);
	return {lun + "/file", lun + "/cdrom", lun + "/ro", lun + "/inquiry_string", lun + "/forced_eject",
	        go::dir(nbd_device) + "/" + nbd, go::dir(go::dir(nbd_pid)) + "/" + nbd + "/pid",
	        go::dir(go::dir(go::dir(nbd_max_sectors))) + "/" + nbd + "/queue/max_sectors_kb"};
}

bool remote_drive_available(int drive)
{
	// The parameter is installed before nbd_init registers its devices. Missing
	// nodes during that window do not describe a legacy single-device module.
	std::string data;
	if (go::read_file(nbd_module + "/parameters/nbds_max", data)) return true;
	data = go::trim_space(data);
	int count = 0;
	auto [end, ec] = std::from_chars(data.data(), data.data() + data.size(), count);
	if (ec != std::errc() || end != data.data() + data.size() || count < 0) return true;
	return drive < count;
}

Error usb_storage_presented(bool &presented)
{
	presented = false;
	struct stat st{};
	if (::lstat(usb_storage_link.c_str(), &st) != 0) {
		if (errno == ENOENT) return {};
		return Error::path("lstat", usb_storage_link, errno);
	}
	if (!S_ISLNK(st.st_mode)) return Error::of("USB storage function is not linked");
	std::string udc;
	if (auto e = go::read_file(usb_gadget_udc, udc)) return e;
	presented = !go::trim_space(udc).empty();
	return {};
}

Error image_drive_status(int drive, ImageDriveStatus &status)
{
	status = {};
	auto d = image_drive(drive);
	std::string file, cdrom;
	if (auto e = go::read_file(d.file, file)) return e;
	if (auto e = go::read_file(d.cdrom, cdrom)) return e;
	status.file = go::trim_space(file);
	if (status.file == "/dev/mmcblk0p3") status.file.clear();
	status.available = true;
	status.cdrom = go::trim_space(cdrom) == "1";
	status.remote_available = remote_drive_available(drive);
	return {};
}

Error require_active_usb_storage(int drive)
{
	if (drive < 0 || drive >= image_drive_count) return Error::of("invalid drive");
	std::string udc;
	if (auto e = go::read_file(usb_gadget_udc, udc)) return Error::of("read USB controller binding: " + e.text);
	if (go::trim_space(udc).empty()) return Error::of("USB gadget is not bound");
	struct stat st{};
	if (::lstat(usb_storage_link.c_str(), &st) != 0)
		return Error::of("read USB storage link: " + go::path_error("lstat", usb_storage_link, errno));
	if (!S_ISLNK(st.st_mode)) return Error::of("USB storage function is not linked");
	auto d = image_drive(drive);
	for (const auto *path : {&d.file, &d.forced_eject, &d.ro, &d.cdrom, &d.inquiry})
		if (::stat(path->c_str(), &st) != 0)
			return Error::of("read USB storage attribute " + go::base(*path) + ": " + go::path_error("stat", *path, errno));
	return {};
}

std::string drive_not_added(int drive)
{
	if (drive <= 0 || drive >= image_drive_count) return "";
	struct stat st{};
	if (::lstat(usb_storage_link.c_str(), &st) != 0 || !S_ISLNK(st.st_mode)) return "";
	if (::stat(go::dir(image_drive(drive).file).c_str(), &st) == 0 || errno != ENOENT) return "";
	return std::format("Add Drive {} in the Images menu first", drive + 1);
}

Error eject_local_image(bool force, int drive)
{
	auto d = image_drive(drive);
	auto e = go::write_file(d.file, "\n", 0666);
	if (!e || !force) return e;
	if (auto f = go::write_file(d.forced_eject, "1\n", 0666))
		return Error::of("normal eject failed: " + e.text + "; forced eject failed: " + f.text);
	return {};
}

void DriveRestore::operator()() const
{
	for (std::size_t i = 0; i < paths.size(); i++)
		if (auto e = go::write_file(paths[i], old[i], 0666))
			log::error("put the drive's {} back: {}", go::base(paths[i]), e.text);
}

Error set_drive(bool cdrom, const std::string &name, bool &changed, DriveRestore &restore, int drive)
{
	auto d = image_drive(drive);
	std::string flag = cdrom ? "1" : "0";
	DriveRestore r;
	r.paths = {d.ro, d.cdrom, d.inquiry};
	// Only the drive's type needs a new enumeration: the computer chooses its disk or optical driver when it scans
	// the device. The name is read again with every INQUIRY; a new one alone is shown after the next enumeration.
	std::string before = go::trim_space(read_or_empty(d.cdrom));
	for (const auto &path : r.paths) r.old.push_back(trim_right_newlines(read_or_empty(path)));
	const std::string values[] = {flag, flag, name};
	for (std::size_t i = 0; i < 3; i++)
		if (auto e = go::write_file(r.paths[i], values[i], 0666)) {
			r();
			restore = {};
			changed = false;
			return Error::of(go::base(r.paths[i]) + ": " + e.text);
		}
	changed = go::trim_space(read_or_empty(d.cdrom)) != before;
	restore = std::move(r);
	return {};
}

namespace {

std::string udc_state(const std::string &controller)
{
	return go::trim_space(read_or_empty("/sys/class/udc/" + controller + "/state"));
}

// Waits until the controller's state is `state` (or, with `unlike`, anything else); false after `limit`.
bool wait_udc_state(const std::string &controller, const std::string &state, bool unlike, std::chrono::milliseconds limit)
{
	auto end = std::chrono::steady_clock::now() + limit;
	for (;;) {
		if ((udc_state(controller) == state) != unlike) return true;
		if (std::chrono::steady_clock::now() >= end) return false;
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}

// ALSA lets the audio function go while the gadget is unbound; the listeners keep their subscription.
void on_loop(std::function<void()> f)
{
	std::promise<void> done;
	auto fut = done.get_future();
	loop::post([&done, &f] {
		f();
		done.set_value();
	});
	fut.wait();
}

} // namespace

Error reconnect_usb()
{
	std::string controller;
	if (auto e = go::read_file(usb_gadget_udc, controller)) return e;
	controller = go::trim_space(controller);
	if (controller.empty()) return Error::of("USB gadget is not connected");
	bool configured = udc_state(controller) == "configured";
	// No request may be left on an endpoint the controller has to stop (dwc2: "End Point Request ERROR: -108",
	// "ep_stop_xfr: timeout"): the audio capture pauses (its listeners stay) and the HID writers keep their devices
	// closed until the gadget is back.
	on_loop(video::audio::pause);
	auto release_hid = input::hid::hold_closed();
	Error err;
	for (int attempt = 0; attempt < 2; attempt++) {
		if ((err = go::write_file(usb_gadget_udc, "\n", 0600))) break;
		// The computer must see the device leave before it comes back; a port passed through to a virtual machine
		// is captured again only after it noticed the detach (100 ms left the controller "not attached").
		bool detached = wait_udc_state(controller, "not attached", false, std::chrono::seconds(2));
		std::this_thread::sleep_for(rebind_pause);
		if ((err = go::write_file(usb_gadget_udc, controller, 0600))) break;
		if (!configured) break;  // no computer had configured it: nothing to wait for
		// A reconnect counts only as a detach followed by a new configuration.
		if (detached && wait_udc_state(controller, "configured", false, std::chrono::seconds(5))) break;
		if (attempt == 0) log::warn("USB device not {} after the rebind; rebinding once more", detached ? "configured again" : "detached");
		else err = Error::of(detached ? "the computer did not configure the USB device again" : "the USB controller did not detach");
	}
	// Never leave the gadget unbound.
	if (err) {
		std::string now;
		if (!go::read_file(usb_gadget_udc, now) && go::trim_space(now).empty())
			if (auto e = go::write_file(usb_gadget_udc, controller, 0600)) log::error("bind the USB gadget again: {}", e.text);
	}
	release_hid();
	loop::post(video::audio::resume);
	return err;
}

bool dvd_supported(int drive) { return go::exists(go::dir(image_drive(drive).file) + "/dvd"); }

Error validate_image(std::uint64_t size)
{
	if (size < 32768 || size > max_image_size || size % 2048 != 0)
		return Error::of("ISO size must be 2048-byte aligned, between 32 KiB and 512 GiB");
	return {};
}

Error validate_optical(std::uint64_t size, bool dvd)
{
	if (auto e = validate_image(size)) return e;
	if (size < 300 * 2048) return Error::of("CD/DVD images must be at least 600 KiB");
	if (size > max_optical_size) return Error::of("CD/DVD images cannot exceed 31.625 GiB");
	if (!dvd && size > legacy_optical_size) return Error::of("Update the device kernel to enable large DVD images");
	return {};
}

MountError mount_local_image(const std::string &file, bool cdrom, bool force, int drive)
{
	if (drive < 0 || drive >= image_drive_count) return {-1, "invalid drive"};
	auto d = image_drive(drive);
	std::unique_lock h(gadget_mutex());
	if (auto e = require_active_usb_storage(drive)) {
		log::warn("USB storage is unavailable: {}", e.text);
		if (auto missing = drive_not_added(drive); !missing.empty()) return {-3, missing};
		return {-3, "Enable USB storage before mounting an image"};
	}
	if (!file.empty() && cdrom) {
		struct stat st{};
		if (::stat(file.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return {-2, "Cannot read the selected optical image"};
		if (auto e = validate_optical(static_cast<std::uint64_t>(st.st_size), dvd_supported(drive))) return {-2, e.text};
	}
	if (!file.empty() && !file.starts_with(netboot_dir + "/"))
		if (auto e = image_unused(file, drive)) return {-2, e.text, true};
	bool replaced = !go::trim_space(read_or_empty(d.file)).empty();
	if (auto e = eject_local_image(force, drive)) {
		log::error("unmount file failed: {}", e.text);
		return {-4, "unmount image failed"};
	}
	// Without a file the drive stays empty (no medium), and stays what it was: an empty disk or CD drive.
	if (file.empty()) return {};
	std::string kind = cdrom ? "cdrom" : "disk";
	bool changed = false;
	DriveRestore restore;
	if (auto e = set_drive(cdrom, inquiry(kind), changed, restore, drive)) {
		log::error("set the drive to {} failed: {}", kind, e.text);
		return {-2, "set drive mode failed"};
	}
	if (replaced && !changed) {
		// The computer must see the drive empty between two media; keyboard and mouse go on meanwhile.
		h.unlock();
		std::this_thread::sleep_for(medium_swap_pause);
		h.lock();
		if (auto e = require_active_usb_storage(drive)) {
			log::warn("USB storage went away during the medium change: {}", e.text);
			return {-3, "Enable USB storage before mounting an image"};
		}
		// It may have been taken in the meantime.
		if (!file.starts_with(netboot_dir + "/"))
			if (auto e = image_unused(file, drive)) return {-2, e.text, true};
	}
	// The kernel refuses some files image_file accepts (an empty one).
	if (auto e = go::write_file(d.file, file, 0666)) {
		log::error("mount file {} failed: {}", file, e.text);
		restore();
		return {-2, "mount image failed"};
	}
	if (!changed) return {};
	if (auto e = reconnect_usb()) {
		log::error("reconnect USB failed: {}", e.text);
		if (!eject_local_image(true, drive)) restore();
		return {-2, "reconnect USB failed"};
	}
	return {};
}

Error image_file(const std::string &name, std::string &out)
{
	static const Error invalid = Error::of("invalid image");
	std::string path = go::clean(name);
	std::string lower = go::to_lower(path);
	// /data or the memory card of a NanoKVM Pro (storage/card.hpp), where something is mounted there.
	const std::string &root = path.starts_with(card::mount_point + "/") ? card::mount_point : image_directory;
	if (!path.starts_with(root + "/") || !(lower.ends_with(".iso") || lower.ends_with(".img"))) return invalid;
	std::string rest = path.substr(root.size());
	for (std::size_t start = 0;;) {
		auto slash = rest.find('/', start);
		if (rest.compare(start, 1, ".") == 0) return invalid;
		if (slash == std::string::npos) break;
		start = slash + 1;
	}
	char resolved[PATH_MAX];
	if (!::realpath(path.c_str(), resolved) || path != resolved) return invalid;
	struct stat st{};
	if (::stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return invalid;
	out = path;
	return {};
}

namespace {

// filepath.Walk below a directory already reported: lexical order, no link followed, hidden directories skipped.
Error walk(const std::string &dir, std::vector<std::string> &images, std::map<std::string, std::int64_t> &sizes)
{
	DIR *d = ::opendir(dir.c_str());
	if (!d) return Error::path("open", dir, errno);
	std::vector<std::string> names;
	errno = 0;
	while (dirent *e = ::readdir(d))
		if (std::string n = e->d_name; n != "." && n != "..") names.push_back(n);
	::closedir(d);
	std::sort(names.begin(), names.end());
	for (const auto &name : names) {
		std::string path = dir + "/" + name;
		struct stat st{};
		if (::lstat(path.c_str(), &st) != 0) return Error::path("lstat", path, errno);
		if (S_ISDIR(st.st_mode)) {
			if (name.starts_with(".")) continue;
			if (auto e = walk(path, images, sizes)) return e;
		} else {
			std::string file;
			if (!image_file(path, file)) {
				images.push_back(path);
				sizes[path] = st.st_size;
			}
		}
	}
	return {};
}

} // namespace

Error list_images(std::vector<std::string> &images, std::map<std::string, std::int64_t> &sizes, std::uint64_t *card)
{
	images.clear();
	sizes.clear();
	struct stat st{};
	if (::lstat(image_directory.c_str(), &st) != 0) return Error::path("lstat", image_directory, errno);
	if (!S_ISDIR(st.st_mode)) {
		std::string file;
		if (!image_file(image_directory, file)) {
			images.push_back(image_directory);
			sizes[image_directory] = st.st_size;
		}
		return {};
	}
	if (auto e = walk(image_directory, images, sizes)) return e;
	// The card's follow those of /data. A card that cannot be read does not hide them.
	int root = -1;
	if (!card::slot() || card::open(root, false)) return {};
	if (card) *card = card::sequence_of(root);
	if (auto e = walk(card::mount_point, images, sizes)) log::warn("images of the SD card: {}", e.text);
	::close(root);
	return {};
}

Error mounted_image(std::string &image, int drive)
{
	image.clear();
	std::string mode;
	if (hid_mode(mode)) return Error::of("get HID mode failed");
	if (mode == "hid-only") return {};
	std::string content;
	if (auto e = go::read_file(image_drive(drive).file, content)) return e;
	image = go::trim_space(content);
	// The eMMC partition of older images counts as no image.
	if (image == "/dev/mmcblk0p3") image.clear();
	return {};
}

namespace {

Error different_image(const std::string &path, const std::string &backing)
{
	if (backing.empty()) return {};
	Error busy = Error::of(go::base(path) + " is in use by USB storage; eject it before deleting or replacing it", "in-use");
	if (go::equal_fold(go::clean(path), go::clean(backing))) return busy;
	// Hard links and other spellings of a name may be the same file.
	struct stat target{}, source{};
	if (::stat(path.c_str(), &target) != 0) {
		if (errno == ENOENT) return {};
		return Error::path("stat", path, errno);
	}
	if (::stat(backing.c_str(), &source) != 0) {
		if (errno == ENOENT) return {};
		return Error::path("stat", backing, errno);
	}
	if (target.st_dev == source.st_dev && target.st_ino == source.st_ino) return busy;
	return {};
}

void sync_image_dir(const std::string &path)
{
	std::string dir = go::dir(path);
	int fd = ::open(dir.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		log::warn("sync directory of {}: {}", go::base(path), go::path_error("open", dir, errno));
		return;
	}
	if (::fsync(fd) != 0) log::warn("sync directory of {}: {}", go::base(path), go::path_error("sync", dir, errno));
	::close(fd);
}

} // namespace

// The files of the virtual drives, the user disk and the drive set up for the next start, "" for an empty one.
static Error used_media(std::vector<std::string> &files, int except_drive = -1)
{
	std::string function = go::dir(go::dir(mount_device));
	DIR *d = ::opendir(function.c_str());
	if (!d && errno != ENOENT) return Error::of("read USB storage state: " + go::path_error("open", function, errno));
	std::vector<std::string> luns;
	if (d) {
		while (dirent *e = ::readdir(d)) {
			std::string n = e->d_name;
			struct stat st{};
			if (n.starts_with("lun.") && ::lstat((function + "/" + n).c_str(), &st) == 0 && S_ISDIR(st.st_mode))
				luns.push_back(n);
		}
		::closedir(d);
		std::sort(luns.begin(), luns.end());
	}
	for (const auto &lun : luns) {
		if (except_drive >= 0 && lun == go::base(go::dir(image_drive(except_drive).file))) continue;
		std::string data;
		if (auto e = go::read_file(function + "/" + lun + "/file", data)) return Error::of("read USB medium: " + e.text);
		files.push_back(go::trim_space(data));
	}
	for (const char *marker : {"usb.disk0", "usb.userdisk"}) {
		if (except_drive == 0 && std::string_view(marker) == "usb.disk0") continue;
		std::string data;
		if (auto e = go::read_file(usb_flags_dir + "/" + marker, data); e && e.sys != ENOENT)
			return Error::of("read USB configuration: " + e.text);
		files.push_back(go::trim_space(data));
	}
	return {};
}

// The image that an ImageReservation keeps. Under the gadget lock.
static std::optional<std::pair<dev_t, ino_t>> reserved_image;

static bool reserved(const struct stat &st) { return reserved_image && *reserved_image == std::pair(st.st_dev, st.st_ino); }

Error ImageReservation::take(int fd)
{
	std::lock_guard h(gadget_mutex());
	struct stat st{};
	if (::fstat(fd, &st) != 0) return Error::of("stat the image: " + go::errno_text(errno));
	if (reserved_image) return Error::of("another image is being written to the SD card", "in-use");
	if (auto e = image_unused("/proc/self/fd/" + std::to_string(fd))) return e;
	reserved_image = {st.st_dev, st.st_ino};
	held_ = true;
	return {};
}

ImageReservation::~ImageReservation()
{
	if (!held_) return;
	std::lock_guard h(gadget_mutex());
	reserved_image.reset();
}

Error image_unused(const std::string &path, int except_drive)
{
	if (struct stat st{}; ::stat(path.c_str(), &st) == 0 && reserved(st))
		return Error::of(go::base(path) + " is being written to the SD card", "in-use");
	std::vector<std::string> files;
	if (auto e = used_media(files, except_drive)) return e;
	for (const auto &file : files)
		if (auto e = different_image(path, file)) return e;
	return {};
}

Error folder_unused(const std::string &path)
{
	struct stat folder{}, above{};
	if (::stat(path.c_str(), &folder) != 0) return Error::path("stat", path, errno);
	std::vector<std::string> files;
	if (auto e = used_media(files)) return e;
	for (const auto &file : files)
		for (std::string at = file; at.starts_with('/') && at != "/";) {
			at = go::dir(at);
			if (::stat(at.c_str(), &above) == 0 && above.st_dev == folder.st_dev && above.st_ino == folder.st_ino)
				return Error::of(go::base(file) + " is in use by USB storage; eject it before moving or deleting its folder", "in-use");
		}
	return {};
}

Error check_image_unused(const std::string &path)
{
	std::lock_guard h(gadget_mutex());
	return image_unused(path);
}

Error sync_file(const std::string &path)
{
	int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) return Error::path("open", path, errno);
	Error err;
	if (::fsync(fd) != 0) err = Error::path("sync", path, errno);
	::close(fd);
	return err;
}

Error install_image(const std::function<bool()> &canceled, const std::string &temp, const std::string &dest)
{
	{
		std::lock_guard h(gadget_mutex());
		if (auto e = image_unused(dest)) return e;
		if (canceled && canceled()) return Error::of("context canceled", "canceled");
		if (auto e = go::rename(temp, dest)) return e;
	}
	sync_image_dir(dest);
	return {};
}

Error remove_image(const std::string &path)
{
	{
		std::lock_guard h(gadget_mutex());
		if (auto e = image_unused(path)) return e;
		if (auto e = go::remove(path)) return e;
	}
	sync_image_dir(path);
	return {};
}

void record_medium(const std::string &actor, const std::string &image)
{
	if (image.empty()) return system::journal::action("action.media-ejected", {}, actor);
	system::journal::action("action.media-inserted", {{"image", go::base(image)}}, actor);
}

bool json_content_type(const std::string &content_type)
{
	std::string type = go::to_lower(content_type);
	return go::trim_space(type.substr(0, type.find(';'))) == "application/json";
}

Service &service()
{
	static Service s;
	return s;
}

std::string image_drive_busy(int drive)
{
	std::string file;
	if (auto e = go::read_file(image_drive(drive).file, file)) return e.sys == ENOENT ? "" : e.text;
	if (go::trim_space(file).empty()) return "";
	return std::format("Drive {} holds an image: eject it first", drive + 1);
}

int image_drives_present()
{
	int count = 1;
	for (int drive = 1; drive < image_drive_count; drive++) {
		struct stat st{};
		if (::stat(go::dir(image_drive(drive).file).c_str(), &st) == 0) count = drive + 1;
		else if (errno != ENOENT) return -1;
	}
	return count;
}

} // namespace nkos::storage
