// The image routes of the virtual drive, as the Go server's service/storage/image.go: the images of /data the
// drive can take, the image on it, whether it is shown as an optical drive, putting one in or taking it out, and
// deleting one. Also the routes' entry point for the whole family.

#include "storage/card.hpp"
#include "storage/data_files.hpp"
#include "storage/internal.hpp"
#include "storage/storage.hpp"

#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"

#include <charconv>

namespace nkos::storage {

void add_remote_routes(http::Router &router);
void add_netboot_routes(http::Router &router);
void add_user_disk_routes(http::Router &router);
void add_data_file_routes(http::Router &router);
void add_download_routes(http::Router &router);
void cleanup_remote();
void cleanup_netboot();
void cleanup_user_disk();

std::optional<int> request_drive(const http::Request &req)
{
	std::string value = req.query_value("drive");
	if (value.empty()) return 0;
	if (value.size() != 1 || value[0] < '0' || value[0] >= '0' + image_drive_count) return std::nullopt;
	return value[0] - '0';
}

namespace {

// The memory card the page showed (sequence), 0 without one.
std::uint64_t request_card(const http::Request &req)
{
	std::uint64_t sequence = 0;
	return files::parse_sequence(req.query_value("sequence"), sequence) ? sequence : 0;
}

std::string web_actor(const http::Request &req) { return req.auth ? req.auth->username + " (web)" : std::string(); }

// mountImageLocked: callers hold the service lock.
MountError mount_image_locked(const std::string &name, bool cdrom, bool force, std::string &file, int drive = 0)
{
	Service &s = service();
	if (s.drives[drive].remote) return {-2, "Disconnect remote media before mounting another image", true};
	if (s.drives[drive].netboot) return {-2, "Turn off network boot before mounting another image", true};
	if (force && !name.empty()) return {-1, "force is only valid when ejecting an image"};
	file.clear();
	if (!name.empty() && image_file(name, file)) return {-2, "invalid image"};
	return mount_local_image(file, cdrom, force, drive);
}

// The card in the slot as a USB disk of the computer, in a free drive: a disk rather than an optical one, whose change
// of type would reconnect USB. The error's tag is a reason for the page.
Error share_card(std::uint64_t sequence)
{
	Service &s = service();
	std::lock_guard lock(s.mu);
	int free = -1;
	{
		std::lock_guard gadget(gadget_mutex());
		if (auto e = require_active_usb_storage()) return Error::of(e.text, "usbOff");
		for (int i = 0; i < image_drive_count; i++) {
			ImageDriveStatus status;
			if (s.drives[i].remote || s.drives[i].netboot || image_drive_status(i, status) || !status.file.empty()) continue;
			if (free < 0) free = i;
			if (status.cdrom) continue;
			free = i;
			break;
		}
	}
	if (free < 0) return Error::of("no free virtual drive", "noDrive");
	return card::share(sequence, [free](const std::string &path) {
		auto e = mount_local_image(path, false, false, free);
		return e ? Error::of(e.msg) : Error{};
	});
}

Error unshare_card(bool force)
{
	{
		std::lock_guard lock(service().mu);
		std::string file;
		if (int drive = card::shared_drive(); drive >= 0)
			if (auto e = mount_image_locked("", false, force, file, drive)) return Error::of(e.msg, e.code == -4 ? "locked" : "");
	}
	return card::take_back();
}

// An image on the memory card: another card may have one of the same name. Keeps the card the page showed in place while
// root is open; nothing to do for the images of /data.
Error hold_card(const std::string &image, std::uint64_t sequence, files::Fd &root)
{
	if (!go::clean(image).starts_with(card::mount_point + "/")) return {};
	if (auto e = card::open(root.fd, false)) return e;
	return card::same(root.fd, sequence);
}

// Every few seconds on a board with a slot: a card may be pulled out with no page open.
void watch_card()
{
	loop::after(std::chrono::seconds(5), [] {
		loop::blocking([] {
			card::watch();
			loop::post(watch_card);
		});
	});
}

std::string images_json(const std::vector<std::string> &images, const std::map<std::string, std::int64_t> &sizes, std::uint64_t card = 0)
{
	std::string files = "null";
	if (!images.empty()) {
		files = "[";
		for (std::size_t i = 0; i < images.size(); i++) files += (i ? "," : "") + gojson::quote(images[i]);
		files += "]";
	}
	std::string s = "{";
	bool first = true;
	for (const auto &[path, size] : sizes) {
		s += (first ? "" : ",") + gojson::quote(path) + ":" + std::to_string(size);
		first = false;
	}
	return "{\"files\":" + files + ",\"sizes\":" + s + "}" + (card ? ",\"card\":\"" + std::to_string(card) + "\"" : "") + "}";
}

} // namespace

std::string images_json_for_check(const std::vector<std::string> &images, const std::map<std::string, std::int64_t> &sizes)
{
	return images_json(images, sizes);
}

void cdrom_answer(http::Response &out, int drive = 0)
{
	std::string content;
	if (go::read_file(image_drive(drive).cdrom, content)) return api::err(out, -1, "read failed");
	std::erase(content, '\n');
	// strconv.ParseInt(s, 10, 64): an optional sign, decimal digits, no overflow.
	std::string_view digits = content;
	bool negative = false;
	if (!digits.empty() && (digits[0] == '+' || digits[0] == '-')) {
		negative = digits[0] == '-';
		digits.remove_prefix(1);
	}
	std::uint64_t magnitude = 0;
	auto [end, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), magnitude);
	bool valid = !digits.empty() && ec == std::errc() && end == digits.data() + digits.size() &&
	             magnitude <= (negative ? 9223372036854775808ull : 9223372036854775807ull);
	if (!valid) return api::err(out, -2, "parse failed");
	std::string value = magnitude == 0 ? "0" : (negative ? "-" : "") + std::to_string(magnitude);
	api::send(out, 0, "success", "{\"cdrom\":" + value + "}");
}

