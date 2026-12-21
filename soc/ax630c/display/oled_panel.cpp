#include "oled_panel.h"

#include <fcntl.h>
#include <linux/fb.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

namespace {

constexpr int columns = 128, pages = 8, rows = pages * 8, scale = 2;
// The panel's face, landscape, and where the scaled picture sits on it.
constexpr int face_width = 320, face_height = 172;
constexpr int left = (face_width - columns * scale) / 2, top = (face_height - rows * scale) / 2;
// The framebuffer: face pixel (x, y) is framebuffer row 319 - x, column y.
constexpr unsigned fb_width = face_height, fb_height = face_width;
constexpr uint8_t data_mode = 0x40;
constexpr uint16_t white = 0xffff, black = 0x0000;
const char backlight_power[] = "/sys/class/backlight/backlight/bl_power";

uint16_t *fb;
unsigned fb_stride; // in pixels

// The controller's state: its RAM, the cursor and the modes drawing uses.
uint8_t ram[pages][columns];
int page, column;
int parameters;           // bytes of the current command still to come
bool inverse;             // A7
bool mirror_x, mirror_y;  // A0 and C0; A1 and C8 draw the RAM as it is
// The framebuffer and backlight belong to the boot screen until the first
// status frame. A service restart can also inherit a dark backlight.
bool first_frame = true;
int lit = -1;

void pixel(int x, int y, bool on)
{
	if (mirror_x) x = columns - 1 - x;
	if (mirror_y) y = rows - 1 - y;
	const uint16_t colour = on != inverse ? white : black;
	for (int dy = 0; dy < scale; ++dy)
		for (int dx = 0; dx < scale; ++dx) {
			const int fx = left + x * scale + dx, fy = top + y * scale + dy;
			fb[(fb_height - 1 - fx) * fb_stride + fy] = colour;
		}
}

void draw(int p, int c)
{
	for (int bit = 0; bit < 8; ++bit) pixel(c, p * 8 + bit, ram[p][c] >> bit & 1);
}

void redraw(void)
{
	for (int p = 0; p < pages; ++p)
		for (int c = 0; c < columns; ++c) draw(p, c);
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

void set(bool *mode, bool value)
{
	if (*mode == value) return;
	*mode = value;
	redraw();
}

void command(uint8_t byte)
{
	if (parameters) {
		--parameters;
		return;
	}
	if (byte < 0x10) {
		column = (column & 0xf0) | byte;
		return;
	}
	if (byte < 0x20) {
		column = (column & 0x0f) | (byte & 0x0f) << 4;
		return;
	}
	if (byte >= 0xb0 && byte <= 0xbf) {
		page = byte & 0x0f;
		return;
	}
	switch (byte) {
	case 0xa0: set(&mirror_x, true); break;
	case 0xa1: set(&mirror_x, false); break;
	case 0xc0: set(&mirror_y, true); break;
	case 0xc8: set(&mirror_y, false); break;
	case 0xa6: set(&inverse, false); break;
	case 0xa7: set(&inverse, true); break;
	case 0xae: backlight(false); break;
	case 0xaf: backlight(true); break;
	// Contrast, multiplex, offset, clock, pre-charge, pins, VCOMH, charge
	// pump, addressing mode: one parameter; column and page ranges: two.
	case 0x81: case 0xa8: case 0xd3: case 0xd5: case 0xd9: case 0xda: case 0xdb: case 0x8d: case 0x20:
		parameters = 1;
		break;
	case 0x21: case 0x22: case 0xa3: parameters = 2; break;
	case 0x29: case 0x2a: parameters = 5; break;
	case 0x26: case 0x27: parameters = 6; break;
	default: break; // start line, entire display on, scrolling on or off
	}
}

// The boot log can extend beyond the centred status area. Only clear the
// margins as the first frame arrives. The renderer writes every pixel inside.
void clear_margins()
{
	for (int x = 0; x < face_width; ++x) {
		uint16_t *line = fb + (fb_height - 1 - x) * fb_stride;
		if (x < left || x >= left + columns * scale) {
			memset(line, 0, face_height * sizeof(*line));
		} else {
			memset(line, 0, top * sizeof(*line));
			memset(line + top + rows * scale, 0, top * sizeof(*line));
		}
	}
}

void data(uint8_t byte)
{
	// Page addressing: the column wraps to the start of the same page.
	if (page < pages && column < columns) {
		ram[page][column] = byte;
		draw(page, column);
	}
	column = (column + 1) % columns;
}

} // namespace

bool panel_open(void)
{
	const int fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
	if (fd < 0) return false;
	fb_var_screeninfo var{};
	fb_fix_screeninfo fix{};
	void *map = MAP_FAILED;
	if (ioctl(fd, FBIOGET_VSCREENINFO, &var) == 0 && ioctl(fd, FBIOGET_FSCREENINFO, &fix) == 0 &&
	    var.xres == fb_width && var.yres == fb_height && var.bits_per_pixel == 16 &&
	    fix.line_length >= fb_width * 2 && fix.smem_len >= fix.line_length * fb_height)
		map = mmap(nullptr, fix.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (map == MAP_FAILED) {
		fprintf(stderr, "panel: /dev/fb0 is not the %ux%u RGB565 panel\n", fb_width, fb_height);
		return false;
	}
	fb = static_cast<uint16_t *>(map);
	fb_stride = fix.line_length / 2;
	return true;
}

bool panel_write(const uint8_t *run, int len)
{
	if (!fb || len < 1) return false;
	const bool is_data = run[0] == data_mode;
	if (is_data && len > 1 && first_frame) {
		clear_margins();
		first_frame = false;
	}
	for (int i = 1; i < len; ++i) is_data ? data(run[i]) : command(run[i]);
	return true;
}
