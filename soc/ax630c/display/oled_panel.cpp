#include "oled_panel.h"

#include <fcntl.h>
#include <linux/fb.h>
#include <linux/gpio.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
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
// The same picture as the face has it.
uint16_t drawn[face_width * face_height];
bool first_frame = true;
int lit = -1;

// The panel's tearing-effect line: pad CDTX_L1P, GPIO2_A13, which no driver
// claims. The panel shows its memory row by row, framebuffer row 0 first,
// and holds this line high between two passes: it falls as a pass begins.
// The falling edges come here with the kernel's times.
const char te_chip[] = "6000000.gpio";
constexpr unsigned te_line = 13;
int te = -1;
int64_t te_edge;   // the last pass began, ns of CLOCK_MONOTONIC
int64_t te_period; // from pass to pass; 0 until two edges in a row were seen

// Pictures and passes, each pass by when it began. A picture is sent during
// one pass and shown by the next.
int64_t aimed;     // the pass during which the picture being drawn is to be sent, or 0
int64_t aim_at;    // when its drawing began
int64_t sent_pass; // the pass during which the last one was sent
// What drawing a picture takes: the longest of late, slowly forgotten, and
// no more than draw_most, for a frame may also have waited for the server.
int64_t draw_time = 4000000;
constexpr int64_t draw_most = 8000000, draw_spare = 1000000;

int64_t clock_ns(void)
{
	timespec now{};
	clock_gettime(CLOCK_MONOTONIC, &now);
	return int64_t(now.tv_sec) * 1000000000 + now.tv_nsec;
}

void te_open(void)
{
	for (int number = 0; number < 16; ++number) {
		char path[32];
		snprintf(path, sizeof(path), "/dev/gpiochip%d", number);
		const int chip = open(path, O_RDWR | O_CLOEXEC);
		if (chip < 0) continue;
		gpiochip_info info{};
		const bool found = ioctl(chip, GPIO_GET_CHIPINFO_IOCTL, &info) == 0 && !strcmp(info.label, te_chip);
		if (found) {
			gpio_v2_line_request request{};
			request.offsets[0] = te_line;
			request.num_lines = 1;
			snprintf(request.consumer, sizeof(request.consumer), "panel-te");
			request.config.flags = GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_EDGE_FALLING;
			if (ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &request) == 0) te = request.fd;
			else perror("panel: tearing-effect line");
		}
		close(chip);
		if (found) return;
	}
}

// Takes in the edges that have come since the last picture.
void te_read(void)
{
	pollfd waiting{te, POLLIN, 0};
	while (te >= 0 && poll(&waiting, 1, 0) > 0) {
		gpio_v2_line_event events[16];
		const ssize_t length = read(te, events, sizeof(events));
		if (length < ssize_t(sizeof(events[0]))) {
			// The line is gone; pictures go out unsynchronised.
			close(te);
			te = -1;
			te_period = 0;
			return;
		}
		for (size_t i = 0; i < size_t(length) / sizeof(events[0]); ++i) {
			const int64_t at = int64_t(events[i].timestamp_ns);
			const int64_t since = at - te_edge;
			// An edge that was missed, or a glitch, says nothing of the period.
			if (since > panel_sync_least && since < panel_sync_most)
				te_period = te_period ? (te_period * 7 + since) / 8 : since;
			te_edge = at;
		}
	}
}

// When the panel's current pass began; 0 if the line does not tell.
int64_t pass_now(void)
{
	te_read();
	const int64_t since = clock_ns() - te_edge;
	// A line gone quiet says nothing of where the pass is now.
	if (te < 0 || !te_period || since >= 4 * te_period) return 0;
	return te_edge + since / te_period * te_period;
}

void sleep_until(int64_t at)
{
	if (at <= clock_ns()) return;
	const timespec then{time_t(at / 1000000000), long(at % 1000000000)};
	clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &then, nullptr);
}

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

