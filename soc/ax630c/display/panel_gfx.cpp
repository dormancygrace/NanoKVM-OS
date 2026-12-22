#include "panel_gfx.h"

#include <math.h>

namespace panel {

namespace {

// Coverage is 0 to 255.
void blend(Canvas &canvas, int x, int y, Colour colour, unsigned coverage)
{
	if (x < 0 || y < 0 || x >= face_width || y >= face_height || !coverage) return;
	Colour &pixel = canvas.pixels[y * face_width + x];
	if (coverage >= 255) {
		pixel = colour;
		return;
	}
	const unsigned a = coverage + (coverage >> 7), b = 256 - a;
	const unsigned r = ((colour >> 11) * a + (pixel >> 11) * b) >> 8;
	const unsigned g = ((colour >> 5 & 0x3f) * a + (pixel >> 5 & 0x3f) * b) >> 8;
	const unsigned bl = ((colour & 0x1f) * a + (pixel & 0x1f) * b) >> 8;
	pixel = Colour(r << 11 | g << 5 | bl);
}

float clamp01(float value) { return value < 0 ? 0 : value > 1 ? 1 : value; }

// How much of pixel (px, py) a w x h rectangle at the origin with rounded
// corners covers.
float rounded(int px, int py, int w, int h, float radius)
{
	if (radius <= 0) return px >= 0 && py >= 0 && px < w && py < h;
	const float x = px + 0.5f, y = py + 0.5f;
	const float dx = x < radius ? radius - x : x > w - radius ? x - (w - radius) : 0;
	const float dy = y < radius ? radius - y : y > h - radius ? y - (h - radius) : 0;
	if (dx <= 0 || dy <= 0) return px >= 0 && py >= 0 && px < w && py < h;
	return clamp01(radius + 0.5f - sqrtf(dx * dx + dy * dy));
}

const PanelGlyph *glyph(const PanelFont &font, unsigned code)
{
	int low = 0, high = font.count - 1;
	while (low <= high) {
		const int middle = (low + high) / 2;
		if (font.glyphs[middle].code == code) return &font.glyphs[middle];
		if (font.glyphs[middle].code < code) low = middle + 1;
		else high = middle - 1;
	}
	return nullptr;
}

// The next code point of well-formed UTF-8; a stray byte reads as '?'.
unsigned next(const char *&text)
{
	const unsigned char first = *text++;
	if (first < 0x80) return first;
	const int more = first >= 0xf0 ? 3 : first >= 0xe0 ? 2 : first >= 0xc0 ? 1 : -1;
	if (more < 0) return '?';
	unsigned code = first & (0x3f >> more);
	for (int i = 0; i < more; ++i) {
		if ((*text & 0xc0) != 0x80) return '?';
		code = code << 6 | (*text++ & 0x3f);
	}
	return code;
}

void mask(Canvas &canvas, const uint8_t *alpha, int w, int h, int x, int y, Colour colour)
{
	const int stride = (w + 1) / 2;
	for (int row = 0; row < h; ++row)
		for (int column = 0; column < w; ++column) {
			const uint8_t pair = alpha[row * stride + column / 2];
			blend(canvas, x + column, y + row, colour, (column & 1 ? pair & 15 : pair >> 4) * 17);
		}
}

} // namespace

void clear(Canvas &canvas, Colour colour)
{
	for (Colour &pixel : canvas.pixels) pixel = colour;
}

void box(Canvas &canvas, int x, int y, int w, int h, int radius, Colour colour)
{
	for (int py = 0; py < h; ++py)
		for (int px = 0; px < w; ++px)
			blend(canvas, x + px, y + py, colour, unsigned(rounded(px, py, w, h, radius) * 255));
}

void frame(Canvas &canvas, int x, int y, int w, int h, int radius, int thickness, Colour colour)
{
	const float inner = radius > thickness ? radius - thickness : 0;
	for (int py = 0; py < h; ++py)
		for (int px = 0; px < w; ++px) {
			const float hole = rounded(px - thickness, py - thickness, w - 2 * thickness, h - 2 * thickness, inner);
			blend(canvas, x + px, y + py, colour, unsigned(clamp01(rounded(px, py, w, h, radius) - hole) * 255));
		}
}

void ring(Canvas &canvas, int cx, int cy, int radius, int thickness, float part, Colour colour, Colour track)
{
	const float turn = 6.2831853f;
	for (int py = -radius; py < radius; ++py)
		for (int px = -radius; px < radius; ++px) {
			const float x = px + 0.5f, y = py + 0.5f, distance = sqrtf(x * x + y * y);
			const float band = clamp01(radius + 0.5f - distance) * clamp01(distance - (radius - thickness) + 0.5f);
			if (band <= 0) continue;
			float angle = atan2f(x, -y); // from the top, clockwise
			if (angle < 0) angle += turn;
			blend(canvas, cx + px, cy + py, angle < part * turn ? colour : track, unsigned(band * 255));
		}
}

int text_width(const PanelFont &font, const char *utf8)
{
	int width = 0;
	while (*utf8) {
		const PanelGlyph *g = glyph(font, next(utf8));
		if (!g) g = glyph(font, '?');
		if (g) width += g->advance;
	}
	return width;
}

int text(Canvas &canvas, const PanelFont &font, int x, int y, const char *utf8, Colour colour, Align align)
{
	const int width = text_width(font, utf8);
	int pen = align == LEFT ? x : align == CENTRE ? x - width / 2 : x - width;
	while (*utf8) {
		const PanelGlyph *g = glyph(font, next(utf8));
		if (!g) g = glyph(font, '?');
		if (!g) continue;
		mask(canvas, font.alpha + g->offset, g->width, g->height, pen + g->left, y + font.ascent - g->top, colour);
		pen += g->advance;
	}
	return width;
}

void icon(Canvas &canvas, PanelIcon id, PanelIconSize size, int x, int y, Colour colour)
{
	const int side = panel_icon_sizes[size];
	mask(canvas, panel_icon_alpha[id][size], side, side, x, y, colour);
}

} // namespace panel
