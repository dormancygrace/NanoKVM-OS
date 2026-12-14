#include "video/camera.hpp"

#include "video/camera_vendor.hpp"
#include "video/mjpeg.hpp"
#include "video/parameter_sets.hpp"

#include "api/request.hpp"
#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/gojson.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "http/server.hpp"
#include "http/websocket.hpp"
#include "video/rtc_common.hpp"
#include "video/screen.hpp"
#include "video/watermark.hpp"

#include <kvm_vision.h>

#include <glaze/glaze.hpp>
#include <rtc/rtc.hpp>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cctype>
#include <climits>
#include <condition_variable>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <format>
#include <fstream>
#include <functional>
#include <future>
#include <linux/videodev2.h>
#include <memory>
#include <mutex>
#include <sound/asound.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace nkos::video::camera {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto write_timeout = 5s;
constexpr unsigned buffer_count = 4;
// An RTP packet of at most 1216 bytes, as the HDMI stream (webrtc.cpp): with SRTP, UDP and IPv6 within 1280.
constexpr std::size_t rtp_mtu = 1216, rtp_header = 12;
constexpr int max_viewers = 4;
constexpr const char *format_file = "/etc/kvm/camera_format";
// A capture opened for a single picture gives none for this long: the camera's exposure settles first.
constexpr auto shot_settle = 1s;

const std::string part_header = "--frame\r\nContent-Type: image/jpeg\r\n\r\n";
// Chromium commits the preceding image when the next part headers arrive: they follow every picture at once.
const std::string next_part = "\r\n" + part_header;

int xioctl(int fd, unsigned long request, void *arg)
{
	int r;
	do r = ::ioctl(fd, request, arg);
	while (r < 0 && errno == EINTR);
	return r;
}

std::string read_line(const std::string &path)
{
	std::ifstream f(path);
	std::string s;
	std::getline(f, s);
	while (!s.empty() && (s.back() == ' ' || s.back() == '\n' || s.back() == '\t')) s.pop_back();
	return s;
}

std::string real_path(const std::string &path)
{
	char buf[PATH_MAX];
	return ::realpath(path.c_str(), buf) ? std::string(buf) : std::string();
}

std::string parent_of(const std::string &path)
{
	auto at = path.rfind('/');
	return at == std::string::npos || at == 0 ? std::string() : path.substr(0, at);
}

// The numbers N of the entries named prefix + N in a sysfs class directory, in order.
std::vector<int> numbered(const char *dir, const std::string &prefix)
{
	std::vector<int> out;
	DIR *d = ::opendir(dir);
	if (!d) return out;
	while (dirent *e = ::readdir(d)) {
		std::string name = e->d_name;
		if (name.rfind(prefix, 0) != 0) continue;
		std::string n = name.substr(prefix.size());
		if (n.empty() || n.size() > 3 || n.find_first_not_of("0123456789") != std::string::npos) continue;
		out.push_back(std::atoi(n.c_str()));
	}
	::closedir(d);
	std::sort(out.begin(), out.end());
	return out;
}

// The attached camera: the first uvcvideo capture node (index 0: the other node of a UVC camera carries metadata),
// and the ALSA card of the same USB device with its first capture PCM, if it has a microphone.
struct Device {
	std::string node, name, usb;
	std::optional<Microphone> mic;
};

std::optional<Device> find_device()
{
	for (int n : numbered("/sys/class/video4linux", "video")) {
		std::string base = "/sys/class/video4linux/video" + std::to_string(n);
		std::string driver = real_path(base + "/device/driver");
		if (driver.substr(driver.rfind('/') + 1) != "uvcvideo" || read_line(base + "/index") != "0") continue;
		Device d{"/dev/video" + std::to_string(n), read_line(base + "/name"), parent_of(real_path(base + "/device")), {}};
		if (d.usb.empty()) continue;
		// The USB product string: the V4L2 name is "product: product" cut at 31 bytes.
		if (std::string product = read_line(d.usb + "/product"); !product.empty()) d.name = product;
		for (int c : numbered("/sys/class/sound", "card")) {
			std::string card = "/sys/class/sound/card" + std::to_string(c);
			if (parent_of(real_path(card + "/device")) != d.usb) continue;
			for (int p = 0; p < 32 && !d.mic; p++) {
				std::string pcm = "/sys/class/sound/pcmC" + std::to_string(c) + "D" + std::to_string(p) + "c";
				if (::access(pcm.c_str(), F_OK) == 0) d.mic = Microphone{std::to_string(c), std::to_string(p)};
			}
			if (d.mic) break;
		}
		return d;
	}
	return std::nullopt;
}

// --- formats ---

// The codecs the page can play, in the order a camera's is chosen when none was: the camera's own H.264 goes to the
// page over WebRTC as it is (no decoding or encoding here), MJPEG as pictures over HTTP.
struct Codec {
	const char *name;
	std::uint32_t pixel_format;
};
constexpr Codec codecs[] = {{"h264", V4L2_PIX_FMT_H264}, {"mjpeg", V4L2_PIX_FMT_MJPEG}};

std::uint32_t pixel_format_of(const std::string &codec)
{
	for (const auto &c : codecs)
		if (codec == c.name) return c.pixel_format;
	return 0;
}

struct Format {
	std::uint32_t width = 0, height = 0, fps = 0;
	std::string codec;
};
struct Size {
	std::uint32_t width = 0, height = 0;
	std::vector<std::uint32_t> fps;  // highest first
};

// The codecs of codecs[] the camera sends, in that order.
std::vector<std::string> offered(int fd)
{
	std::vector<std::uint32_t> have;
	v4l2_fmtdesc f{};
	f.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	for (f.index = 0; xioctl(fd, VIDIOC_ENUM_FMT, &f) == 0; f.index++) have.push_back(f.pixelformat);
	std::vector<std::string> out;
	for (const auto &c : codecs)
		if (std::find(have.begin(), have.end(), c.pixel_format) != have.end()) out.push_back(c.name);
	return out;
}

// The frame rates a stepwise or continuous interval range offers (uvcvideo reports a UVC continuous-interval
// descriptor as stepwise): the usual rates and the range's own ends (its fastest and slowest rate), each kept when
// its interval is in [min, max] and, stepwise, the nearest grid point min + k * step is that rate once rounded (UVC
// intervals are whole 100 ns: 1/30 s is 333333). Rates from 1 to 240 fps.
std::vector<std::uint32_t> stepwise_rates(const v4l2_frmivalenum &fi)
{
	const auto &w = fi.stepwise;
	std::vector<std::uint32_t> out;
	if (!w.min.numerator || !w.min.denominator || !w.max.numerator || !w.max.denominator) return out;
	double min = double(w.min.numerator) / w.min.denominator, max = double(w.max.numerator) / w.max.denominator;
	double step = w.step.denominator ? double(w.step.numerator) / w.step.denominator : 0;
	std::vector<long> candidates{std::lround(1.0 / min), std::lround(1.0 / max), 120, 90, 60, 50, 30, 25, 24, 20, 15, 10, 5};
	for (long fps : candidates) {
		if (fps < 1 || fps > 240) continue;
		if (std::find(out.begin(), out.end(), static_cast<std::uint32_t>(fps)) != out.end()) continue;
		double t = 1.0 / fps;
		if (t < min * (1 - 1e-4) || t > max * (1 + 1e-4)) continue;
		if (fi.type == V4L2_FRMIVAL_TYPE_STEPWISE && step > 0) {
			double grid = std::min(min + std::round((t - min) / step) * step, max);
			if (std::lround(1.0 / grid) != fps) continue;
		}
		out.push_back(static_cast<std::uint32_t>(fps));
	}
	return out;
}

// The H.264 sub-profile a profile-level-id names (RFC 6184, 8.1, Table 5: profile_idc and the constraint bits of
// profile-iop); none for a profile outside the table.
enum class H264Profile { none, constrained_baseline, baseline, main, extended, high, constrained_high };

struct ProfileLevel {
	H264Profile profile = H264Profile::none;
	unsigned level = 0;  // level_idc times two, so that level 1b (between 1 and 1.1) has a place: 21

	bool accepts(ProfileLevel stream) const
	{
		return profile != H264Profile::none && profile == stream.profile && level >= stream.level;
	}
};

ProfileLevel profile_level(std::string_view hex)
{
	if (hex.size() < 6) return {};
	unsigned v = 0;
	for (int i = 0; i < 6; i++) {
		char c = static_cast<char>(std::tolower(static_cast<unsigned char>(hex[i])));
		int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
		if (d < 0) return {};
		v = v << 4 | unsigned(d);
	}
	unsigned idc = v >> 16, iop = v >> 8 & 0xff;
	// A pattern of profile-iop, most significant bit first: 1 and 0 must match, x is either.
	auto is = [&](unsigned want, const char *pattern) {
		if (idc != want) return false;
		for (int b = 0; b < 8; b++) {
			bool bit = iop >> (7 - b) & 1;
			if ((pattern[b] == '1' && !bit) || (pattern[b] == '0' && bit)) return false;
		}
		return true;
	};
	H264Profile p = H264Profile::none;
	if (is(0x42, "x1xx0000") || is(0x4d, "1xxx0000") || is(0x58, "11xx0000")) p = H264Profile::constrained_baseline;
	else if (is(0x42, "x0xx0000") || is(0x58, "10xx0000")) p = H264Profile::baseline;
	else if (is(0x4d, "0x0x0000")) p = H264Profile::main;
	else if (is(0x58, "00xx0000")) p = H264Profile::extended;
	else if (is(0x64, "00000000")) p = H264Profile::high;
	else if (is(0x64, "00001100")) p = H264Profile::constrained_high;
	// Level 1b: level_idc 11 with constraint_set3 in the Baseline, Main and Extended profiles, level_idc 9 in others.
	unsigned level = v & 0xff;
	bool one_b = level == 9 || (level == 11 && (iop & 0x10) && (idc == 0x42 || idc == 0x4d || idc == 0x58));
	return {p, one_b ? 21 : level * 2};
}