// The driver sends the changed rows top to bottom while the panel shows its
// memory top to bottom at another speed. Where one passes the other in a row
// that changes, the panel shows the new picture on one side of that row and
// the old on the other. They do not meet if the first row's pixels reach the
// panel after the panel's pass has gone far enough ahead not to be caught
// up, and the last row's before the next pass comes round, for the bus at its
// fastest and at its slowest.
PanelWindow panel_sync_window(int64_t period, int top, int rows, int columns)
{
	const int64_t scan_row = (period - panel_sync_blank) / int(fb_height);
	// How far the pass gets ahead of the driver over these rows, or behind.
	const int64_t ahead = (rows - 1) * (scan_row - columns * 2 * panel_sync_byte_least);
	const int64_t behind = (rows - 1) * (columns * 2 * panel_sync_byte_most - scan_row);
	const int64_t opens = top * scan_row + (ahead > 0 ? ahead : 0);
	const int64_t closes = period + top * scan_row - (behind > 0 ? behind : 0);
	const int64_t width = closes - opens;
	const int64_t guard = width > 4 * panel_sync_guard ? panel_sync_guard : width / 4;
	return {opens + guard - panel_sync_lead, closes - guard - panel_sync_lead};
}

uint64_t panel_aim(void)
{
	aimed = 0;
	const int64_t pass = pass_now();
	if (!pass) return 0;
	// Whatever changes, a whole picture must make it.
	const PanelWindow whole = panel_sync_window(te_period, 0, fb_height, fb_width);
	aimed = pass;
	while (aimed < sent_pass + te_period / 2 || aimed + whole.closes < clock_ns() + draw_time) aimed += te_period;
	// As late as it can be, for what the finger and the knob did last.
	sleep_until(aimed + whole.opens - draw_time - draw_spare);
	aim_at = clock_ns();
	return uint64_t(aimed + te_period) / 1000;
}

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
	te_open();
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
	// The changed part of the face, then turned into the framebuffer's rows.
	int from = face_width, to = -1, left = face_height, right = -1;
	for (int y = 0; y < face_height; ++y) {
		const uint16_t *line = face + y * face_width;
		uint16_t *old = drawn + y * face_width;
		int x = 0, end = face_width - 1;
		if (!first_frame) {
			if (!memcmp(line, old, face_width * sizeof(*line))) continue;
			while (line[x] == old[x]) ++x;
			while (line[end] == old[end]) --end;
		}
		memcpy(old + x, line + x, size_t(end - x + 1) * sizeof(*line));
		if (x < from) from = x;
		if (end > to) to = end;
		if (left > y) left = y;
		right = y;
	}
	const int first = fb_height - 1 - to, last = to < 0 ? -1 : fb_height - 1 - from;
	for (int row = first; row <= last; ++row) {
		uint16_t *line = frame + row * fb_stride;
		const uint16_t *column = face + fb_height - 1 - row;
		for (int y = left; y <= right; ++y) line[y] = column[y * face_width];
	}
	first_frame = false;
	if (last < 0) {
		// The pass it was drawn for shows it all the same.
		if (aimed) sent_pass = aimed;
		aimed = 0;
		return;
	}
	// The driver sends the rectangle that holds every change, for the pass
	// the picture was drawn for or the first one after it that it can make.
	int64_t pass = pass_now();
	if (pass) {
		if (aimed) {
			const int64_t took = clock_ns() - aim_at;
			draw_time -= draw_time / 16;
			if (took > draw_time) draw_time = took < draw_most ? took : draw_most;
			pass = aimed;
		} else {
			// The last pass's window may still be open.
			pass -= te_period;
		}
		const PanelWindow window = panel_sync_window(te_period, first, last - first + 1, right - left + 1);
		// Once more after the wait, in case the sleep ran past the window.
		for (int attempt = 0; attempt < 2; ++attempt) {
			while (pass + window.closes < clock_ns()) pass += te_period;
			sleep_until(pass + window.opens);
		}
		sent_pass = pass;
	}
	aimed = 0;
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