Error mounted_images_status(std::optional<int> drive, std::string &json)
{
	if (drive && (*drive < 0 || *drive >= image_drive_count)) return Error::of("invalid drive");
	std::lock_guard h(gadget_mutex());
	std::array<ImageDriveStatus, image_drive_count> status;
	std::array<std::string, image_drive_count> errors;
	bool presented = false;
	if (auto e = usb_storage_presented(presented)) return e;
	for (int i = 0; presented && i < image_drive_count; i++) {
		if (auto e = image_drive_status(i, status[i])) {
			if (e.sys != ENOENT) errors[i] = e.text;
			if (drive && i == *drive && e.sys != ENOENT) return e;
		}
	}
	// Preserve the legacy requested-drive result even before an upgraded
	// init script has provisioned its peers. Non-ENOENT peer errors stay visible.
	std::string files = "[", available = "[", cdroms = "[", remote = "[", failures = "[";
	for (int i = 0; i < image_drive_count; i++) {
		std::string comma = i ? "," : "";
		files += comma + gojson::quote(status[i].file);
		available += comma + (status[i].available ? "true" : "false");
		cdroms += comma + (status[i].cdrom ? "1" : "0");
		remote += comma + (status[i].remote_available ? "true" : "false");
		failures += comma + gojson::quote(errors[i]);
	}
	json = "{\"presented\":" + std::string(presented ? "true" : "false") + ",\"file\":" + gojson::quote(status[drive.value_or(0)].file) +
	          ",\"driveCount\":" + std::to_string(image_drive_count) + ",\"drives\":" + files +
	          "],\"available\":" + available + "],\"cdroms\":" + cdroms + "],\"remoteAvailable\":" + remote +
	          "],\"errors\":" + failures + "]}";
	return {};
}