// The picture sizes of a pixel format (UVC sizes are discrete), largest first.
std::vector<Size> sizes_of(int fd, std::uint32_t pixel_format)
{
	std::vector<Size> sizes;
	v4l2_frmsizeenum fs{};
	fs.pixel_format = pixel_format;
	for (fs.index = 0; xioctl(fd, VIDIOC_ENUM_FRAMESIZES, &fs) == 0; fs.index++) {
		if (fs.type != V4L2_FRMSIZE_TYPE_DISCRETE) break;
		Size s{fs.discrete.width, fs.discrete.height, {}};
		v4l2_frmivalenum fi{};
		fi.pixel_format = pixel_format;
		fi.width = s.width;
		fi.height = s.height;
		for (fi.index = 0; xioctl(fd, VIDIOC_ENUM_FRAMEINTERVALS, &fi) == 0; fi.index++) {
			if (fi.type != V4L2_FRMIVAL_TYPE_DISCRETE) {
				for (auto fps : stepwise_rates(fi)) s.fps.push_back(fps);
				break;
			}
			if (!fi.discrete.numerator) continue;
			std::uint32_t fps = (fi.discrete.denominator + fi.discrete.numerator / 2) / fi.discrete.numerator;
			if (fps && std::find(s.fps.begin(), s.fps.end(), fps) == s.fps.end()) s.fps.push_back(fps);
		}
		std::sort(s.fps.rbegin(), s.fps.rend());
		if (!s.fps.empty()) sizes.push_back(std::move(s));
	}
	std::sort(sizes.begin(), sizes.end(), [](const Size &a, const Size &b) {
		return std::uint64_t(a.width) * a.height > std::uint64_t(b.width) * b.height;
	});
	return sizes;
}

std::uint32_t pick_fps(const Size &s, std::uint32_t want)
{
	for (auto f : s.fps)
		if (f <= want) return f;
	return s.fps.back();
}

// The highest rate the watermark chain takes (kvmv_camera_open). Every picture the camera sends goes to the decoder, so
// the camera is never set to more.
constexpr std::uint32_t chain_max_fps = 60;

// A picture size the watermark chain takes: the hardware decodes the camera's picture and encodes it at the same size,
// through a VPSS device whose one scaler is at most 1920 wide (kvmv_camera_open).
bool chain_fits(const Size &s)
{
	return s.width >= 64 && s.height >= 64 && s.width <= 1920 && s.height <= 1080 && !(s.width & 1) && !(s.height & 1);
}

// What a camera is asked for: the wanted codec if it sends it (else the first of codecs[] it sends), the wanted size
// if it has it at that codec (at the wanted rate or the next lower one), else its largest, at up to 30 fps. The
// sizes are that codec's. Nothing when the camera sends none of codecs[]. For the watermark chain (chain): MJPEG
// only, at the sizes it takes; nothing without them.
struct Choice {
	Format format;
	std::vector<std::string> codecs;
	std::vector<Size> sizes;
};

std::optional<Choice> choose(int fd, const Format &want, bool chain)
{
	Choice c;
	c.codecs = offered(fd);
	if (chain) {
		if (std::find(c.codecs.begin(), c.codecs.end(), "mjpeg") == c.codecs.end()) return std::nullopt;
		c.codecs = {"mjpeg"};
	}
	if (c.codecs.empty()) return std::nullopt;
	std::string codec = std::find(c.codecs.begin(), c.codecs.end(), want.codec) != c.codecs.end() ? want.codec : c.codecs.front();
	c.sizes = sizes_of(fd, pixel_format_of(codec));
	if (chain) {
		for (auto &s : c.sizes) std::erase_if(s.fps, [](std::uint32_t fps) { return fps > chain_max_fps; });
		std::erase_if(c.sizes, [](const Size &s) { return !chain_fits(s) || s.fps.empty(); });
	}
	if (c.sizes.empty()) return std::nullopt;
	c.format = {c.sizes.front().width, c.sizes.front().height, pick_fps(c.sizes.front(), 30), codec};
	for (const auto &s : c.sizes)
		if (s.width == want.width && s.height == want.height) {
			c.format = {s.width, s.height, pick_fps(s, want.fps ? want.fps : 30), codec};
			break;
		}
	return c;
}

// The chosen format, kept in /etc/kvm/camera_format ("W H FPS CODEC", each part optional from the right); the
// camera gets the nearest it has. Any thread.
std::mutex wanted_mutex;
std::optional<Format> wanted_cache;

Format wanted()
{
	std::lock_guard lock(wanted_mutex);
	if (!wanted_cache) {
		Format f;
		std::ifstream in(format_file);
		if (!(in >> f.width >> f.height >> f.fps) || f.width > 8192 || f.height > 8192 || f.fps > 240) f = {};
		else if (!(in >> f.codec) || !pixel_format_of(f.codec)) f.codec.clear();
		wanted_cache = f;
	}
	return *wanted_cache;
}

bool save_wanted(const Format &f)
{
	std::lock_guard lock(wanted_mutex);
	std::string tmp = std::string(format_file) + ".tmp";
	{
		std::ofstream out(tmp, std::ios::trunc);
		out << f.width << ' ' << f.height << ' ' << f.fps << ' ' << f.codec << '\n';
		if (!out.flush()) return false;
	}
	if (::rename(tmp.c_str(), format_file) != 0) return false;
	wanted_cache = f;
	return true;
}

// --- the watermark chain ---

// With the watermark on, the camera's MJPEG pictures go through the hardware (kvmv_camera_*: decoded, watermarked,
// encoded to H.264) and the viewers get that H.264; nothing of the camera's own leaves. Two threads of its own, as a
// push can wait a second for the decoder: the pusher opens the chain with the first picture it takes and then feeds it
// the newest picture (an older one waiting is dropped), the reader takes the encoded access units and posts them to the
// loop with the capture's generation. Stopped and closed on a pool thread.
struct Chain {
	std::uint32_t width = 0, height = 0, fps = 0;
	std::uint64_t generation = 0;
	std::mutex mutex;
	std::condition_variable wake;
	std::string next;  // the newest picture not yet pushed
	std::int64_t next_us = 0;
	bool open = false;  // the pusher opened the chain (under mutex)
	std::atomic<bool> stopping{false};
	// A JPEG asked of the chain at this quality (0: none), taken by the reader between reads.
	std::atomic<int> shot_quality{0};
	std::thread pusher, reader;

	void offer(std::string jpeg, std::int64_t us)
	{
		{
			std::lock_guard lock(mutex);
			next = std::move(jpeg);
			next_us = us;
		}
		wake.notify_one();
	}
};

// --- capture (opened and closed on a pool thread: the ioctls are USB control transfers) ---

struct Buffer {
	void *data = MAP_FAILED;
	std::size_t length = 0;
};
// chain: the capture is for the watermark chain (MJPEG, run through pipe once it runs).
struct Capture {
	int fd = -1;
	std::vector<Buffer> buffers;
	Format format;
	std::string error;
	bool chain = false;
	bool skipped = false;  // not opened: nothing waited for it any more when its turn came
	std::shared_ptr<Chain> pipe;
};

// What the viewers of a capture get: H.264 over WebRTC (the camera's own or the chain's), or MJPEG pictures.
bool sends_h264(const Capture &c) { return c.chain || c.format.codec == "h264"; }

// Serialize view changes with restoring controls and stopping capture. A queued
// vendor write must check the streaming node when it runs on the pool thread.
std::mutex view_control_mutex;
std::string streaming_node;  // under view_control_mutex

void close_capture(Capture &c)
{
	if (c.fd >= 0) {
		int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		std::lock_guard lock(view_control_mutex);
		streaming_node.clear();
		xioctl(c.fd, VIDIOC_STREAMOFF, &type);
	}
	for (auto &b : c.buffers)
		if (b.data != MAP_FAILED) ::munmap(b.data, b.length);
	c.buffers.clear();
	if (c.fd >= 0) ::close(c.fd);
	c.fd = -1;
}

// A camera can frame the picture its own way at every stream start while it reports zoom, pan and tilt at their
// defaults: the Anker C200 applies the field of view kept in the camera (camera_vendor.cpp). That framing is the
// camera's setting and stays. A value away from its default was set on purpose (on the camera page or elsewhere) and
// is written again after STREAMON, so the picture follows it, as it does after any press of the page's view keys.
void reapply_view(int fd)
{
	for (std::uint32_t id : {V4L2_CID_ZOOM_ABSOLUTE, V4L2_CID_PAN_ABSOLUTE, V4L2_CID_TILT_ABSOLUTE}) {
		v4l2_queryctrl q{};
		q.id = id;
		v4l2_control c{};
		c.id = id;
		std::lock_guard lock(view_control_mutex);
		// The camera has no such control, or it is at its default.
		if (xioctl(fd, VIDIOC_QUERYCTRL, &q) < 0 || xioctl(fd, VIDIOC_G_CTRL, &c) < 0 || c.value == q.default_value)
			continue;
		if (xioctl(fd, VIDIOC_S_CTRL, &c) < 0)
			log::warn("USB camera: control {:#x} could not be written again: {}", id, std::strerror(errno));
	}
}

