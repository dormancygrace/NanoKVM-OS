#include "video/camera_vendor.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <linux/usb/ch9.h>
#include <linux/usb/video.h>
#include <linux/uvcvideo.h>
#include <map>
#include <mutex>
#include <optional>
#include <sys/ioctl.h>

namespace nkos::video::camera::vendor {

namespace {

// Ids above every V4L2 control id: V4L2 uses these bits only as flags of a query.
constexpr std::uint32_t id_base = 0xc0000000;

using Guid = std::array<std::uint8_t, 16>;

enum class Kind { menu, boolean, button };

struct Row {
	std::uint16_t vendor, product;
	Guid unit;
	std::uint8_t selector, byte;
	Kind kind;
	const char *name;
	// A menu or boolean: the camera's value after a factory reset. A button: the byte it writes.
	std::int64_t value;
	std::vector<Choice> menu;
	// The camera takes the setting only while it streams; otherwise it answers the write and drops it, at once or at the
	// next stream start.
	bool streaming;
};

// Anker's extension unit, GUID 41769ea2-04de-e347-8b2b-f4341aff003b in the byte order of the descriptor.
constexpr Guid anker = {0xa2, 0x9e, 0x76, 0x41, 0xde, 0x04, 0x47, 0xe3, 0x8b, 0x2b, 0xf4, 0x34, 0x1a, 0xff, 0x00, 0x3b};

// Anker PowerConf C200 (firmware V7.5): every register of its unit is 60 bytes, each setting one byte of one. The map
// is the AnkerWork app's requests, checked on the camera under Linux. Field of view and the microphone's pickup share
// register 0x10; AnkerWork also writes 01 in its byte 1, which the camera reads back as 00 and does not need. The field
// of view is a zoom preset (95 = zoom 100, 78 = 175, 65 = 295) that the camera keeps only when set while streaming:
// one set while idle reads back and moves the zoom, but the next stream starts with the framing set before. Flip and
// anti-flicker are dropped at once while idle. Register 0x13 (Optimize Brightness) reads 01 whatever the camera does,
// so it has a button per value and no shown state.
const std::vector<Row> rows = {
	{0x291a, 0x3369, anker, 0x10, 2, Kind::menu, "Field of view", 95, {{65, "65°"}, {78, "78°"}, {95, "95°"}}, true},
	{0x291a, 0x3369, anker, 0x11, 0, Kind::boolean, "Horizontal flip", 0, {}, true},
	{0x291a, 0x3369, anker, 0x12, 0, Kind::menu, "Anti-flicker", 0, {{0x00, "Off"}, {0x32, "50 Hz"}, {0x3c, "60 Hz"}}, true},
	{0x291a, 0x3369, anker, 0x10, 5, Kind::menu, "Microphone pickup", 0x00, {{0x00, "360°"}, {0x5a, "90°"}}, false},
	{0x291a, 0x3369, anker, 0x13, 0, Kind::button, "Optimize brightness on", 1, {}, false},
	{0x291a, 0x3369, anker, 0x13, 0, Kind::button, "Optimize brightness off", 0, {}, false},
};

std::string read_file(const std::string &path)
{
	std::ifstream f(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

std::uint16_t read_hex(const std::string &path)
{
	std::string s = read_file(path);
	return static_cast<std::uint16_t>(std::strtoul(s.c_str(), nullptr, 16));
}

// The camera now on the port: its ids, the extension units of its descriptors and the register lengths asked so far.
// Keyed by the USB device's directory and address, which a reconnection changes.
struct Camera {
	std::string key;
	std::uint16_t vendor = 0, product = 0;
	std::map<Guid, std::uint8_t> units;
	std::map<std::pair<std::uint8_t, std::uint8_t>, std::uint16_t> lengths;
	std::optional<std::vector<Control>> known;
};
std::mutex camera_mutex;
Camera camera;

// Under camera_mutex.
Camera &camera_at(const std::string &usb)
{
	std::string key = usb + "#" + read_file(usb + "/devnum");
	if (camera.key == key) return camera;
	camera = Camera{key, read_hex(usb + "/idVendor"), read_hex(usb + "/idProduct"), {}, {}, {}};
	// The extension unit descriptors of the video control interface (VC_EXTENSION_UNIT): bUnitID, then the GUID. The
	// same subtype means other things in other interfaces (an MJPEG format in video streaming).
	std::string d = read_file(usb + "/descriptors");
	bool control_interface = false;
	for (std::size_t i = 0; i + 2 < d.size() && static_cast<std::uint8_t>(d[i]) >= 2; i += static_cast<std::uint8_t>(d[i])) {
		auto at = [&](std::size_t k) { return static_cast<std::uint8_t>(d[i + k]); };
		if (at(1) == USB_DT_INTERFACE && at(0) >= 9 && i + 9 <= d.size())
			control_interface = at(5) == USB_CLASS_VIDEO && at(6) == UVC_SC_VIDEOCONTROL;
		if (!control_interface || at(0) < 20 || i + 20 > d.size() || at(1) != USB_DT_CS_INTERFACE ||
		    at(2) != UVC_VC_EXTENSION_UNIT)
			continue;
		Guid g;
		for (std::size_t k = 0; k < g.size(); k++) g[k] = at(4 + k);
		camera.units.emplace(g, at(3));
	}
	return camera;
}

int query(int fd, std::uint8_t unit, std::uint8_t selector, std::uint8_t request, std::uint8_t *data, std::uint16_t size)
{
	uvc_xu_control_query q{};
	q.unit = unit;
	q.selector = selector;
	q.query = request;
	q.size = size;
	q.data = data;
	int r;
	do r = ::ioctl(fd, UVCIOC_CTRL_QUERY, &q);
	while (r < 0 && errno == EINTR);
	return r < 0 ? errno : 0;
}

// A register's length (GET_LEN), 0 when the camera does not answer. Under camera_mutex.
std::uint16_t length(Camera &c, int fd, std::uint8_t unit, std::uint8_t selector)
{
	auto key = std::make_pair(unit, selector);
	if (auto it = c.lengths.find(key); it != c.lengths.end()) return it->second;
	std::uint8_t le[2] = {};
	std::uint16_t n = query(fd, unit, selector, UVC_GET_LEN, le, 2) ? 0 : static_cast<std::uint16_t>(le[0] | le[1] << 8);
	if (n) c.lengths[key] = n;  // Retry a failed USB transfer on the next query.
	return n;
}

const char *const streaming_only = "the camera takes this setting only while its picture is shown";

std::string reason(int error) { return std::string("the camera refused the control: ") + std::strerror(error); }

} // namespace

bool owns(std::uint32_t id) { return id >= id_base && id - id_base < rows.size(); }

std::vector<Control> controls(int fd, const std::string &usb, bool known)
{
	std::lock_guard lock(camera_mutex);
	Camera &c = camera_at(usb);
	if (known && c.known) return *c.known;
	std::vector<Control> out;
	std::map<std::uint8_t, std::vector<std::uint8_t>> registers;  // each register read once
	for (std::size_t i = 0; i < rows.size(); i++) {
		const Row &r = rows[i];
		if (r.vendor != c.vendor || r.product != c.product) continue;
		auto unit = c.units.find(r.unit);
		if (unit == c.units.end()) continue;
		std::uint16_t n = length(c, fd, unit->second, r.selector);
		if (r.byte >= n) continue;
		Control out_c{id_base + static_cast<std::uint32_t>(i), r.name, "button", 0, 0, r.menu};
		if (r.kind != Kind::button) {
			auto reg = registers.find(r.selector);
			if (reg == registers.end()) {
				std::vector<std::uint8_t> b(n);
				if (query(fd, unit->second, r.selector, UVC_GET_CUR, b.data(), n)) b.clear();
				reg = registers.emplace(r.selector, std::move(b)).first;
			}
			if (reg->second.empty()) continue;
			out_c.type = r.kind == Kind::menu ? "menu" : "boolean";
			out_c.defaultValue = r.value;
			out_c.value = reg->second[r.byte];
		}
		out.push_back(std::move(out_c));
	}
	c.known = out;
	return out;
}

std::string set(int fd, const std::string &usb, std::uint32_t id, std::int64_t value, bool streaming)
{
	const Row &r = rows[id - id_base];
	std::lock_guard lock(camera_mutex);
	Camera &c = camera_at(usb);
	c.known.reset();  // read again after any write, kept or not
	auto unit = c.units.find(r.unit);
	if (r.vendor != c.vendor || r.product != c.product || unit == c.units.end()) return "the camera has no such control";
	std::uint16_t n = length(c, fd, unit->second, r.selector);
	if (r.byte >= n) return "the camera has no such control";

	std::vector<std::uint8_t> b(n);
	if (r.kind == Kind::button) {
		// Sent whole, as AnkerWork does: the camera's read-back is no base for the other bytes.
		b[r.byte] = static_cast<std::uint8_t>(r.value);
		int e = query(fd, unit->second, r.selector, UVC_SET_CUR, b.data(), n);
		return e ? reason(e) : "";
	}
	bool named = r.kind == Kind::boolean ? value == 0 || value == 1
	                                     : std::any_of(r.menu.begin(), r.menu.end(), [&](const Choice &m) { return m.value == value; });
	if (!named) return "invalid control value";
	if (r.streaming && !streaming) return streaming_only;
	// The register's other bytes stay as the camera has them.
	if (int e = query(fd, unit->second, r.selector, UVC_GET_CUR, b.data(), n)) return reason(e);
	b[r.byte] = static_cast<std::uint8_t>(value);
	if (int e = query(fd, unit->second, r.selector, UVC_SET_CUR, b.data(), n)) return reason(e);
	if (int e = query(fd, unit->second, r.selector, UVC_GET_CUR, b.data(), n)) return reason(e);
	if (b[r.byte] != value) return r.streaming ? streaming_only : "the camera kept the previous value";
	return "";
}

} // namespace nkos::video::camera::vendor