void add_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	add_remote_routes(router);
	router.add("GET", "/api/storage/image", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			std::vector<std::string> images;
			std::map<std::string, std::int64_t> sizes;
			std::uint64_t card = 0;
			if (list_images(images, sizes, &card)) return api::err(out, -2, "get images failed");
			api::send(out, 0, "success", images_json(images, sizes, card));
		});
	}, admin));
	router.add("GET", "/api/storage/image/mounted", auth::guarded([](http::Request &req, http::Response &res) {
		auto drive = request_drive(req);
		if (!drive) return api::err(res, -1, "invalid drive");
		std::string all = req.query_value("all");
		if (!all.empty() && all != "1") return api::err(res, -1, "invalid status scope");
		std::optional<int> selected = all == "1" ? std::nullopt : drive;
		http::defer(req, res, [drive = selected](http::Response &out) {
			std::string data;
			if (auto e = mounted_images_status(drive, data)) return api::err(out, -2, e.text);
			api::send(out, 0, "success", data);
		});
	}, admin));
	router.add("POST", "/api/storage/image/mount", auth::guarded([](http::Request &req, http::Response &res) {
		auto drive = request_drive(req);
		if (!drive) return api::err(res, -1, "invalid drive");
		auto params = api::Params::bind(req);
		bool ok = true, ok2 = true, ok3 = true;
		std::optional<std::string> name;
		std::optional<bool> cdrom, force;
		if (params) {
			name = params->string("file", ok);
			cdrom = params->boolean("cdrom", ok2);
			force = params->boolean("force", ok3);
		}
		if (!params || !ok || !ok2 || !ok3) return api::err(res, -1, "invalid arguments");
		std::string actor = web_actor(req);
		http::defer(req, res, [name = name.value_or(""), cdrom = cdrom.value_or(false), force = force.value_or(false),
		                       actor, drive = *drive, card = request_card(req)](http::Response &out) {
			std::string file;
			MountError e;
			{
				std::lock_guard lock(service().mu);
				files::Fd root;
				if (auto held = hold_card(name, card, root)) return api::err(out, -2, held.text);
				e = mount_image_locked(name, cdrom, force, file, drive);
			}
			if (e.conflict) return out.json(409, "{\"code\":" + std::to_string(e.code) + ",\"msg\":" + api::quote(e.msg) + "}");
			if (e) return api::err(out, e.code, e.msg);
			api::ok(out);
			record_medium(actor, file);
			log::debug("mount image {} success", file);
		});
	}, admin));
	router.add("GET", "/api/storage/cdrom", auth::guarded([](http::Request &req, http::Response &res) {
		auto drive = request_drive(req);
		if (!drive) return api::err(res, -1, "invalid drive");
		http::defer(req, res, [drive = *drive](http::Response &out) { cdrom_answer(out, drive); });
	}, admin));
	router.add("POST", "/api/storage/image/delete", auth::guarded([](http::Request &req, http::Response &res) {
		auto params = api::Params::bind(req);
		bool ok = true;
		std::optional<std::string> name;
		if (params) name = params->string(json_content_type(req.header("content-type")) ? "file" : "File", ok);
		if (!params || !ok || !name || name->empty()) return api::err(res, -1, "invalid arguments");
		http::defer(req, res, [name = *name, card = request_card(req)](http::Response &out) {
			std::lock_guard lock(service().mu);
			files::Fd root;
			if (auto held = hold_card(name, card, root)) return api::err(out, -2, held.text);
			std::string file;
			if (image_file(name, file)) return api::err(out, -2, "invalid arguments");
			if (auto e = remove_image(file)) {
				log::error("failed to remove file {}: {}", file, e.text);
				return api::err(out, -3, e.text);
			}
			api::ok(out);
			log::debug("delete image {} success", file);
		});
	}, admin));
	auto card_route = [&](const char *path, const char *medium, Error (*change)(std::uint64_t card, bool force)) {
		router.add("POST", path, auth::guarded([change, medium](http::Request &req, http::Response &res) {
			http::defer(req, res, [change, medium, card = request_card(req), force = req.query_value("force") == "1",
			                       actor = web_actor(req)](http::Response &out) {
				auto e = change(card, force);
				if (!e) {
					record_medium(actor, medium);
					return api::ok(out);
				}
				log::warn("SD card: {}", e.text);
				api::err(out, -3, e.tag.empty() ? "io" : e.tag);
			});
		}, admin));
	};
	card_route("/api/storage/card/share", "SD card", [](std::uint64_t card, bool) { return share_card(card); });
	card_route("/api/storage/card/unshare", "", [](std::uint64_t, bool force) { return unshare_card(force); });
	if (card::slot()) loop::post(watch_card);
	add_netboot_routes(router);
	add_user_disk_routes(router);
	add_data_file_routes(router);
	add_download_routes(router);
}

void cleanup_at_start()
{
	cleanup_netboot();
	cleanup_remote();
	cleanup_user_disk();
}

// --- For the other families ---

std::vector<std::string> images(std::string &error)
{
	std::vector<std::string> list;
	std::map<std::string, std::int64_t> sizes;
	if (auto e = list_images(list, sizes)) error = e.text;
	return list;
}

std::string mounted_image_file(bool &cdrom, std::string &error)
{
	cdrom = false;
	error.clear();
	if (require_active_usb_storage()) {
		error = "USB storage is off: enable it in Settings > USB Gadget";
		return {};
	}
	std::string image;
	if (auto e = mounted_image(image)) {
		error = e.text;
		return image;
	}
	if (image.empty()) return image;
	std::string flag;
	if (auto e = go::read_file(cdrom_flag, flag)) error = e.text;
	cdrom = go::trim_space(flag) == "1";
	return image;
}

std::string mount_image_file(const std::string &name, bool cdrom)
{
	std::string file;
	MountError e;
	{
		std::lock_guard lock(service().mu);
		e = mount_image_locked(name, cdrom, false, file);
	}
	if (!e) record_medium("API", name);
	return e.msg;
}

std::string insert_image_file(const std::string &name, bool cdrom, bool &drive_in_use)
{
	drive_in_use = false;
	std::lock_guard lock(service().mu);
	if (name.empty()) return "invalid image";
	std::string current;
	if (go::read_file(mount_device, current)) return "Cannot read USB storage state";
	if (!go::trim_space(current).empty()) {
		drive_in_use = true;
		return "the virtual drive is in use";
	}
	std::string file;
	MountError e = mount_image_locked(name, cdrom, false, file);
	drive_in_use = e.conflict;
	return e.msg;
}

} // namespace nkos::storage