Capture open_capture(const std::string &node, Format want, bool chain)
{
	Capture c;
	c.chain = chain;
	auto fail = [&c](std::string why) {
		c.error = why + (errno ? std::string(": ") + std::strerror(errno) : std::string());
		close_capture(c);
		return std::move(c);
	};
	errno = 0;
	c.fd = ::open(node.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
	if (c.fd < 0) return fail("cannot open " + node);
	auto choice = choose(c.fd, want, chain);
	if (!choice) {
		errno = 0;
		return fail(chain ? "with the watermark on, the camera must send MJPEG at up to 1920x1080"
		                  : "the camera sends neither H.264 nor MJPEG");
	}
	Format f = choice->format;
	std::uint32_t pixel_format = pixel_format_of(f.codec);
	v4l2_format fmt{};
	fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	fmt.fmt.pix.width = f.width;
	fmt.fmt.pix.height = f.height;
	fmt.fmt.pix.pixelformat = pixel_format;
	fmt.fmt.pix.field = V4L2_FIELD_ANY;
	if (xioctl(c.fd, VIDIOC_S_FMT, &fmt) < 0) return fail("VIDIOC_S_FMT");
	if (fmt.fmt.pix.pixelformat != pixel_format) {
		errno = 0;
		return fail("the camera refused " + f.codec);
	}
	f.width = fmt.fmt.pix.width;
	f.height = fmt.fmt.pix.height;
	v4l2_streamparm parm{};
	parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	parm.parm.capture.timeperframe = {1, f.fps};
	bool rate_set = xioctl(c.fd, VIDIOC_S_PARM, &parm) == 0 && parm.parm.capture.timeperframe.numerator;
	if (rate_set)
		f.fps = (parm.parm.capture.timeperframe.denominator + parm.parm.capture.timeperframe.numerator / 2) /
		        parm.parm.capture.timeperframe.numerator;
	// The chain's encoder and the pixel budget it shares with the HDMI capture are set for this rate. Slower than one
	// picture a second is refused, by the interval itself (two seconds a picture would round to 1 fps): the waits
	// for the chain's pictures are sized for 1 fps and up.
	if (chain && (!rate_set || parm.parm.capture.timeperframe.numerator > parm.parm.capture.timeperframe.denominator ||
	              f.fps < 1 || f.fps > chain_max_fps)) {
		errno = 0;
		return fail("with the watermark on, the camera must run at 1 to " + std::to_string(chain_max_fps) + " fps");
	}
	c.format = f;
	v4l2_requestbuffers rb{};
	rb.count = buffer_count;
	rb.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	rb.memory = V4L2_MEMORY_MMAP;
	if (xioctl(c.fd, VIDIOC_REQBUFS, &rb) < 0) return fail("VIDIOC_REQBUFS");
	if (rb.count < 2) {
		errno = 0;
		return fail("too few capture buffers");
	}
	for (unsigned i = 0; i < rb.count; i++) {
		v4l2_buffer b{};
		b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		b.memory = V4L2_MEMORY_MMAP;
		b.index = i;
		if (xioctl(c.fd, VIDIOC_QUERYBUF, &b) < 0) return fail("VIDIOC_QUERYBUF");
		Buffer buf;
		buf.length = b.length;
		buf.data = ::mmap(nullptr, b.length, PROT_READ | PROT_WRITE, MAP_SHARED, c.fd, b.m.offset);
		c.buffers.push_back(buf);
		if (buf.data == MAP_FAILED) return fail("mmap");
		if (xioctl(c.fd, VIDIOC_QBUF, &b) < 0) return fail("VIDIOC_QBUF");
	}
	int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	if (xioctl(c.fd, VIDIOC_STREAMON, &type) < 0) return fail("VIDIOC_STREAMON");
	reapply_view(c.fd);
	std::lock_guard lock(view_control_mutex);
	streaming_node = node;
	return c;
}

// --- viewers ---

// A page showing MJPEG pictures (GET /api/camera/mjpeg).
struct Client {
	std::shared_ptr<http::Stream> stream;
	// A write that does not progress for write_timeout drops the viewer.
	std::uint64_t progress = 0;
	Clock::time_point stalled_since{};

	bool gone() const { return !stream || stream->closed(); }
	bool stalled(Clock::time_point now)
	{
		if (gone() || stream->queue_.empty()) {
			stalled_since = {};
			return false;
		}
		std::uint64_t p = stream->written();
		if (stalled_since == Clock::time_point{} || p != progress) {
			progress = p;
			stalled_since = now;
			return false;
		}
		return now - stalled_since >= write_timeout;
	}
	// The newest picture replaces one still waiting, so a slow connection cannot pile them up.
	void offer(const std::string &jpeg)
	{
		std::string part = jpeg + next_part;
		bool back_unsent = stream->queue_.size() > 1 || (!stream->queue_.empty() && stream->front_sent_ == 0);
		if (back_unsent && stream->queue_.back() != part_header) stream->queue_.back() = std::move(part);
		else stream->write(std::move(part));
	}
};

std::vector<std::shared_ptr<Client>> clients;
bool write_check_pending = false;

// An endless response has no HTTP write watchdog. Check queued bytes even when the camera sends no more pictures.
void schedule_write_check()
{
	if (write_check_pending || clients.empty() || loop::stopping()) return;
	write_check_pending = true;
	loop::after(1s, [] {
		write_check_pending = false;
		auto now = Clock::now();
		for (const auto &client : clients)
			if (client->stalled(now)) client->stream->abort();
		schedule_write_check();
	});
}

// Counts format changes, so that open pages read the format again.
std::atomic<std::uint64_t> format_revision{0};

struct Viewer;
// The WebRTC viewers that are connected and take the H.264 stream, and those that have offered and are not yet
// connected (their answer waits for the capture's profile).
std::vector<std::shared_ptr<Viewer>> viewers, waiting;
int viewer_sessions = 0;
// The readers of the H.264 stream other than the page (RTSP): whether each waits for a key frame, and the SPS and PPS
// it was given or started with (its session description holds for those only).
struct SinkEntry {
	Sink *sink;
	bool key_wanted = true;
	std::string sps, pps;
};
std::vector<SinkEntry> sinks;

// The single pictures asked for (snapshot) and not yet answered.
struct Shot {
	std::uint64_t id;
	int quality;
	std::function<void(Picture, std::string)> done;
	// Its caller: set once it has left, and the end of its time. Read by the thread that opens the camera.
	std::shared_ptr<const std::atomic<bool>> given_up;
	std::chrono::steady_clock::time_point deadline;
};
std::vector<Shot> shots;
std::uint64_t shot_count = 0;

// Who waits for a capture that is about to open, for the thread that opens it: the viewers (as the loop thread last
// saw them) and each single picture with its caller's own state, which that caller changes at once, without the loop
// thread. The camera is opened only if one of them still waits.
struct OpenDemand {
	std::mutex mutex;
	bool viewers = false;
	std::vector<std::pair<std::shared_ptr<const std::atomic<bool>>, std::chrono::steady_clock::time_point>> shots;

	bool wanted()
	{
		std::lock_guard lock(mutex);
		if (viewers) return true;
		auto now = std::chrono::steady_clock::now();
		return std::ranges::any_of(shots, [now](const auto &s) { return !(s.first && s.first->load()) && now < s.second; });
	}
};

bool watched() { return !clients.empty() || !viewers.empty() || !waiting.empty() || !sinks.empty() || !shots.empty(); }

// The running capture (loop thread). The watch owns a duplicate of the descriptor: the capture's own is closed
// after STREAMOFF and munmap on a pool thread, and a new capture opens only after that. profile is the H.264
// profile-level-id of the running capture's SPS (answers wait for it); sps and pps its last parameter sets with their
// start codes (a viewer that starts at an IDR without them gets them first); sequence the last buffer's (a gap is a
// lost one). held: USB changes in progress, during which no capture opens; idle: what waits for no capture at all.
// chain_closing: a watermark chain is being stopped (a new one cannot open before); key_asked: the last key frame asked
// of the chain; key_later: one more is asked once half a second has passed since.
struct {
	std::optional<Capture> capture;
	http::FdWatch watch = 0;
	bool opening = false, closing = false, chain_closing = false;
	std::uint64_t generation = 0;
	Clock::time_point key_asked{};
	bool key_later = false;
	Clock::time_point opened_at{};  // when the running capture opened
	// A JPEG is asked of the running chain: for these waiting pictures (they asked for its quality), under this count
	// of watermark changes.
	bool shot_asked = false;
	std::vector<std::uint64_t> shot_batch;
	std::uint64_t shot_changes = 0;
	std::string error;
	std::string profile, sps, pps;
	std::uint32_t sequence = 0;
	bool have_sequence = false;
	// Who waits for the capture that is waiting to open (note_demand), so that the camera is not started for nobody.
	std::shared_ptr<OpenDemand> demand;
	int held = 0;
	std::vector<std::function<void()>> idle;
} engine;

// Runs what waits for the camera to be closed, once nothing is open, opening or closing.
void settle()
{
	if (engine.capture || engine.opening || engine.closing || engine.chain_closing) return;
	auto waiting = std::move(engine.idle);
	engine.idle.clear();
	for (auto &f : waiting) f();
}

void start();
void halt();

// The capture stops a little after its last reader, so that one that comes back at once finds it running.
// Loop thread: the viewers and single pictures of now, for the capture that is waiting to open.
void note_demand()
{
	if (!engine.opening || !engine.demand) return;
	std::lock_guard lock(engine.demand->mutex);
	engine.demand->viewers = !clients.empty() || !viewers.empty() || !waiting.empty() || !sinks.empty();
	engine.demand->shots.clear();
	for (const auto &s : shots) engine.demand->shots.emplace_back(s.given_up, s.deadline);
}

void linger()
{
	note_demand();
	loop::after(3s, [] {
		if (!watched()) halt();
	});
}

// Answers the waiting single pictures, all or only those of the batch a JPEG was made for: with the picture, or with
// why there is none.
void resolve_shots(const Picture &picture, const std::string &error, const std::vector<std::uint64_t> *batch = nullptr)
{
	std::vector<Shot> answered;
	std::erase_if(shots, [&](Shot &s) {
		if (batch && std::find(batch->begin(), batch->end(), s.id) == batch->end()) return false;
		answered.push_back(std::move(s));
		return true;
	});
	if (answered.empty()) return;
	for (auto &s : answered) s.done(picture, error);
	linger();
}

// True when the picture ends with its end marker (zero padding after it allowed): one cut short on its way from the
// camera has none.
bool jpeg_complete(std::string_view d)
{
	while (d.size() > 4 && d.back() == 0) d.remove_suffix(1);
	return d.size() >= 4 && static_cast<unsigned char>(d[d.size() - 2]) == 0xff && static_cast<unsigned char>(d.back()) == 0xd9;
}

// A picture with its size from its frame header; nothing for a JPEG without one.
std::optional<Picture> picture_of(std::string jpeg)
{
	Picture p;
	if (!mjpeg::jpeg_size(reinterpret_cast<const unsigned char *>(jpeg.data()), jpeg.size(), p.width, p.height))
		return std::nullopt;
	p.jpeg = std::move(jpeg);
	return p;
}

const char *const shot_needs_mjpeg =
	"the camera sends H.264, which gives no single pictures: choose MJPEG on the camera page, or turn on the watermark";

// Why no single picture can be asked for now: no camera, or the camera's own H.264 runs with the watermark off. With no
// capture running the camera decides when it opens (opened): the saved codec is only what it is asked for first.
std::string snapshot_unavailable()
{
	if (!find_device()) return "no camera";
	if (!watermark::camera_active() && engine.capture && !engine.capture->chain && engine.capture->format.codec == "h264")
		return shot_needs_mjpeg;
	return {};
}

// A viewer that waits for a key frame gets one at once from the watermark chain (the camera's own H.264 cannot be
// asked for one); at most every half second. A request within that half second is answered at its end: the key frame
// asked before may have gone out before the reader that asks now was there.
void ask_key()
{
	if (!engine.capture || !engine.capture->pipe) return;
	auto now = Clock::now();
	if (auto since = now - engine.key_asked; since < 500ms) {
		if (engine.key_later) return;
		engine.key_later = true;
		loop::after(std::chrono::duration_cast<std::chrono::milliseconds>(500ms - since) + 1ms, [] {
			engine.key_later = false;
			ask_key();
		});
		return;
	}
	engine.key_asked = now;
	kvmv_camera_idr();
}

struct Signal {
	std::string event;
	glz::raw_json data;
};
struct Description {
	std::string type;
	std::string sdp;
};
struct CandidateInit {
	std::string candidate;
	std::optional<std::string> sdpMid;
};
constexpr glz::opts lenient{.error_on_unknown_keys = false};

// A page playing the camera's H.264 over WebRTC (GET /api/camera/video): the page offers to receive one video track
// and the server answers once the capture's SPS has shown its profile, with an offered payload of that profile. Once
// connected the viewer takes the camera's access units as they come, from the next key frame on (the camera sends
// one every GOP and on every start; it cannot be asked for one), and again after a lost buffer. A stream of another
// profile (a format change) ends it; the page connects again. Loop thread.
struct Viewer : http::WsHandler, std::enable_shared_from_this<Viewer> {
	// The slot taken at the upgrade, given back with the handler: also when the HTTP layer drops an upgrade without
	// opening it.
	struct Slot {
		Slot() = default;
		Slot(const Slot &) = delete;
		Slot &operator=(const Slot &) = delete;
		~Slot()
		{
			if (viewer_sessions > 0) viewer_sessions--;
		}
	} slot;
	http::WebSocket *ws = nullptr;
	std::string bind_address;
	std::shared_ptr<rtc::PeerConnection> pc;
	std::shared_ptr<rtc::Track> track;
	bool offered = false, answered = false, enrolled = false, done = false;
	ProfileLevel negotiated;  // the profile and level sent in the SDP answer
	bool key_wanted = true;
	std::int64_t first_us = -1;
	std::uint32_t base = rtc_common::random_u32(), last_ts = 0;
	bool sent = false;

	void write(const std::string &event, const std::string &raw)
	{
		if (ws && !ws->closing()) ws->send(http::make_message("{\"data\":" + raw + ",\"event\":\"" + event + "\"}", false));
	}

	void enroll()
	{
		if (enrolled || done || !track) return;
		enrolled = true;
		std::erase_if(waiting, [this](const auto &v) { return v.get() == this; });
		viewers.push_back(shared_from_this());
		start();
		ask_key();
	}

	void finish()
	{
		if (done) return;
		done = true;
		if (offered || enrolled) {
			enrolled = false;
			std::erase_if(viewers, [this](const auto &v) { return v.get() == this; });
			std::erase_if(waiting, [this](const auto &v) { return v.get() == this; });
			note_demand();
			// Posted: the end may come while readable() hands a mapped buffer to the viewers.
			loop::post([] {
				if (!watched()) halt();
			});
		}
		if (pc) {
			auto c = std::move(pc);
			loop::blocking([c] {
				try {
					c->close();
				} catch (...) {
				}
			});
		}
		if (ws && !ws->closing()) ws->close(1000, "");
	}

	// One access unit; us is the capture time (UVC), the RTP time follows it at 90 kHz and always moves on. The first
	// key frame goes with the capture's latest SPS and PPS, in that order, unless it carries both itself (scan() has
	// already taken this unit's own sets into the cache, so a repeated set is the same one).
	void frame(const unsigned char *data, std::size_t size, std::int64_t us, bool key, bool has_sps, bool has_pps)
	{
		if (done || !track) return;
		if (engine.profile.empty()) return;  // a reopened capture has yet to provide its SPS
		if (!negotiated.accepts(profile_level(engine.profile))) return finish();
		std::string with_sets;
		if (key_wanted) {
			if (!key) return;
			key_wanted = false;
			if (!(has_sps && has_pps) && !engine.sps.empty() && !engine.pps.empty()) {
				with_sets = engine.sps + engine.pps;
				with_sets.append(reinterpret_cast<const char *>(data), size);
				data = reinterpret_cast<const unsigned char *>(with_sets.data());
				size = with_sets.size();
			}
		}
		if (first_us < 0) first_us = us;
		auto ts = base + static_cast<std::uint32_t>((us - first_us) * 9 / 100);
		if (sent && static_cast<std::int32_t>(ts - last_ts) <= 0) ts = last_ts + 1;
		try {
			track->sendFrame(reinterpret_cast<const rtc::byte *>(data), size, rtc::FrameInfo(ts));
		} catch (const std::exception &) {
			return finish();
		}
		last_ts = ts;
		sent = true;
	}

	void opened(http::WebSocket &socket) override
	{
		ws = &socket;
		ws->max_message = 64 << 10;
		auto [servers, json] = rtc_common::ice_servers();
		try {
			pc = std::make_shared<rtc::PeerConnection>(rtc_common::configuration(servers, bind_address, 0));
		} catch (const std::exception &) {
			return finish();
		}
		std::weak_ptr<Viewer> weak = shared_from_this();
		pc->onLocalCandidate([weak](rtc::Candidate c) {
			std::string json = rtc_common::candidate_json(c);
			loop::post([weak, json] {
				if (auto v = weak.lock(); v && !v->done) v->write("candidate", json);
			});
		});
		pc->onStateChange([weak](rtc::PeerConnection::State state) {
			loop::post([weak, state] {
				auto v = weak.lock();
				if (!v || v->done) return;
				if (state == rtc::PeerConnection::State::Connected) v->enroll();
				else if (state == rtc::PeerConnection::State::Failed || state == rtc::PeerConnection::State::Closed) v->finish();
			});
		});
		write("ice-servers", json);
		// A connection that has not come up in 30 s is given up.
		loop::after(30s, [weak] {
			if (auto v = weak.lock(); v && !v->enrolled) v->finish();
		});
	}

	void received(http::WebSocket &, std::string_view text, bool) override
	{
		if (done) return;
		Signal m;
		if (glz::read<lenient>(m, std::string(text))) return finish();
		if (m.event == "offer" && !offered) {
			offered = true;
			offer(m.data.str);
		} else if (m.event == "candidate" && offered) {
			candidate(m.data.str);
		} else {
			finish();
		}
	}

	// The offer is kept; the answer waits for the capture's profile (it starts the capture if none runs).
	void offer(const std::string &raw)
	{
		Description d;
		if (glz::read<lenient>(d, raw) || d.type != "offer") return finish();
		try {
			pc->setRemoteDescription(rtc::Description(d.sdp, d.type));
		} catch (const std::exception &) {
			return finish();
		}
		waiting.push_back(shared_from_this());
		if (engine.capture && !engine.profile.empty()) answer();
		else start();
	}

	// An offered H.264 payload with packetization mode 1, the camera's sub-profile (RFC 6184 Table 5) and a level of
	// at least the camera's: the offer states what the page can receive, and the camera's stream is passed on as it
	// is. Browsers offer level 3.1 for every profile; the page raises a payload's level to what its decoder reports
	// for the chosen format (useCameraVideo.ts). The answer carries the camera's profile-level-id, so at most the
	// offered level, and the chosen payload's own level-asymmetry-allowed. A page without such a payload is sent
	// "refused" with the camera's profile-level-id.
	void answer()
	{
		if (done || answered) return;
		answered = true;
		negotiated = profile_level(engine.profile);
		bool asymmetry = false;
		int best = 0;
		try {
			auto remote = pc->remoteDescription();
			for (int i = 0; remote && i < remote->mediaCount(); i++) {
				auto entry = remote->media(i);
				auto *media = std::get_if<rtc::Description::Media *>(&entry);
				if (!media || (*media)->type() != "video") continue;
				auto reciprocated = (*media)->reciprocate();
				auto pt = rtc_common::find_payload(reciprocated, "H264", [&](const std::string &fmtp) {
					if (fmtp.find("packetization-mode=1") == std::string::npos) return 0;
					auto at = fmtp.find("profile-level-id=");
					if (at == std::string::npos) return 0;
					auto offered = profile_level(std::string_view(fmtp).substr(at + 17));
					if (!offered.accepts(negotiated)) return 0;
					int rank = 1 + static_cast<int>(offered.level);
					// The best ranked payload is the one answered; its asymmetry flag goes with it.
					if (rank > best) {
						best = rank;
						asymmetry = fmtp.find("level-asymmetry-allowed=1") != std::string::npos;
					}
					return rank;
				});
				if (!pt) {
					log::warn("USB camera: the page offers no H.264 of the camera's sub-profile and level ({})", engine.profile);
					write("refused", "\"" + engine.profile + "\"");
					return finish();
				}
				std::optional<std::string> fmtp = std::string(asymmetry ? "level-asymmetry-allowed=1;" : "") +
				                                  "packetization-mode=1;profile-level-id=" + engine.profile;
				std::uint32_t ssrc = rtc_common::random_u32();
				rtc_common::trim_to(reciprocated, *pt, fmtp, ssrc, "video", "nanokvm-camera");
				track = pc->addTrack(reciprocated);
				auto rtp = std::make_shared<rtc::RtpPacketizationConfig>(ssrc, "video", static_cast<std::uint8_t>(*pt), 90000);
				auto packetizer = std::make_shared<rtc::H264RtpPacketizer>(rtc::NalUnit::Separator::StartSequence, rtp,
				                                                           rtp_mtu - rtp_header);
				packetizer->addToChain(std::make_shared<rtc::RtcpSrReporter>(rtp));
				packetizer->addToChain(std::make_shared<rtc::RtcpNackResponder>());
				track->setMediaHandler(packetizer);
				break;
			}
			if (!track) return finish();
			std::weak_ptr<Viewer> weak = shared_from_this();
			pc->onLocalDescription([weak](rtc::Description description) {
				std::string json = rtc_common::description_json(description.typeString(), std::string(description));
				loop::post([weak, json] {
					if (auto v = weak.lock(); v && !v->done) v->write("answer", json);
				});
			});
			pc->setLocalDescription(rtc::Description::Type::Answer);
		} catch (const std::exception &) {
			finish();
		}
	}

	void candidate(const std::string &raw)
	{
		CandidateInit c;
		if (glz::read<lenient>(c, raw)) return finish();
		try {
			pc->addRemoteCandidate(rtc::Candidate(c.candidate, c.sdpMid.value_or("0")));
		} catch (const std::exception &) {
			finish();
		}
	}

	void closed(http::WebSocket &) override
	{
		ws = nullptr;
		finish();
	}
};

void release(Capture c)
{
	engine.closing = true;
	loop::blocking([c]() mutable {
		close_capture(c);
		loop::post([] {
			engine.closing = false;
			settle();
			start();
		});
	});
}

// The chain closes on a pool thread, apart from the camera's descriptor (it needs none of it); a new chain opens only
// after that.
void stop_chain(Chain &ch)
{
	{
		std::lock_guard lock(ch.mutex);
		ch.stopping = true;
	}
	ch.wake.notify_all();
	if (ch.pusher.joinable()) ch.pusher.join();
	if (ch.reader.joinable()) ch.reader.join();
	if (ch.open) kvmv_camera_close();
}

void release_chain(std::shared_ptr<Chain> ch)
{
	engine.chain_closing = true;
	loop::blocking([ch] {
		stop_chain(*ch);
		loop::post([] {
			engine.chain_closing = false;
			settle();
			start();
		});
	});
}

// The watch holds a duplicate of the capture's descriptor and lws closes it later; the device stays busy for the next
// open until it does, so the capture is closed after that.
void halt()
{
	engine.generation++;
	engine.shot_asked = false;
	engine.shot_batch.clear();
	// The next capture (another format, another device) shows its own profile and parameter sets.
	engine.profile.clear();
	engine.sps.clear();
	engine.pps.clear();
	auto w = std::exchange(engine.watch, 0);
	set_camera_pixel_rate(0);
	if (!engine.capture) {
		if (w) http::unwatch_fd(w);
		return;
	}
	if (auto pipe = std::exchange(engine.capture->pipe, nullptr)) release_chain(std::move(pipe));
	auto c = std::make_shared<Capture>(std::move(*engine.capture));
	engine.capture.reset();
	if (!w) return release(std::move(*c));
	engine.closing = true;
	http::unwatch_fd(w, [c] { release(std::move(*c)); });
}

void drop_clients()
{
	auto copy = clients;
	for (auto &c : copy)
		if (!c->gone()) c->stream->abort();
}

void drop_viewers()
{
	auto copy = viewers;
	copy.insert(copy.end(), waiting.begin(), waiting.end());
	for (auto &v : copy) v->finish();
}

// The readers are told after they are removed; the capture stops with the last of them a little later, so that a
// reader that comes back at once (live555 closes the source it read the parameter sets from, then opens the one it
// streams from) finds it running.
void end_sink(Sink *sink)
{
	auto before = sinks.size();
	std::erase_if(sinks, [sink](const SinkEntry &e) { return e.sink == sink; });
	if (sinks.size() == before) return;
	linger();
	sink->ended();
}

void drop_sinks()
{
	std::vector<Sink *> copy;
	for (auto &e : sinks) copy.push_back(e.sink);
	for (auto *s : copy) end_sink(s);
}

void drop_all()
{
	drop_clients();
	drop_viewers();
	drop_sinks();
	resolve_shots({}, engine.error.empty() ? "the camera capture stopped" : engine.error);
}


void fail(const std::string &why)
{
	log::warn("USB camera capture stopped: {}", why);
	engine.error = why;
	halt();
	drop_all();
}

void answer_waiting()
{
	auto copy = waiting;
	for (auto &v : copy) v->answer();
}

// What an H.264 buffer holds before its first slice: an SPS (kept with the PPS for viewers that start at an IDR
// without them; the first of a capture, or one of another profile, answers the waiting viewers) and whether the
// slice is an IDR. The parameter sets come before the slices, so the scan ends at the first slice.
struct Unit {
	bool key = false, sps = false, pps = false;
};

std::size_t next_start(const unsigned char *p, std::size_t n, std::size_t from)
{
	for (std::size_t i = from; i + 2 < n; i++)
		if (p[i] == 0 && p[i + 1] == 0 && p[i + 2] == 1) return i;
	return n;
}

Unit scan(const unsigned char *p, std::size_t n)
{
	Unit u;
	for (std::size_t i = next_start(p, n, 0); i + 3 < n;) {
		std::size_t h = i + 3, end = next_start(p, n, h);
		int type = p[h] & 31;
		if (type == 5) u.key = true;
		if (type == 1 || type == 5) break;
		std::size_t last = end;
		while (last > h && p[last - 1] == 0) last--;
		std::string nal = std::string("\0\0\0\1", 4) + std::string(reinterpret_cast<const char *>(p + h), last - h);
		if (type == 7 && last - h > 3) {
			u.sps = true;
			engine.sps = std::move(nal);
			char id[7];
			std::snprintf(id, sizeof id, "%02x%02x%02x", p[h + 1], p[h + 2], p[h + 3]);
			if (engine.profile.empty() || profile_level(engine.profile).profile != profile_level(id).profile)
				loop::post(answer_waiting);
			engine.profile = id;
		} else if (type == 8) {
			u.pps = true;
			engine.pps = std::move(nal);
		}
		i = end;
	}
	return u;
}

// An access unit to the readers, as to the page's viewers.
void feed_sinks(const unsigned char *p, std::size_t n, std::int64_t us, const Unit &u)
{
	std::shared_ptr<const std::string> plain, with_sets;
	std::vector<Sink *> stale;
	bool request_idr = false;
	for (auto &e : sinks) {
		// A camera may slow down in dim light. Keep the session for a clock-only
		// SPS change and send the current pair in-band with the next IDR.
		bool changed = !e.sps.empty() && !engine.sps.empty() && e.sps != engine.sps;
		if ((!e.pps.empty() && !engine.pps.empty() && e.pps != engine.pps) ||
		    (changed && !h264_clock_change(e.sps, engine.sps))) {
			stale.push_back(e.sink);
			continue;
		}
		// A DESCRIBE can return as soon as both sets arrive, before the first IDR.
		if ((e.sps.empty() || changed) && !engine.sps.empty() && !engine.pps.empty()) {
			if (changed && !u.key) request_idr = true;
			e.key_wanted = true;
			e.sps = engine.sps;
			e.pps = engine.pps;
			e.sink->parameter_sets(std::make_shared<const std::string>(e.sps + e.pps));
		}
		if (e.key_wanted) {
			if (!u.key || engine.sps.empty() || engine.pps.empty()) continue;
			e.key_wanted = false;
			if (!(u.sps && u.pps) && !engine.sps.empty() && !engine.pps.empty()) {
				if (!with_sets) {
					auto s = std::make_shared<std::string>(engine.sps + engine.pps);
					s->append(reinterpret_cast<const char *>(p), n);
					with_sets = std::move(s);
				}
				e.sink->unit(with_sets, us, true);
				continue;
			}
		}
		if (!plain) plain = std::make_shared<const std::string>(reinterpret_cast<const char *>(p), n);
		e.sink->unit(plain, us, u.key);
	}
	if (request_idr) ask_key();  // Once per change for all readers, where the encoder supports it.
	for (auto *s : stale) end_sink(s);
}

// The running capture is the one the watermark asks for: through the chain while one is on (and the native library
// has it), the camera's own while none is. Otherwise it restarts and the pages read the format again. Loop thread.
bool mode_holds()
{
	bool chain = watermark::camera_active();
	if (engine.capture && engine.capture->chain == chain && !(chain && watermark::camera_unapplied())) return true;
	format_revision++;
	halt();
	start();
	return false;
}

// For a chain's thread: ends its capture, if it still runs, with why (empty: opens it again).
void chain_ended(std::uint64_t generation, std::string why)
{
	loop::post([generation, why = std::move(why)] {
		if (generation != engine.generation || !engine.capture) return;
		if (!why.empty()) return fail(why);
		halt();
		start();
	});
}

int chain_kbps(const Chain &ch)
{
	// About 0.07 bit a pixel: 4.4 Mbit/s at 1920x1080 30 fps, 1.9 at 1280x720.
	auto kbps = std::uint64_t(ch.width) * ch.height * ch.fps * 7 / 100000;
	return static_cast<int>(std::clamp<std::uint64_t>(kbps, 500, 8000));
}

void push_pictures(Chain *ch)
{
	int refused = 0;
	int failed = 0;
	for (;;) {
		std::string jpeg;
		std::int64_t us;
		{
			std::unique_lock lock(ch->mutex);
			ch->wake.wait(lock, [ch] { return ch->stopping || !ch->next.empty(); });
			if (ch->stopping) return;
			jpeg.swap(ch->next);
			us = ch->next_us;
		}
		auto *p = reinterpret_cast<const std::uint8_t *>(jpeg.data());
		auto size = static_cast<std::uint32_t>(jpeg.size());
		if (!ch->open) {
			int r = kvmv_camera_open(p, size, static_cast<std::uint16_t>(ch->width), static_cast<std::uint16_t>(ch->height),
			                         static_cast<std::uint16_t>(chain_kbps(*ch)), static_cast<std::uint8_t>(ch->fps));
			// A picture the camera sent incomplete is refused too; one of the next ten must do.
			if (r == -EINVAL && ++refused < 10) continue;
			if (r == -EINVAL) return chain_ended(ch->generation, "the hardware does not decode the camera's MJPEG (baseline 4:2:0 only)");
			if (r != 0) return chain_ended(ch->generation, "cannot start the watermark chain (" + std::to_string(r) + ")");
			{
				std::lock_guard lock(ch->mutex);
				ch->open = true;
			}
			ch->wake.notify_all();
			continue;
		}
		// -EINVAL (an incomplete picture) and -EAGAIN (the decoder is still full) drop the picture. So does -EIO once: a
		// picture that lost bytes inside it fails to decode, and the decoder takes the next one; it is dead when three
		// in a row fail.
		int r = kvmv_camera_push(p, size, static_cast<std::uint64_t>(us));
		if (r != -EIO) {
			failed = 0;
		} else if (++failed == 3) {
			return chain_ended(ch->generation, "the hardware decoder failed");
		}
	}
}

int append_unit(std::uintptr_t context, const std::uint8_t *data, std::uint32_t size, std::uint32_t, std::uint32_t)
{
	reinterpret_cast<std::string *>(context)->append(reinterpret_cast<const char *>(data), size);
	return 0;
}

void deliver_unit(std::uint64_t generation, const std::string &unit, std::int64_t us);

// The chain's JPEG for the pictures it was asked for (loop thread); those that came later, or asked for another
// quality, get the next one. One of an earlier capture is dropped: the next capture answers them. So is one made
// before a change of the watermark that the chain has yet to open again for. With none within the reader's wait
// (IMG_NOT_EXIST), or one refused for the watermark, the pictures keep waiting and are asked for again, each until its
// own timeout. An encoder error answers at once.
void shot_taken(std::uint64_t generation, int r, std::string jpeg)
{
	if (generation != engine.generation) return;
	engine.shot_asked = false;
	auto batch = std::move(engine.shot_batch);
	engine.shot_batch.clear();
	if (r == IMG_NOT_EXIST || r == KVMV_CAMERA_NO_WATERMARK) return;
	if (watermark::camera_changes() != engine.shot_changes || !mode_holds()) return;
	if (r == 0)
		if (auto p = picture_of(std::move(jpeg))) return resolve_shots(*p, {}, &batch);
	resolve_shots({}, "the hardware JPEG encoder gave no picture (" + std::to_string(r) + ")", &batch);
}

// On the reader thread, between reads: the chain's calls come from its two threads only.
void take_shot(Chain *ch, int quality)
{
	std::string jpeg;
	// The JPEG encoder is bound for the wait only, and gets the chain's next picture: the wait covers the time to it at
	// the camera's rate (1.7 s at 1 fps), so that a slow camera's picture is not missed time after time. The H.264
	// unit of that picture is read right after.
	auto wait = std::clamp<std::uint32_t>(1500 / ch->fps + 200, 500, 2500);
	int r = kvmv_camera_snapshot(append_unit, reinterpret_cast<std::uintptr_t>(&jpeg), static_cast<std::uint8_t>(quality),
	                             static_cast<std::uint16_t>(wait));
	loop::post([g = ch->generation, r, jpeg = std::move(jpeg)]() mutable { shot_taken(g, r, std::move(jpeg)); });
}

void read_units(Chain *ch)
{
	{
		std::unique_lock lock(ch->mutex);
		ch->wake.wait(lock, [ch] { return ch->stopping || ch->open; });
		if (ch->stopping) return;
	}
	while (!ch->stopping) {
		if (int q = ch->shot_quality.exchange(0)) take_shot(ch, q);
		std::string unit;
		std::uint64_t pts = 0;
		// IMG_NOT_EXIST: no unit within the 100 ms, the wait is the encoder's. Any other error ends the chain.
		int r = kvmv_camera_read(append_unit, reinterpret_cast<std::uintptr_t>(&unit), 100, &pts);
		if (r == IMG_NOT_EXIST) continue;
		// The watermark changed since the chain opened: a new chain puts the new one on.
		if (r == KVMV_CAMERA_NO_WATERMARK) return chain_ended(ch->generation, {});
		if (r != IMG_H264_TYPE_IF && r != IMG_H264_TYPE_PF) return chain_ended(ch->generation, "the hardware encoder failed");
		loop::post([g = ch->generation, unit = std::move(unit), us = static_cast<std::int64_t>(pts)] { deliver_unit(g, unit, us); });
	}
}

// An access unit of the chain to the viewers, as the camera's own H.264 (the encoder sends no lost units).
void deliver_unit(std::uint64_t generation, const std::string &unit, std::int64_t us)
{
	if (generation != engine.generation || !engine.capture || !engine.capture->pipe || !mode_holds()) return;
	auto *p = reinterpret_cast<const unsigned char *>(unit.data());
	Unit u = scan(p, unit.size());
	auto copy = viewers;
	for (auto &v : copy) v->frame(p, unit.size(), us, u.key, u.sps, u.pps);
	feed_sinks(p, unit.size(), us, u);
}

void readable()
{
	// A change of the watermark is applied on another thread (the count is odd meanwhile): what is read from here on
	// answers a waiting picture only if none began or ended since.
	std::uint64_t watermark_changes = watermark::camera_changes();
	if (!engine.capture || !mode_holds()) return;
	Capture &c = *engine.capture;
	bool h264 = c.format.codec == "h264";
	std::string latest;
	std::int64_t latest_us = 0;
	for (;;) {
		v4l2_buffer b{};
		b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		b.memory = V4L2_MEMORY_MMAP;
		if (xioctl(c.fd, VIDIOC_DQBUF, &b) < 0) {
			if (errno == EAGAIN) break;
			return fail(std::string("VIDIOC_DQBUF: ") + std::strerror(errno));
		}
		bool good = !(b.flags & V4L2_BUF_FLAG_ERROR) && b.index < c.buffers.size() && b.bytesused > 4 &&
		            b.bytesused <= c.buffers[b.index].length;
		auto *p = good ? static_cast<const unsigned char *>(c.buffers[b.index].data) : nullptr;
		if (h264) {
			// Every access unit, in order, straight from the buffer; after a lost one, from the next key frame.
			bool lost = engine.have_sequence && b.sequence != engine.sequence + 1;
			engine.sequence = b.sequence;
			engine.have_sequence = true;
			if (!good || lost) {
				for (auto &v : viewers) v->key_wanted = true;
				for (auto &e : sinks) e.key_wanted = true;
			} else {
				Unit u = scan(p, b.bytesused);
				std::int64_t us = std::int64_t(b.timestamp.tv_sec) * 1000000 + b.timestamp.tv_usec;
				auto copy = viewers;
				for (auto &v : copy) v->frame(p, b.bytesused, us, u.key, u.sps, u.pps);
				feed_sinks(p, b.bytesused, us, u);
			}
		} else if (good && p[0] == 0xff && p[1] == 0xd8) {
			latest.assign(reinterpret_cast<const char *>(p), b.bytesused);
			latest_us = std::int64_t(b.timestamp.tv_sec) * 1000000 + b.timestamp.tv_usec;
		}
		if (xioctl(c.fd, VIDIOC_QBUF, &b) < 0) return fail(std::string("VIDIOC_QBUF: ") + std::strerror(errno));
	}
	if (latest.empty()) return;
	bool settled = Clock::now() - engine.opened_at >= shot_settle;
	if (c.chain) {
		if (!c.pipe) return;
		// A picture waits for the chain's JPEG: the camera's own picture has no watermark.
		if (!shots.empty() && settled && !engine.shot_asked && watermark_changes % 2 == 0 &&
		    watermark::camera_changes() == watermark_changes) {
			// For the oldest waiting picture and those of its quality; the others get the next JPEG.
			engine.shot_asked = true;
			engine.shot_batch.clear();
			for (const auto &s : shots)
				if (s.quality == shots.front().quality) engine.shot_batch.push_back(s.id);
			engine.shot_changes = watermark_changes;
			c.pipe->shot_quality = shots.front().quality;
		}
		c.pipe->offer(std::move(latest), latest_us);
		return;
	}
	// The camera's own picture has no watermark: it answers only while none is on and none is being put on. Else the
	// pictures keep waiting (the capture restarts through the chain).
	if (!shots.empty() && settled && jpeg_complete(latest) && watermark_changes % 2 == 0 &&
	    watermark::camera_changes() == watermark_changes && !watermark::camera_active())
		if (auto p = picture_of(latest)) resolve_shots(*p, {});
	for (const auto &client : clients)
		if (!client->gone()) client->offer(latest);
}

void opened(const std::shared_ptr<Capture> &c, std::uint64_t generation)
{
	engine.opening = false;
	// Nothing waited for it when it was to open: the camera was left alone. Whoever came since gets a new capture.
	if (c->skipped) {
		if (watched()) return start();
		return settle();
	}
	if (!c->error.empty()) {
		log::warn("USB camera: {}", c->error);
		engine.error = c->error;
		drop_all();
		return settle();
	}
	if (generation != engine.generation || !watched()) {
		release(std::move(*c));
		return;
	}
	int watched_fd = ::fcntl(c->fd, F_DUPFD_CLOEXEC, 0);
	if (watched_fd >= 0) {
		engine.watch = http::watch_fd(watched_fd, http::FdCallbacks{
			[] { readable(); },
			{},
			[] {
				engine.watch = 0;
				fail("the camera went away");
			},
		});
		if (!engine.watch) ::close(watched_fd);
	}
	if (!engine.watch) {
		release(std::move(*c));
		engine.error = "cannot watch the camera";
		return drop_all();
	}
	engine.error.clear();
	engine.have_sequence = false;
	for (auto &v : viewers) v->key_wanted = true;  // the first frame of the new capture must be independently decodable
	for (auto &e : sinks) e.key_wanted = true;
	engine.capture = std::move(*c);
	engine.opened_at = Clock::now();
	const Format &f = engine.capture->format;
	if (engine.capture->chain) {
		auto ch = std::make_shared<Chain>();
		ch->width = f.width;
		ch->height = f.height;
		ch->fps = f.fps;  // 1..chain_max_fps (open_capture)
		// The HDMI capture slows down before the chain encodes its first picture.
		set_camera_pixel_rate(std::uint64_t(ch->width) * ch->height * ch->fps);
		capture_screen();
		ch->generation = generation;
		ch->pusher = std::thread(push_pictures, ch.get());
		ch->reader = std::thread(read_units, ch.get());
		engine.capture->pipe = std::move(ch);
	}
	log::info("USB camera capture {}x{} at {} fps, {}{}", f.width, f.height, f.fps, f.codec,
	          engine.capture->chain ? " through the watermark chain" : "");
	// The pages of the other codec reconnect with this one (they read it from the details).
	if (sends_h264(*engine.capture)) {
		drop_clients();
		if (!engine.capture->chain) resolve_shots({}, shot_needs_mjpeg);
	} else {
		drop_viewers();
		drop_sinks();
	}
}

// A capture for the viewers, unless one runs, opens or is still closing (its end starts the next), or a USB change
// holds the camera (its end starts it).
void start()
{
	// A capture waiting to open is wanted by whoever asks now, too.
	note_demand();
	if (engine.held || !watched() || engine.capture || engine.opening || engine.closing || engine.chain_closing) return;
	auto device = find_device();
	if (!device) {
		engine.error = "no camera";
		return drop_all();
	}
	// With the watermark on, the camera's pictures leave only through the chain, and only once the native library has
	// the watermark.
	bool chain = watermark::camera_active();
	if (chain && watermark::camera_unapplied()) {
		engine.error = "the watermark is not applied";
		return drop_all();
	}
	engine.opening = true;
	std::uint64_t g = ++engine.generation;
	engine.demand = std::make_shared<OpenDemand>();
	note_demand();
	loop::blocking([node = device->node, want = wanted(), g, chain, demand = engine.demand] {
		auto c = std::make_shared<Capture>();
		// Asked right before the device is opened: a picture's caller that has left or run out of time since does not
		// count, whether or not the loop thread has taken its request off yet.
		if (demand->wanted()) *c = open_capture(node, want, chain);
		else c->skipped = true;
		loop::post([c, g] { opened(c, g); });
	});
}

void remove_client(Client *raw)
{
	std::erase_if(clients, [raw](const auto &c) { return c.get() == raw; });
	note_demand();
	if (!watched()) halt();
}

// --- controls ---

struct MenuEntry {
	std::int64_t value = 0;
	std::string name;
};
struct Control {
	std::uint32_t id = 0;
	std::string name;
	std::string type;  // integer, boolean, menu, button
	std::int64_t min = 0, max = 0, step = 0, defaultValue = 0, value = 0;
	bool inactive = false, readOnly = false;
	std::vector<MenuEntry> menu;
};

std::vector<Control> controls_of(int fd)
{
	std::vector<Control> out;
	v4l2_queryctrl q{};
	for (q.id = V4L2_CTRL_FLAG_NEXT_CTRL; xioctl(fd, VIDIOC_QUERYCTRL, &q) == 0; q.id |= V4L2_CTRL_FLAG_NEXT_CTRL) {
		if (q.flags & V4L2_CTRL_FLAG_DISABLED) continue;
		Control c;
		switch (q.type) {
		case V4L2_CTRL_TYPE_INTEGER: c.type = "integer"; break;
		case V4L2_CTRL_TYPE_BOOLEAN: c.type = "boolean"; break;
		case V4L2_CTRL_TYPE_MENU:
		case V4L2_CTRL_TYPE_INTEGER_MENU: c.type = "menu"; break;
		case V4L2_CTRL_TYPE_BUTTON: c.type = "button"; break;
		default: continue;
		}
		c.id = q.id;
		c.name = reinterpret_cast<const char *>(q.name);
		c.min = q.minimum;
		c.max = q.maximum;
		c.step = q.step;
		c.defaultValue = q.default_value;
		c.inactive = q.flags & V4L2_CTRL_FLAG_INACTIVE;
		c.readOnly = q.flags & V4L2_CTRL_FLAG_READ_ONLY;
		if (q.type != V4L2_CTRL_TYPE_BUTTON && !(q.flags & V4L2_CTRL_FLAG_WRITE_ONLY)) {
			v4l2_control v{};
			v.id = q.id;
			if (xioctl(fd, VIDIOC_G_CTRL, &v) == 0) c.value = v.value;
		}
		if (c.type == "menu") {
			for (std::int64_t i = q.minimum; i <= q.maximum && i - q.minimum < 64; i++) {
				v4l2_querymenu m{};
				m.id = q.id;
				m.index = static_cast<std::uint32_t>(i);
				if (xioctl(fd, VIDIOC_QUERYMENU, &m) < 0) continue;
				c.menu.push_back({i, q.type == V4L2_CTRL_TYPE_INTEGER_MENU ? std::to_string(m.value)
				                                                           : std::string(reinterpret_cast<const char *>(m.name))});
			}
		}
		out.push_back(std::move(c));
	}
	return out;
}

// --- the microphone's ALSA capture controls (volume and switch) ---

struct MicControl {
	std::uint32_t numid = 0;
	std::string name;
	std::string type;  // integer, boolean
	std::int64_t min = 0, max = 0, step = 0, value = 0;
};

std::vector<MicControl> mic_controls(const std::string &card)
{
	std::vector<MicControl> out;
	int fd = ::open(("/dev/snd/controlC" + card).c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) return out;
	snd_ctl_elem_list list{};
	if (xioctl(fd, SNDRV_CTL_IOCTL_ELEM_LIST, &list) == 0 && list.count) {
		std::vector<snd_ctl_elem_id> ids(std::min(list.count, 256u));
		list.space = static_cast<unsigned>(ids.size());
		list.pids = ids.data();
		if (xioctl(fd, SNDRV_CTL_IOCTL_ELEM_LIST, &list) == 0) {
			for (unsigned i = 0; i < list.used; i++) {
				std::string name = reinterpret_cast<const char *>(ids[i].name);
				if (ids[i].iface != SNDRV_CTL_ELEM_IFACE_MIXER || name.find("Capture") == std::string::npos) continue;
				snd_ctl_elem_info info{};
				info.id = ids[i];
				if (xioctl(fd, SNDRV_CTL_IOCTL_ELEM_INFO, &info) < 0) continue;
				MicControl m;
				m.numid = ids[i].numid;
				m.name = name;
				if (info.type == SNDRV_CTL_ELEM_TYPE_INTEGER) {
					m.type = "integer";
					m.min = info.value.integer.min;
					m.max = info.value.integer.max;
					m.step = info.value.integer.step ? info.value.integer.step : 1;
				} else if (info.type == SNDRV_CTL_ELEM_TYPE_BOOLEAN) {
					m.type = "boolean";
					m.max = 1;
					m.step = 1;
				} else {
					continue;
				}
				snd_ctl_elem_value v{};
				v.id = ids[i];
				if (xioctl(fd, SNDRV_CTL_IOCTL_ELEM_READ, &v) == 0) m.value = v.value.integer.value[0];
				out.push_back(std::move(m));
			}
		}
	}
	::close(fd);
	return out;
}

// Every channel of the control to one value.
std::string set_mic_control(const std::string &card, std::uint32_t numid, long value)
{
	int fd = ::open(("/dev/snd/controlC" + card).c_str(), O_RDWR | O_CLOEXEC);
	if (fd < 0) return std::strerror(errno);
	snd_ctl_elem_info info{};
	info.id.numid = numid;
	std::string error;
	if (xioctl(fd, SNDRV_CTL_IOCTL_ELEM_INFO, &info) < 0) {
		error = std::strerror(errno);
	} else if (info.id.iface != SNDRV_CTL_ELEM_IFACE_MIXER ||
	           std::string(reinterpret_cast<const char *>(info.id.name)).find("Capture") == std::string::npos ||
	           (info.type != SNDRV_CTL_ELEM_TYPE_INTEGER && info.type != SNDRV_CTL_ELEM_TYPE_BOOLEAN)) {
		error = "not a capture control";
	} else {
		if (info.type == SNDRV_CTL_ELEM_TYPE_BOOLEAN) value = value ? 1 : 0;
		else value = std::clamp<long>(value, info.value.integer.min, info.value.integer.max);
		snd_ctl_elem_value v{};
		v.id = info.id;
		for (unsigned i = 0; i < info.count && i < 128; i++) v.value.integer.value[i] = value;
		if (xioctl(fd, SNDRV_CTL_IOCTL_ELEM_WRITE, &v) < 0) error = std::strerror(errno);
	}
	::close(fd);
	return error;
}

// --- answers ---

// formatRevision: counts format changes, so that open pages read the format again. watermark: the camera's picture
// comes through the watermark chain (H.264, the watermark on it).
struct Summary {
	bool present = false;
	std::string name;
	bool audio = false;
	bool streaming = false;
	std::uint64_t formatRevision = 0;
	std::string error;
	bool watermark = false;
};

struct CodecFormats {
	std::string codec;
	std::vector<Size> formats;
};

// formats: the sizes of the chosen format's codec; codecs: every codec the page can play with its sizes. With the
// watermark on (watermark), H.264 at the camera's MJPEG sizes the chain takes.
struct Details {
	std::string name;
	std::vector<CodecFormats> codecs;
	std::vector<Size> formats;
	Format format;
	std::vector<Control> controls;
	std::vector<MicControl> mic;
	std::string error;
	bool watermark = false;
};

// The camera's formats and controls, read from a descriptor of its own (a running capture keeps streaming). Pool
// thread.
std::optional<Details> details(bool vendor_known = false)
{
	auto device = find_device();
	if (!device) return std::nullopt;
	Details d;
	d.name = device->name;
	int fd = ::open(device->node.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) {
		d.error = std::string("cannot open the camera: ") + std::strerror(errno);
	} else {
		d.watermark = watermark::camera_active();
		if (auto choice = choose(fd, wanted(), d.watermark)) {
			d.format = choice->format;
			d.formats = choice->sizes;
			if (d.watermark) {
				d.format.codec = "h264";
				d.codecs.push_back({"h264", choice->sizes});
			} else {
				for (const auto &codec : choice->codecs) d.codecs.push_back({codec, sizes_of(fd, pixel_format_of(codec))});
			}
		} else {
			d.error = d.watermark ? "with the watermark on, the camera must send MJPEG at up to 1920x1080"
			                      : "the camera sends neither H.264 nor MJPEG";
		}
		d.controls = controls_of(fd);
		// The maker's own settings, after the standard ones.
		for (auto &v : vendor::controls(fd, device->usb, vendor_known)) {
			Control c;
			c.id = v.id;
			c.name = std::move(v.name);
			c.type = std::move(v.type);
			c.defaultValue = v.defaultValue;
			c.value = v.value;
			if (c.type == "boolean") c.max = c.step = 1;
			for (auto &m : v.menu) c.menu.push_back({m.value, std::move(m.name)});
			if (!c.menu.empty()) {
				c.min = c.menu.front().value;
				c.max = c.menu.back().value;
			}
			d.controls.push_back(std::move(c));
		}
		::close(fd);
	}
	if (device->mic) d.mic = mic_controls(device->mic->card);
	return d;
}

// vendor_known: the vendor controls as last read (a standard control was written, which does not change them).
void send_details(http::Response &out, bool vendor_known = false)
{
	auto d = details(vendor_known);
	if (!d) return api::err(out, -2, "no camera");
	api::ok(out, *d);
}

} // namespace

