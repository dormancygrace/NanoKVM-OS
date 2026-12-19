#include "video/watermark.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/base64.hpp"
#include "common/gojson.hpp"
#include "common/image.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "system/failsafe.hpp"
#include "video/screen.hpp"

#include <glaze/glaze.hpp>
#include <kvm_vision.h>

#include <atomic>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <format>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace nkos::video::watermark {

namespace {

constexpr int ref_width = 1920;
constexpr int max_blocks = 8;
constexpr int max_width = 960, max_height = 270, max_area = max_width * max_height;
constexpr std::size_t max_bytes = 256 << 10, max_total_bytes = 360 << 10, max_file = 512 << 10;
constexpr std::size_t max_request = max_total_bytes / 3 * 4 + (64 << 10);
constexpr int max_margin = 200;
constexpr std::size_t max_design = 8192;
const char *const rgn_device = "/dev/cvi-rgn";

std::mutex mutex;  // the files and the native watermarks

// One of the two watermarks: the HDMI capture's and the USB camera's. Each has its file, its place in the native
// library and its state.
struct Target {
	const char *file;
	const char *name;  // in the log
	int (*set)(const std::uint32_t *argb, const int *geometry, int count, int ref_width, int margin);
	int (*missing)();
	std::atomic<bool> unapplied{false};
	// apply() has run (a start without video runs none).
	std::atomic<bool> applied{false};
	// The saved watermark has blocks and is on; known once the file was read for it.
	std::atomic<bool> active{false}, active_known{false};
	std::atomic<std::uint64_t> changes{0};
};
Target hdmi{"/etc/kvm/watermark.json", "watermark", kvmv_set_watermark, kvmv_watermark_missing};
Target camera{"/etc/kvm/camera_watermark.json", "camera watermark", kvmv_set_camera_watermark,
              kvmv_camera_watermark_missing};

struct Block {
	int x = 0;
	int y = 0;
};
struct Settings {
	bool enabled = false;
	int margin = 24;
	std::string design;
	std::vector<Block> blocks;
};
// The file: the settings and each block's PNG (base64, as Go writes []byte).
struct File {
	bool enabled = false;
	int margin = 24;
	std::string design;
	std::optional<std::vector<Block>> blocks;
	std::optional<std::vector<std::string>> pictures;
};
constexpr glz::opts lenient{.error_on_unknown_keys = false};

std::optional<std::string> validate(const Settings &s)
{
	if (s.margin < 0 || s.margin > max_margin) return std::format("margin must be 0-{}", max_margin);
	if (s.design.size() > max_design) return std::format("design must be at most {} bytes", max_design);
	if (s.blocks.size() > max_blocks) return std::format("at most {} blocks", max_blocks);
	for (auto &b : s.blocks)
		if (b.x < 0 || b.x > 1000 || b.y < 0 || b.y > 1000) return std::string("block places must be 0-1000");
	return std::nullopt;
}

bool write_synced(const std::string &path, const std::string &data);

bool exists(const char *path)
{
	struct stat st{};
	return ::stat(path, &st) == 0 || errno != ENOENT;
}

// The camera had the HDMI capture's watermark until it got its own: a device that has no file for the camera's gets
// one, a copy of the capture's as it is now (with_default: or of no watermark, when the capture has none either), so
// the camera's picture stays as it was and a later change of either leaves the other alone. False when the file is
// still missing. mutex is held.
bool give_camera_its_file_locked(bool with_default)
{
	if (exists(camera.file)) return true;
	std::string raw;
	bool copied = false;
	if (std::ifstream f(hdmi.file, std::ios::binary); f) {
		raw.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
		copied = true;
	} else {
		if (!with_default) return false;
		raw = "{\"enabled\":false,\"margin\":24,\"design\":\"\",\"blocks\":[],\"pictures\":[]}\n";
	}
	if (!write_synced(camera.file, raw)) return false;
	log::info("the camera's watermark starts as {}", copied ? "a copy of the capture's" : "none");
	return true;
}

// The saved settings and each block's picture (empty where missing). mutex is held.
std::pair<Settings, std::vector<std::string>> load_locked(Target &target)
{
	Settings defaults;
	// Without a file of its own (it could not be written either) the camera's is the capture's, as before.
	const char *file = &target == &camera && !give_camera_its_file_locked(false) ? hdmi.file : target.file;
	std::ifstream f(file, std::ios::binary);
	if (!f) return {defaults, {}};
	std::string raw((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
	if (raw.size() > max_file) return {defaults, {}};
	File saved;
	if (glz::read<lenient>(saved, raw)) return {defaults, {}};
	Settings s{saved.enabled, saved.margin, saved.design, saved.blocks.value_or(std::vector<Block>{})};
	if (validate(s)) return {defaults, {}};
	std::vector<std::string> pictures(s.blocks.size());
	if (saved.pictures) {
		for (std::size_t i = 0; i < pictures.size() && i < saved.pictures->size(); i++) {
			auto decoded = base64::decode((*saved.pictures)[i]);
			if (!decoded) return {defaults, {}};  // json.Unmarshal fails on bad base64
			pictures[i] = std::move(*decoded);
		}
	}
	return {s, pictures};
}

// A block's PNG checked and decoded; error set otherwise.
std::optional<image::Rgba> decode_block(const std::string &picture, std::string &error)
{
	if (picture.empty() || picture.size() > max_bytes) {
		error = std::format("a block must be a PNG of at most {} KiB", max_bytes >> 10);
		return std::nullopt;
	}
	auto size = image::sniff(picture) == image::Format::png ? image::size(picture) : std::nullopt;
	if (!size) {
		error = "a block must be a PNG";
		return std::nullopt;
	}
	if (size->width < 2 || size->height < 2 || size->width > max_width || size->height > max_height) {
		error = std::format("a block must be 2x2 to {}x{} pixels", max_width, max_height);
		return std::nullopt;
	}
	auto decoded = image::decode(picture, max_width, max_height);
	if (!decoded) error = "a block must be a PNG";
	return decoded;
}

bool write_synced(const std::string &path, const std::string &data)
{
	std::string tmp = path + ".new";
	int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
	if (fd < 0) return false;
	bool ok = true;
	for (std::size_t off = 0; ok && off < data.size();) {
		ssize_t n = ::write(fd, data.data() + off, data.size() - off);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) ok = false;
		else off += static_cast<std::size_t>(n);
	}
	ok = ok && ::fsync(fd) == 0;
	ok = ::close(fd) == 0 && ok;
	ok = ok && ::rename(tmp.c_str(), path.c_str()) == 0;
	if (!ok) {
		::unlink(tmp.c_str());
		return false;
	}
	std::string dir = path.substr(0, path.rfind('/'));
	int d = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (d >= 0) {
		::fsync(d);
		::close(d);
	}
	return true;
}

// Saves the settings and pictures: pictures[i] empty keeps block i's saved picture, which must exist. Error text, or
// nullopt. The file is replaced in one rename.
std::optional<std::string> save(Target &target, const Settings &s, std::vector<std::optional<std::string>> pictures)
{
	if (auto e = validate(s)) return e;
	if (pictures.size() != s.blocks.size()) return std::string("one picture entry per block");
	std::lock_guard lock(mutex);
	// A change of the capture's watermark is not one of the camera's.
	if (&target == &hdmi && !give_camera_its_file_locked(true))
		return std::format("cannot keep the camera's watermark: {}", std::strerror(errno));
	auto [_, saved] = load_locked(target);
	std::vector<std::string> complete(pictures.size());
	long area = 0;
	std::size_t total = 0;
	for (std::size_t i = 0; i < pictures.size(); i++) {
		std::string picture;
		if (!pictures[i]) {
			if (i >= saved.size() || saved[i].empty()) return std::format("block {} needs a picture", i + 1);
			picture = saved[i];
		} else {
			picture = std::move(*pictures[i]);
		}
		std::string error;
		auto decoded = decode_block(picture, error);
		if (!decoded) return std::format("block {}: {}", i + 1, error);
		area += static_cast<long>(decoded->width) * decoded->height;
		total += picture.size();
		complete[i] = std::move(picture);
	}
	if (area > max_area) return std::format("the blocks together must be at most {} pixels (now {})", max_area, area);
	if (total > max_total_bytes) return std::format("the blocks together must be at most {} KiB of PNG", max_total_bytes >> 10);
	// As Go's json.Marshal of watermarkFile: the settings' fields, then the pictures.
	std::string raw = std::format("{{\"enabled\":{},\"margin\":{},\"design\":{},\"blocks\":[", s.enabled ? "true" : "false",
	                              s.margin, gojson::quote(s.design));
	for (std::size_t i = 0; i < s.blocks.size(); i++)
		raw += std::format("{}{{\"x\":{},\"y\":{}}}", i ? "," : "", s.blocks[i].x, s.blocks[i].y);
	raw += "],\"pictures\":[";
	for (std::size_t i = 0; i < complete.size(); i++) raw += (i ? ",\"" : "\"") + base64::encode(complete[i]) + "\"";
	raw += "]}\n";
	if (raw.size() > max_file) return std::format("the watermark must be at most {} KiB", max_file >> 10);
	if (!write_synced(target.file, raw)) return std::string(std::strerror(errno));
	return std::nullopt;
}

// Loads the region engine's driver, kept out at boot.
std::optional<std::string> load_region_driver()
{
	struct stat st{};
	if (::stat(rgn_device, &st) == 0) return std::nullopt;
	process::Options options;
	options.timeout = std::chrono::seconds(10);
	auto r = process::run({"modprobe", "cv181x_rgn"}, options);
	if (!r.ok()) return "cannot load the region driver: " + (r.started ? "exit status " + std::to_string(r.exit_code) : r.error);
	return std::nullopt;
}

// Gives the saved watermark to the native library. Error text, or nullopt.
std::optional<std::string> apply(Target &target)
{
	std::lock_guard lock(mutex);
	// Until this succeeds the library may have another watermark than the saved one, or none.
	target.unapplied = true;
	target.applied = true;
	auto [s, pictures] = load_locked(target);
	target.active = s.enabled && !s.blocks.empty();
	target.active_known = true;
	if (!s.enabled || s.blocks.empty()) {
		target.set(nullptr, nullptr, 0, 0, 0);
		target.unapplied = false;
		return std::nullopt;
	}
	std::vector<std::uint32_t> argb;
	std::vector<int> geometry;
	for (std::size_t i = 0; i < pictures.size(); i++) {
		std::string error;
		auto picture = decode_block(pictures[i], error);
		if (!picture) {
			target.set(nullptr, nullptr, 0, 0, 0);
			return std::format("block {}: {}", i + 1, error);
		}
		// Straight (not premultiplied) alpha, as Go's NRGBA, packed 0xAARRGGBB.
		const auto &p = picture->pixels;
		for (std::size_t j = 0; j < p.size(); j += 4)
			argb.push_back((std::uint32_t(p[j + 3]) << 24) | (std::uint32_t(p[j]) << 16) | (std::uint32_t(p[j + 1]) << 8) | p[j + 2]);
		geometry.insert(geometry.end(), {picture->width, picture->height, s.blocks[i].x, s.blocks[i].y});
	}
	// The SG2002's VPSS draws it with the region engine; the CPU encoder (NanoKVM Pro) draws it itself.
	if (!booted_video_pool().cpu_jpeg)
		if (auto e = load_region_driver()) return e;
	int shown = target.set(argb.data(), geometry.data(), static_cast<int>(geometry.size() / 4), ref_width, s.margin);
	// -EIO: the library has it, and a block is missing on an output of a stream; a single picture puts the blocks
	// on for itself and is refused when one fails, so it need not be withheld for that. (The camera's chain refuses
	// its pictures by itself while a block is missing on it.)
	if (shown >= 0 || shown == -EIO) target.unapplied = false;
	if (shown < 0) return std::format("the native library refused the watermark ({})", shown);
	log::info("{} on: {} blocks, margin {}", target.name, s.blocks.size(), s.margin);
	return std::nullopt;
}

std::string response_json(Target &target)
{
	Settings s;
	std::vector<std::string> pictures;
	{
		std::lock_guard lock(mutex);
		std::tie(s, pictures) = load_locked(target);
	}
	std::string blocks;
	for (std::size_t i = 0; i < s.blocks.size(); i++)
		blocks += std::format("{}{{\"x\":{},\"y\":{},\"image\":\"{}\"}}", i ? "," : "", s.blocks[i].x, s.blocks[i].y,
		                      base64::encode(pictures[i]));
	return std::format("{{\"enabled\":{},\"margin\":{},\"design\":{},\"blocks\":[{}],\"refWidth\":{},\"maxWidth\":{},"
	                   "\"maxHeight\":{},\"maxArea\":{},\"maxBlocks\":{},\"maxBytes\":{},\"missing\":{}}}",
	                   s.enabled ? "true" : "false", s.margin, gojson::quote(s.design), blocks, ref_width, max_width,
	                   max_height, max_area, max_blocks, max_bytes, target.missing());
}

bool unapplied(Target &target);
bool active(Target &target)
{
	// Before the first apply the file says.
	if (!target.active_known) {
		std::lock_guard lock(mutex);
		if (!target.active_known) {
			auto [s, _] = load_locked(target);
			target.active = s.enabled && !s.blocks.empty();
			target.active_known = true;
		}
	}
	return target.active;
}
bool unapplied(Target &target) { return target.unapplied || (!target.applied && active(target)); }

struct BlockReq {
	int x = 0;
	int y = 0;
	std::optional<std::string> image;
};
struct Req {
	bool enabled = false;
	int margin = 0;
	std::string design;
	std::optional<std::vector<BlockReq>> blocks;
};

} // namespace

void apply_at_start()
{
	for (Target *target : {&hdmi, &camera})
		if (auto e = apply(*target)) log::error("{} not applied: {}", target->name, *e);
}

bool unapplied() { return unapplied(hdmi); }
bool active() { return active(hdmi); }
std::uint64_t changes() { return hdmi.changes; }
bool camera_unapplied() { return unapplied(camera); }
bool camera_active() { return active(camera); }
std::uint64_t camera_changes() { return camera.changes; }

namespace {

void add_routes(http::Router &router, const char *path, Target &target)
{
	auth::Guard admin{{"admin"}};
	router.add("GET", path, auth::guarded([&target](http::Request &req, http::Response &res) {
		// The native count is asked on the device thread, in order with the capture operations.
		res.pending = true;
		loop::device([id = req.id, &target] {
			http::Response out;
			api::send(out, 0, "success", response_json(target));
			http::complete(id, std::move(out));
		});
	}, admin));
	router.add("POST", path, auth::guarded([&target](http::Request &req, http::Response &res) {
		if (!system::failsafe::require_video(res)) return;
		if (req.body.size() > max_request) return api::err(res, -1, "invalid arguments");
		Req r;
		if (glz::read<lenient>(r, req.body)) return api::err(res, -1, "invalid arguments");
		Settings s{r.enabled, r.margin, r.design, {}};
		std::vector<std::optional<std::string>> pictures;
		for (auto &b : r.blocks.value_or(std::vector<BlockReq>{})) {
			s.blocks.push_back(Block{b.x, b.y});
			if (b.image) {
				auto decoded = base64::decode(*b.image);
				if (!decoded) return api::err(res, -1, "block pictures must be base64");
				pictures.push_back(std::move(*decoded));
			} else {
				pictures.push_back(std::nullopt);
			}
		}
		res.pending = true;
		loop::device([id = req.id, &target, s = std::move(s), pictures = std::move(pictures)]() mutable {
			http::Response out;
			if (auto e = save(target, s, std::move(pictures))) {
				api::err(out, -2, *e);
				return http::complete(id, std::move(out));
			}
			// A picture with the old watermark is not shown again (the preview's; the camera's single pictures):
			// neither the cached one nor one being taken while the new one goes on.
			target.changes++;
			auto e = apply(target);
			target.changes++;
			if (e) {
				log::error("{} not applied: {}", target.name, *e);
				api::err(out, -3, "saved, but not applied: " + *e);
			} else {
				api::send(out, 0, "success", response_json(target));
			}
			http::complete(id, std::move(out));
		});
	}, admin));
}

} // namespace

void add_routes(http::Router &router)
{
	add_routes(router, "/api/vm/video/watermark", hdmi);
	add_routes(router, "/api/camera/watermark", camera);
}

} // namespace nkos::video::watermark
