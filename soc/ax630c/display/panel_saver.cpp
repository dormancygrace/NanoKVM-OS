#include "panel_saver.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>

namespace panel {

namespace {

// The panel shows some 60 pictures a second. What moves does so with every
// second one: this pause passes over the one between.
constexpr int moving_ms = 28;

constexpr Colour accent = rgb(0x45e9a0);

// To and fro between 0 and `range`, a whole way in `way_ms`; `turns` counts
// the ends it met.
float swing(uint64_t ms, float range, uint64_t way_ms, unsigned *turns = nullptr)
{
	const uint64_t way = ms / way_ms;
	const float part = float(ms % way_ms) / way_ms;
	if (turns) *turns += unsigned(way);
	return range * (way & 1 ? 1 - part : part);
}

// The clock: the time and under it, as far as they are wanted, the date, a
// line with the address and the viewers, and a row of what is connected.
struct Clock {
	bool date, line, eye, row;
	char viewers[16];
	struct Mark {
		PanelIcon icon;
		bool on;
	} marks[11];
	int count = 0, mark_step = 0; // from one mark to the next
	int line_width = 0, row_width = 0, width = 0; // width of the widest of the small ones
	int x, top;         // its middle and the top of its digits
	int small, bottom;  // where the small ones begin and end
};

// Of the digits and of the small lines, from the top of a capital letter to
// the line it stands on, and the room before each.
constexpr int digits_height = 55, date_height = 11, line_height = 10, row_height = 18;
constexpr int first_gap = 16, next_gap = 12, eye_gap = 14;
// The marks stand this far apart, closer when there are many: with the widest
// row the clock can still wander.
constexpr int mark_gap = 14, row_limit = 252;

Clock lay_out(const lcd_saver::Saver &saver, const SaverScene &scene, uint64_t ms)
{
	Clock c;
	c.date = saver[lcd_saver::DATE];
	const bool address = saver[lcd_saver::ADDRESS] && scene.address[0];
	c.eye = saver[lcd_saver::VIEWERS] && scene.viewers > 0;
	c.line = address || c.eye;
	const auto mark = [&](lcd_saver::Option option, PanelIcon icon, bool on) {
		if (saver[option]) c.marks[c.count++] = {icon, on};
	};
	mark(lcd_saver::HDMI, ICON_HDMI, scene.hdmi);
	mark(lcd_saver::HDMI_OUT, ICON_MONITOR, scene.hdmi_out);
	mark(lcd_saver::USB, ICON_USB, scene.usb);
	mark(lcd_saver::KEYBOARD, ICON_KEYBOARD, scene.keyboard);
	mark(lcd_saver::MOUSE, ICON_MOUSE, scene.mouse);
	mark(lcd_saver::ATX, ICON_POWER, scene.atx);
	mark(lcd_saver::SD, ICON_SD, scene.sd);
	mark(lcd_saver::ETHERNET, ICON_ETHERNET, scene.ethernet);
	if (scene.wifi_module) {
		mark(lcd_saver::WIFI, ICON_WIFI, scene.wifi);
		// The Wi-Fi chip's other half.
		mark(lcd_saver::BLUETOOTH, ICON_BLUETOOTH, scene.bluetooth);
	}
	mark(lcd_saver::INTERNET, ICON_GLOBE, scene.internet);
	c.row = c.count > 0;
	int height = digits_height, gap = first_gap;
	const auto add = [&](bool shown, int own) {
		if (!shown) return;
		height += gap + own;
		gap = next_gap;
	};
	add(c.date, date_height);
	add(c.line, line_height);
	add(c.row, row_height);
	if (c.date) c.width = text_width(panel_font_title, scene.date);
	if (address) c.line_width = text_width(panel_font_text, scene.address);
	if (c.eye) {
		snprintf(c.viewers, sizeof(c.viewers), "%d", scene.viewers);
		c.line_width += (address ? eye_gap : 0) + panel_icon_sizes[ICON_SMALL] + 4 + text_width(panel_font_text, c.viewers);
	}
	if (c.row) {
		c.mark_step = row_height + mark_gap;
		if (c.count > 1) c.mark_step = std::min(c.mark_step, (row_limit - row_height) / (c.count - 1));
		c.row_width = c.mark_step * (c.count - 1) + row_height;
	}
	if (c.line_width > c.width) c.width = c.line_width;
	if (c.row_width > c.width) c.width = c.row_width;
	c.x = face_width / 2;
	c.top = (face_height - height) / 2;
	if (saver[lcd_saver::SHIFT]) {
		// A pixel every few seconds.
		c.x += int(lroundf(swing(ms + 120000, 60, 240000))) - 30;
		c.top = 10 + int(lroundf(swing(ms + 80000, face_height - 20 - height, 170000)));
	}
	c.small = c.top + digits_height + first_gap;
	c.bottom = c.top + height;
	return c;
}

// The time around `x`, every digit in the middle of a place as wide as the
// widest of them: what does not change with the minute stays where it is.
void draw_time(Canvas &canvas, int x, int y, const char *time, Colour colour)
{
	static const int digit_width = [] {
		int widest = 0;
		for (char digit[] = "0"; *digit <= '9'; ++*digit) {
			const int width = text_width(panel_font_clock, digit);
			if (width > widest) widest = width;
		}
		return widest;
	}();
	const auto place = [](const char *character) {
		return *character >= '0' && *character <= '9' ? digit_width : text_width(panel_font_clock, character);
	};
	int width = 0;
	char character[] = " ";
	for (const char *at = time; (*character = *at); ++at) width += place(character);
	int left = x - width / 2;
	for (const char *at = time; (*character = *at); ++at) {
		text(canvas, panel_font_clock, left + place(character) / 2, y, character, colour, CENTRE);
		left += place(character);
	}
}

void draw_clock(Canvas &canvas, const Clock &c, const lcd_saver::Saver &saver, const SaverScene &scene)
{
	const Colour bright = rgb(0xf5f5f5), soft = rgb(0xcfcfcf), muted = rgb(0x8c8c8c), faint = rgb(0x4a4a4a);
	// A text's y is its ascent above the line it stands on.
	int base = c.top + digits_height, gap = first_gap;
	draw_time(canvas, c.x, base - panel_font_clock.ascent, scene.clock, bright);
	if (c.date) {
		base += gap + date_height;
		gap = next_gap;
		text(canvas, panel_font_title, c.x, base - panel_font_title.ascent, scene.date, soft, CENTRE);
	}
	if (c.line) {
		base += gap + line_height;
		gap = next_gap;
		const int y = base - panel_font_text.ascent;
		int left = c.x - c.line_width / 2;
		if (saver[lcd_saver::ADDRESS] && scene.address[0]) left += text(canvas, panel_font_text, left, y, scene.address, muted) + eye_gap;
		if (c.eye) {
			// Somebody is watching the computer: worth knowing from afar.
			icon(canvas, ICON_EYE, ICON_SMALL, left, y + 1, accent);
			text(canvas, panel_font_text, left + panel_icon_sizes[ICON_SMALL] + 4, y, c.viewers, accent);
		}
	}
	int left = c.x - c.row_width / 2;
	for (int i = 0; i < c.count; ++i) {
		icon(canvas, c.marks[i].icon, ICON_MEDIUM, left, base + gap, c.marks[i].on ? accent : faint);
		left += c.mark_step;
	}
}

// How much longer or shorter a way takes, by the speed that is set.
uint64_t paced(const lcd_saver::Saver &saver, uint64_t way_ms)
{
	static const int tenths[] = {17, 10, 6};
	return way_ms * tenths[saver[lcd_saver::SPEED]] / 10;
}

// The mark's shape, how much of each pixel it covers in 64ths, with an empty
// pixel all around. It is drawn once: moved by parts of a pixel, that takes a
// tenth of the time of its lines.
struct Mark {
	static constexpr float scale = 1.1f;
	static constexpr int width = 73, height = 58;
	uint8_t cover[height + 2][width + 2] = {};
	Mark(Canvas &canvas)
	{
		// The mark of boot-logo.svg, in whose units its top is at 3.
		const auto at = [](float x, float y) { return Point{x * scale, (y - 3) * scale}; };
		const Point left[] = {at(25, 8), at(5, 28), at(25, 48)}, right[] = {at(39, 16), at(59, 36), at(39, 56)};
		// The square between them: a line around its middle fills it.
		const Point middle[] = {at(29, 29), at(35, 29), at(35, 35), at(29, 35), at(29, 29)};
		stroke(canvas, left, 3, 10 * scale, 0xffff);
		stroke(canvas, right, 3, 10 * scale, 0xffff);
		stroke(canvas, middle, 5, 6 * scale, 0xffff);
		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x) {
				const unsigned green = canvas.pixels[y * face_width + x] >> 5 & 0x3f;
				cover[y + 1][x + 1] = uint8_t(green + (green >> 5));
			}
		box(canvas, 0, 0, width, height, 0, 0);
	}
};

void draw_logo(Canvas &canvas, const lcd_saver::Saver &saver, uint64_t ms)
{
	static const Mark mark(canvas);
	static const Colour colours[] = {accent, rgb(0x56c7ff), rgb(0xb79bff), rgb(0xff8fb8), rgb(0xffc857)};
	unsigned turns = 0;
	const float x = swing(ms + 2500, face_width - Mark::width, paced(saver, 9100), &turns);
	const float y = swing(ms + 1700, face_height - Mark::height, paced(saver, 6700), &turns);
	const Colour colour = colours[saver[lcd_saver::COLOUR] ? turns % (sizeof(colours) / sizeof(*colours)) : 0];
	Colour shades[65];
	for (int i = 0; i <= 64; ++i) shades[i] = mix(0, colour, i / 64.0f);
	const int left = int(x), top = int(y);
	const unsigned right_part = unsigned((x - left) * 16), low_part = unsigned((y - top) * 16);
	for (int row = 0; row <= Mark::height; ++row) {
		if (top + row >= face_height) break;
		const uint8_t *above = mark.cover[row], *here = mark.cover[row + 1];
		Colour *line = canvas.pixels + (top + row) * face_width + left;
		for (int column = 0; column <= Mark::width && left + column < face_width; ++column) {
			const unsigned upper = above[column] * right_part + above[column + 1] * (16 - right_part);
			const unsigned lower = here[column] * right_part + here[column + 1] * (16 - right_part);
			line[column] = shades[(upper * low_part + lower * (16 - low_part) + 128) >> 8];
		}
	}
}

unsigned scatter(unsigned value)
{
	value = (value ^ value >> 15) * 0x2c1b3c6du;
	value = (value ^ value >> 12) * 0x297a2d39u;
	return value ^ value >> 15;
}

// How bright a star may be behind the clock: hardly at all among the small
// lines, and in full some 20 pixels away from them.
float behind(const Clock &c, const Point &star)
{
	if (!c.width) return 1;
	const float dx = fmaxf(fabsf(star.x - c.x) - c.width / 2, 0);
	const float dy = fmaxf(fmaxf(c.small - star.y, star.y - c.bottom), 0);
	return fminf(0.12f + sqrtf(dx * dx + dy * dy) / 20, 1);
}

// `front` is the clock that stands before them, or nullptr.
void draw_stars(Canvas &canvas, const lcd_saver::Saver &saver, const Clock *front, uint64_t ms)
{
	static const int amounts[] = {45, 90, 160};
	// As stars are, only a little: half of them white, some bluish, some warm.
	static const Colour colours[] = {rgb(0xffffff), rgb(0xffffff), rgb(0xffffff), rgb(0xffffff),
					 rgb(0xa9cbff), rgb(0x8fbaff), rgb(0xffe09c), rgb(0xffb58a)};
	const int stars = amounts[saver[lcd_saver::AMOUNT]];
	const uint64_t flight_ms = paced(saver, 7000);
	for (int i = 0; i < stars; ++i) {
		// Each one starts far away, passes, and starts anew elsewhere.
		const uint64_t age = ms + flight_ms + flight_ms * unsigned(i) / stars;
		const unsigned seed = scatter(unsigned(age / flight_ms) * 977u + unsigned(i) * 7919u + 1);
		const float gone = float(age % flight_ms) / flight_ms, away = 1.02f - gone;
		const float x = (float(seed & 0xfff) / 0xfff - 0.5f) * 150, y = (float(seed >> 12 & 0xfff) / 0xfff - 0.5f) * 90;
		const Point here[] = {{face_width / 2 + x / away, face_height / 2 + y / away}};
		if (here[0].x < -2 || here[0].x > face_width + 2 || here[0].y < -2 || here[0].y > face_height + 2) continue;
		const float light = front ? behind(*front, here[0]) : 1;
		stroke(canvas, here, 1, 1.4f + 2.8f * gone * gone,
		       mix(0, colours[saver[lcd_saver::COLOUR] ? seed >> 24 & 7 : 0], fminf(0.15f + 1.1f * gone, 1) * light));
	}
}

} // namespace

int draw_saver(Canvas &canvas, const lcd_saver::Saver &saver, const SaverScene &scene, uint64_t ms)
{
	switch (saver.picture) {
	case lcd_saver::CLOCK:
		draw_clock(canvas, lay_out(saver, scene, ms), saver, scene);
		return 1000;
	case lcd_saver::CLOCK_STARS: {
		const Clock clock = lay_out(saver, scene, ms);
		draw_stars(canvas, saver, &clock, ms);
		draw_clock(canvas, clock, saver, scene);
		return moving_ms;
	}
	case lcd_saver::LOGO: draw_logo(canvas, saver, ms); return moving_ms;
	case lcd_saver::STARS: draw_stars(canvas, saver, nullptr, ms); return moving_ms;
	default: return 1000;
	}
}

} // namespace panel