std::optional<Microphone> microphone()
{
	auto d = find_device();
	return d ? d->mic : std::nullopt;
}

void stop()
{
	halt();
	drop_all();
}

namespace {
const char *const set_to_mjpeg = "the camera is set to MJPEG; choose H.264 or turn on the watermark";
}

H264Check h264_check()
{
	auto device = find_device();
	if (!device) return {"no camera", {}, false, {}};
	bool chain = watermark::camera_active();
	// A running capture answers, unless the watermark was turned on or off since (it restarts for the reader).
	Format want = wanted();
	std::string key = std::format("{}|{}|{}|{}x{}@{} {}", device->usb, device->name, chain, want.width, want.height, want.fps, want.codec);
	if (engine.capture && engine.capture->chain == chain)
		return {sends_h264(*engine.capture) ? "" : set_to_mjpeg, {}, false, std::move(key)};
	return {{}, device->node, chain, std::move(key)};
}

std::string h264_refused(const std::string &node, bool chain)
{
	int fd = ::open(node.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) return std::string("cannot open the camera: ") + std::strerror(errno);
	auto choice = choose(fd, wanted(), chain);
	auto codecs = offered(fd);
	bool h264 = std::find(codecs.begin(), codecs.end(), "h264") != codecs.end();
	::close(fd);
	if (chain) return choice ? "" : "with the watermark on, the camera must send MJPEG at up to 1920x1080";
	if (!choice) return "the camera sends neither H.264 nor MJPEG";
	if (choice->format.codec == "h264") return {};
	return h264 ? set_to_mjpeg : "the camera sends no H.264; turn on the watermark";
}

