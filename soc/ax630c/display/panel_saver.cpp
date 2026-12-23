#include "panel_saver.h"

#include <math.h>
#include <stdio.h>

namespace panel {

namespace {

// The panel shows some 60 pictures a second. The logo, a small part of the
// face, moves with every second one, the stars, which take a whole picture
// each time, with every third: these pauses leave room to draw and send one.
constexpr int logo_ms = 20, stars_ms = 33;

// To and fro between 0 and `range`, a whole way in `way_ms`; `turns` counts
// the ends it met.
float swing(uint64_t ms, float range, uint64_t way_ms, unsigned *turns = nullptr)
{
	const uint64_t way = ms / way_ms;
	const float part = float(ms % way_ms) / way_ms;
	if (turns) *turns += unsigned(way);
	return range * (way & 1 ? 1 - part : part);
}

int draw_clock(Canvas &canvas, const SaverText &saver, uint64_t ms)
{
	// The block wanders a pixel at a time, too slowly to be seen moving.
	const int x = face_width / 2 + int(lroundf(swing(ms + 120000, 60, 240000))) - 30;
	const int y = 8 + int(lroundf(swing(ms + 80000, 34, 170000)));
	const Colour bright = rgb(0xf5f5f5), soft = rgb(0xcfcfcf), muted = rgb(0x8c8c8c);
	text(canvas, panel_font_clock, x, y - 8, saver.clock, bright, CENTRE);
	text(canvas, panel_font_title, x, y + 78, saver.date, soft, CENTRE);
	char viewers[16];
	snprintf(viewers, sizeof(viewers), "%d", saver.viewers);
	const int address = text_width(panel_font_text, saver.address);
	const int gap = address ? 14 : 0;
	const int eye = saver.viewers > 0 ? gap + panel_icon_sizes[ICON_SMALL] + 4 + text_width(panel_font_text, viewers) : 0;
	int left = x - (address + eye) / 2;
	left += text(canvas, panel_font_text, left, y + 102, saver.address, muted) + gap;
	if (eye) {
		// Somebody is watching the computer: worth knowing from afar.
		const Colour accent = rgb(0x45e9a0);
		icon(canvas, ICON_EYE, ICON_SMALL, left, y + 103, accent);
		text(canvas, panel_font_text, left + panel_icon_sizes[ICON_SMALL] + 4, y + 102, viewers, accent);
	}
	return 1000;
}

int draw_logo(Canvas &canvas, uint64_t ms)
{
	static const Colour colours[] = {rgb(0x45e9a0), rgb(0x56c7ff), rgb(0xb79bff), rgb(0xff8fb8), rgb(0xffc857)};
	// The mark of boot-logo.svg, whose box is 64 units and whose drawing
	// takes 0 to 64 by 3 to 53 of them.
	constexpr float scale = 1.1f, width = 64 * scale, height = 50 * scale;
	unsigned turns = 0;
	const float x = swing(ms + 2500, face_width - width, 9100, &turns);
	const float y = swing(ms + 1700, face_height - height, 6700, &turns) - 3 * scale;
	const Colour colour = colours[turns % (sizeof(colours) / sizeof(*colours))];
	const auto at = [&](float px, float py) { return Point{x + px * scale, y + py * scale}; };
	const Point left[] = {at(25, 8), at(5, 28), at(25, 48)}, right[] = {at(39, 16), at(59, 36), at(39, 56)};
	stroke(canvas, left, 3, 10 * scale, colour);
	stroke(canvas, right, 3, 10 * scale, colour);
	// The square between them: a line around its middle fills it.
	const Point middle[] = {at(29, 29), at(35, 29), at(35, 35), at(29, 35), at(29, 29)};
	stroke(canvas, middle, 5, 6 * scale, colour);
	return logo_ms;
}

unsigned scatter(unsigned value)
{
	value = (value ^ value >> 15) * 0x2c1b3c6du;
	value = (value ^ value >> 12) * 0x297a2d39u;
	return value ^ value >> 15;
}

int draw_stars(Canvas &canvas, uint64_t ms)
{
	constexpr int stars = 90;
	constexpr uint64_t flight_ms = 7000;
	static const Colour colours[] = {rgb(0xffffff), rgb(0xffffff), rgb(0xcfe4ff), rgb(0xffe9c9)};
	for (int i = 0; i < stars; ++i) {
		// Each one starts far away, passes, and starts anew elsewhere.
		const uint64_t age = ms + flight_ms + flight_ms * unsigned(i) / stars;
		const unsigned seed = scatter(unsigned(age / flight_ms) * 977u + unsigned(i) * 7919u + 1);
		const float gone = float(age % flight_ms) / flight_ms, away = 1.02f - gone;
		const float x = (float(seed & 0xfff) / 0xfff - 0.5f) * 150, y = (float(seed >> 12 & 0xfff) / 0xfff - 0.5f) * 90;
		const Point here[] = {{face_width / 2 + x / away, face_height / 2 + y / away}};
		if (here[0].x < -2 || here[0].x > face_width + 2 || here[0].y < -2 || here[0].y > face_height + 2) continue;
		stroke(canvas, here, 1, 1.4f + 2.8f * gone * gone, mix(0, colours[seed >> 24 & 3], 0.15f + 1.1f * gone));
	}
	return stars_ms;
}

} // namespace

int draw_saver(Canvas &canvas, int saver, const SaverText &text, uint64_t ms)
{
	switch (saver) {
	case SAVER_CLOCK: return draw_clock(canvas, text, ms);
	case SAVER_LOGO: return draw_logo(canvas, ms);
	case SAVER_STARS: return draw_stars(canvas, ms);
	default: return 1000;
	}
}

} // namespace panel
