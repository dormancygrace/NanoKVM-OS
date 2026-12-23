#include "oled_panel.h"

#include <fcntl.h>
#include <linux/fb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {

constexpr int face_width = 320, face_height = 172;
// The framebuffer: face pixel (x, y) is framebuffer row 319 - x, column y.
constexpr unsigned fb_width = face_height, fb_height = face_width;
constexpr uint8_t command_mode = 0x00;
const char backlight_power[] = "/sys/class/backlight/backlight/bl_power";
const char backlight_level[] = "/sys/class/backlight/backlight/brightness";
const char backlight_most[] = "/sys/class/backlight/backlight/max_brightness";

int fb = -1;
unsigned fb_stride; // in pixels

// What the framebuffer holds, as it was written here, in its own layout:
// only lines that change are written, so the driver sends the panel no more
// than that. The framebuffer belongs to the boot screen until the first
// picture.
uint16_t *frame;
bool first_frame = true;
int lit = -1;

int read_number(const char *path, int fallback)
{
	char text[16] = {};
	const int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0) return fallback;
	const ssize_t length = read(fd, text, sizeof(text) - 1);
	close(fd);
	return length > 0 ? atoi(text) : fallback;
}

void backlight(bool on)
{
	if (on == lit) return;
	const int fd = open(backlight_power, O_WRONLY | O_CLOEXEC);
	if (fd < 0) return;
	// bl_power: 0 is on, 1 is off.
	if (write(fd, on ? "0" : "1", 1) != 1) perror("panel: bl_power");
	else lit = on;
	close(fd);
}

} // namespace

bool panel_open(void)
{
	const int fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
	if (fd < 0) return false;
	fb_var_screeninfo var{};
	fb_fix_screeninfo fix{};
	if (ioctl(fd, FBIOGET_VSCREENINFO, &var) == 0 && ioctl(fd, FBIOGET_FSCREENINFO, &fix) == 0 &&
	    var.xres == fb_width && var.yres == fb_height && var.bits_per_pixel == 16 &&
	    fix.line_length >= fb_width * 2 && fix.smem_len >= fix.line_length * fb_height)
		frame = static_cast<uint16_t *>(calloc(fb_height, fix.line_length));
	if (!frame) {
		fprintf(stderr, "panel: /dev/fb0 is not the %ux%u RGB565 panel\n", fb_width, fb_height);
		close(fd);
		return false;
	}
	fb = fd;
	fb_stride = fix.line_length / 2;
	return true;
}

bool panel_write(const uint8_t *run, int len)
{
	if (fb < 0 || len < 1) return false;
	if (run[0] != command_mode) return true;
	// The parameters of other commands are not 0xae or 0xaf as the board
	// service sends them (0x8d takes 0x10 or 0x14).
	for (int i = 1; i < len; ++i) {
		if (run[i] == 0xae) backlight(false);
		else if (run[i] == 0xaf) backlight(true);
	}
	return true;
}

void panel_show(const uint16_t *face)
{
	if (fb < 0) return;
	int first = fb_height, last = -1;
	for (int x = 0; x < face_width; ++x) {
		const int row = fb_height - 1 - x;
		uint16_t *line = frame + row * fb_stride;
		bool changed = first_frame;
		for (int y = 0; y < face_height; ++y) {
			const uint16_t pixel = face[y * face_width + x];
			if (line[y] == pixel) continue;
			line[y] = pixel;
			changed = true;
		}
		if (!changed) continue;
		if (row < first) first = row;
		if (row > last) last = row;
	}
	first_frame = false;
	if (last < 0) return;
	// The lines that changed go to the framebuffer in one write, and the
	// flush waits until the driver has sent them: the panel never gets a
	// picture half drawn, and the next one is not drawn while this one is
	// still on its way.
	const size_t line_bytes = fb_stride * sizeof(*frame);
	const ssize_t length = ssize_t((last - first + 1) * line_bytes);
	static bool failed;
	if (pwrite(fb, frame + first * fb_stride, size_t(length), off_t(first * line_bytes)) != length) {
		if (!failed) perror("panel: /dev/fb0");
		failed = true;
		// As a whole, the next time.
		first_frame = true;
		return;
	}
	failed = false;
	fsync(fb);
}

void panel_brightness(int percent)
{
	const int most = read_number(backlight_most, 100);
	int level = most * percent / 100;
	if (level < 1) level = 1;
	char text[16];
	const int length = snprintf(text, sizeof(text), "%d", level);
	const int fd = open(backlight_level, O_WRONLY | O_CLOEXEC);
	if (fd < 0) return;
	if (write(fd, text, length) != length) perror("panel: brightness");
	close(fd);
}

int panel_brightness_now(void)
{
	const int most = read_number(backlight_most, 100);
	return most > 0 ? read_number(backlight_level, most) * 100 / most : 100;
}