std::optional<std::string> add_sink(Sink *sink)
{
	// A capture that opens with another codec than H.264 ends the reader (opened).
	if (auto check = h264_check(); !check.unavailable.empty()) return check.unavailable;
	if (std::ranges::any_of(sinks, [sink](const SinkEntry &e) { return e.sink == sink; })) return std::nullopt;
	sinks.push_back({sink});
	if (engine.capture && sends_h264(*engine.capture) && !engine.sps.empty() && !engine.pps.empty()) {
		sinks.back().sps = engine.sps;
		sinks.back().pps = engine.pps;
		sink->parameter_sets(std::make_shared<const std::string>(engine.sps + engine.pps));
	}
	start();
	ask_key();
	return std::nullopt;
}

void remove_sink(Sink *sink)
{
	auto before = sinks.size();
	std::erase_if(sinks, [sink](const SinkEntry &e) { return e.sink == sink; });
	if (sinks.size() == before) return;
	linger();
}

void request_key() { ask_key(); }

void resume_sink(Sink *sink)
{
	auto e = std::ranges::find_if(sinks, [sink](const SinkEntry &s) { return s.sink == sink; });
	if (e == sinks.end()) return;
	e->key_wanted = true;
	if (engine.capture && sends_h264(*engine.capture) && !engine.sps.empty() && !engine.pps.empty())
		sink->parameter_sets(std::make_shared<const std::string>(engine.sps + engine.pps));
	ask_key();
}

std::uint64_t snapshot(int quality, std::chrono::steady_clock::time_point deadline,
                       std::shared_ptr<const std::atomic<bool>> given_up, std::function<void(Picture, std::string)> done)
{
	// The caller left, or its time ran out, while the request waited for this thread: no camera is started for it.
	if (given_up && given_up->load()) return 0;
	auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
	const char *late_message = "no picture from the camera in time";
	if (left <= 0ms) {
		done({}, late_message);
		return 0;
	}
	if (auto why = snapshot_unavailable(); !why.empty()) {
		done({}, why);
		return 0;
	}
	std::uint64_t id = ++shot_count;
	shots.push_back({id, std::clamp(quality, 20, 99), std::move(done), std::move(given_up), deadline});
	loop::after(left, [id, late_message] {
		auto it = std::ranges::find_if(shots, [id](const Shot &s) { return s.id == id; });
		if (it == shots.end()) return;
		auto late = std::move(*it);
		shots.erase(it);
		late.done({}, !engine.error.empty() ? engine.error : late_message);
		linger();
	});
	start();
	return id;
}

void cancel_snapshot(std::uint64_t id)
{
	if (!std::erase_if(shots, [id](const Shot &s) { return s.id == id; })) return;
	// A JPEG asked of the chain for it alone and not yet started is not made.
	bool wanted = std::ranges::any_of(shots, [](const Shot &s) {
		return std::find(engine.shot_batch.begin(), engine.shot_batch.end(), s.id) != engine.shot_batch.end();
	});
	if (engine.shot_asked && !wanted && engine.capture && engine.capture->pipe && engine.capture->pipe->shot_quality.exchange(0)) {
		engine.shot_asked = false;
		engine.shot_batch.clear();
	}
	linger();
}

std::function<void()> hold()
{
	std::promise<void> idle;
	auto settled = idle.get_future();
	loop::post([&idle] {
		engine.held++;
		halt();
		drop_all();
		engine.idle.push_back([&idle] { idle.set_value(); });
		settle();
	});
	settled.wait();
	return [] {
		loop::post([] {
			if (engine.held > 0 && --engine.held == 0) start();
		});
	};
}

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};

	router.add("GET", "/api/camera", auth::guarded([](http::Request &, http::Response &res) {
		Summary s;
		if (auto d = find_device()) {
			s.present = true;
			s.name = d->name;
			s.audio = d->mic.has_value();
			s.formatRevision = format_revision.load();
			s.streaming = engine.capture.has_value();
			s.error = engine.error;
			s.watermark = watermark::camera_active();
		}
		api::ok(res, s);
	}));

	router.add("GET", "/api/camera/details", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) { send_details(out); });
	}));

	router.add("GET", "/api/camera/mjpeg", auth::guarded([](http::Request &req, http::Response &res) {
		if (!find_device()) return api::err(res, -2, "no camera");
		// A capture of the other codec keeps running for its viewers; one that starts for this page drops them.
		if (watermark::camera_active() || (engine.capture && sends_h264(*engine.capture)))
			return api::err(res, -4, "the camera sends H.264");
		auto client = std::make_shared<Client>();
		client->stream = std::make_shared<http::Stream>();
		client->stream->endless = true;
		res.content_type = "multipart/x-mixed-replace; boundary=frame";
		res.set_header("Cache-Control", "no-cache");
		res.set_header("Pragma", "no-cache");
		res.stream = client->stream;
		res.done = true;
		client->stream->write(part_header);
		// The stream ends with its session: sign-out, a revoked or changed account, the token's expiry, idle sign-out.
		auto session = auth::join_session(req, [stream = client->stream] { stream->abort(); });
		client->stream->on_close = [raw = client.get(), session] {
			auth::leave_session(session);
			remove_client(raw);
		};
		clients.push_back(client);
		schedule_write_check();
		start();
	}, {{}, false, true}));

	// The camera's H.264 over WebRTC (signalling as /api/camera/audio).
	router.ws("/api/camera/video", auth::guarded_ws([](http::Request &req, http::Response &res) -> std::shared_ptr<http::WsHandler> {
		if (!find_device()) {
			res.text(409, "no camera");
			return nullptr;
		}
		if (!watermark::camera_active() && engine.capture && !sends_h264(*engine.capture)) {
			res.text(409, "the camera sends MJPEG");
			return nullptr;
		}
		if (viewer_sessions >= max_viewers) {
			res.text(503, "too many camera viewers");
			return nullptr;
		}
		viewer_sessions++;
		auto v = std::make_shared<Viewer>();
		v->bind_address = rtc_common::local_address(req);
		return v;
	}));

	// {"width", "height", "fps", "codec"}: kept, and the running capture restarts with it.
	router.add("PUT", "/api/camera/format", auth::guarded([](http::Request &req, http::Response &res) {
		auto p = api::Params::bind(req);
		bool ok = true;
		std::optional<long long> w, h, fps;
		std::optional<std::string> codec;
		if (p) {
			w = p->integer("width", ok);
			if (ok) h = p->integer("height", ok);
			if (ok) fps = p->integer("fps", ok);
			if (ok) codec = p->string("codec", ok);
		}
		if (!p || !ok || !w || !h || !fps || !codec || *w <= 0 || *h <= 0 || *fps <= 0 || *w > 8192 || *h > 8192 ||
		    *fps > 240 || !pixel_format_of(*codec))
			return api::err(res, -1, "invalid format");
		Format f{static_cast<std::uint32_t>(*w), static_cast<std::uint32_t>(*h), static_cast<std::uint32_t>(*fps), *codec};
		http::defer(req, res, [f](http::Response &out) {
			auto d = details();
			if (!d) return api::err(out, -2, "no camera");
			auto of = std::find_if(d->codecs.begin(), d->codecs.end(), [&f](const CodecFormats &c) { return c.codec == f.codec; });
			bool listed = of != d->codecs.end() && std::any_of(of->formats.begin(), of->formats.end(), [&f](const Size &s) {
				return s.width == f.width && s.height == f.height &&
				       std::find(s.fps.begin(), s.fps.end(), f.fps) != s.fps.end();
			});
			if (!listed) return api::err(out, -1, "the camera has no such format");
			// The chain's H.264 is no codec of the camera: the one chosen for it stays for the watermark's end.
			Format saved = f;
			if (d->watermark) saved.codec = wanted().codec;
			if (!save_wanted(saved)) return api::err(out, -3, "cannot save the camera format");
			format_revision++;
			loop::post([] {
				if (engine.capture || engine.opening) {
					halt();
					start();
				}
			});
			d->format = f;
			d->formats = of->formats;
			api::ok(out, *d);
		});
	}, admin));

	// {"id", "value"}: a camera control; the answer has every control again (one may switch others on or off).
	router.add("PUT", "/api/camera/control", auth::guarded([](http::Request &req, http::Response &res) {
		auto p = api::Params::bind(req);
		bool ok = true;
		std::optional<long long> id, value;
		if (p) {
			id = p->integer("id", ok);
			if (ok) value = p->integer("value", ok);
		}
		if (!p || !ok || !id || !value || *id <= 0 || *id > UINT32_MAX || *value < INT32_MIN || *value > INT32_MAX)
			return api::err(res, -1, "invalid control");
		http::defer(req, res, [id = static_cast<std::uint32_t>(*id), value = static_cast<std::int32_t>(*value)](http::Response &out) {
			auto device = find_device();
			if (!device) return api::err(out, -2, "no camera");
			int fd = ::open(device->node.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
			if (fd < 0) return api::err(out, -3, "cannot open the camera");
			// The query flags of V4L2 ids: VIDIOC_S_CTRL with V4L2_CTRL_FLAG_NEXT_CTRL set writes the control after the
			// id instead (uvcvideo). The vendor controls use these bits.
			if (!vendor::owns(id) && (id & (V4L2_CTRL_FLAG_NEXT_CTRL | V4L2_CTRL_FLAG_NEXT_COMPOUND))) {
				::close(fd);
				return api::err(out, -1, "invalid control");
			}
			if (vendor::owns(id)) {
				std::string why;
				{
					std::lock_guard lock(view_control_mutex);
					why = vendor::set(fd, device->usb, id, value, streaming_node == device->node);
				}
				::close(fd);
				if (!why.empty()) return api::err(out, -3, why);
				return send_details(out);
			}
			v4l2_control c{};
			c.id = id;
			c.value = value;
			int error;
			{
				std::lock_guard lock(view_control_mutex);
				error = xioctl(fd, VIDIOC_S_CTRL, &c) < 0 ? errno : 0;
			}
			::close(fd);
			if (error) return api::err(out, -3, std::string("the camera refused the control: ") + std::strerror(error));
			send_details(out, true);
		});
	}, admin));

	// {"numid", "value"}: a capture control of the camera's microphone (every channel).
	router.add("PUT", "/api/camera/mic", auth::guarded([](http::Request &req, http::Response &res) {
		auto p = api::Params::bind(req);
		bool ok = true;
		std::optional<long long> numid, value;
		if (p) {
			numid = p->integer("numid", ok);
			if (ok) value = p->integer("value", ok);
		}
		if (!p || !ok || !numid || !value || *numid <= 0 || *numid > UINT32_MAX || *value < INT32_MIN || *value > INT32_MAX)
			return api::err(res, -1, "invalid microphone control");
		http::defer(req, res, [numid = static_cast<std::uint32_t>(*numid), value = static_cast<long>(*value)](http::Response &out) {
			auto mic = microphone();
			if (!mic) return api::err(out, -2, "no camera microphone");
			if (auto e = set_mic_control(mic->card, numid, value); !e.empty())
				return api::err(out, -3, "the microphone refused the control: " + e);
			send_details(out);
		});
	}, admin));
}

} // namespace nkos::video::camera
