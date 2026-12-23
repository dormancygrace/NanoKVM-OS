#include "panel_gfx.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace panel {

namespace {

// Coverage is 0 to 255.
void blend(Canvas &canvas, int x, int y, Colour colour, unsigned coverage)
{
	if (x < canvas.clip_left || y < canvas.clip_top || x >= canvas.clip_right || y >= canvas.clip_bottom || !coverage)
		return;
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

// The pixels from x to `end` of line y, covered whole.
void fill(Canvas &canvas, int x, int end, int y, Colour colour)
{
	if (y < canvas.clip_top || y >= canvas.clip_bottom) return;
	if (x < canvas.clip_left) x = canvas.clip_left;
	if (end > canvas.clip_right) end = canvas.clip_right;
	Colour *line = canvas.pixels + y * face_width;
	for (; x < end; ++x) line[x] = colour;
}

// A line on its way to black, as mix() would have it at `part`.
void dimmed(Colour *to, const Colour *from, int count, float part)
{
	const unsigned s = 256 - unsigned(clamp01(part) * 256 + 0.5f);
	for (int i = 0; i < count; ++i) {
		const unsigned pixel = from[i];
		to[i] = Colour(((pixel & 0xf800) * s >> 8 & 0xf800) | ((pixel & 0x07e0) * s >> 8 & 0x07e0) | (pixel & 0x1f) * s >> 8);
	}
}

} // namespace

Colour mix(Colour a, Colour b, float part)
{
	const unsigned t = unsigned(clamp01(part) * 256 + 0.5f), s = 256 - t;
	const unsigned r = ((a >> 11) * s + (b >> 11) * t) >> 8;
	const unsigned g = ((a >> 5 & 0x3f) * s + (b >> 5 & 0x3f) * t) >> 8;
	const unsigned bl = ((a & 0x1f) * s + (b & 0x1f) * t) >> 8;
	return Colour(r << 11 | g << 5 | bl);
}

void clear(Canvas &canvas, Colour colour)
{
	for (Colour &pixel : canvas.pixels) pixel = colour;
}

void clip(Canvas &canvas, int x, int y, int w, int h)
{
	canvas.clip_left = x < 0 ? 0 : x;
	canvas.clip_top = y < 0 ? 0 : y;
	canvas.clip_right = x + w > face_width ? face_width : x + w;
	canvas.clip_bottom = y + h > face_height ? face_height : y + h;
}

void unclip(Canvas &canvas) { clip(canvas, 0, 0, face_width, face_height); }

void slide(Canvas &canvas, const Canvas &from, float part, bool forward)
{
	part = clamp01(part);
	// The picture underneath moves a third as far, and is dimmed while it is
	// covered.
	const float under = forward ? part : 1 - part;
	const int edge = int((forward ? 1 - part : part) * face_width + 0.5f);
	const int lag = int(under * face_width * 0.3f + 0.5f);
	const int seen = edge < face_width - lag ? edge : face_width - lag;
	const float dim = under * 0.6f;
	const size_t rest = sizeof(Colour) * (face_width - edge);
	for (int y = 0; y < face_height; ++y) {
		Colour *line = canvas.pixels + y * face_width;
		const Colour *old = from.pixels + y * face_width;
		if (forward) {
			// Its own picture from the edge on, the old one before it.
			memmove(line + edge, line, rest);
			dimmed(line, old + lag, seen, dim);
		} else {
			// The old picture from the edge on, its own before it.
			dimmed(line, line + lag, seen, dim);
			memcpy(line + edge, old, rest);
		}
		for (int x = seen; x < edge; ++x) line[x] = 0;
	}
}

void page(Canvas &canvas, const Canvas &second, int offset, bool canvas_is_main)
{
	if (offset > face_height) offset = face_height;
	if (offset < -face_height) offset = -face_height;
	if (offset == 0 && canvas_is_main) return;
	const size_t line = sizeof(Colour) * face_width;
	// Lines of the main picture that stay in sight, and where the other's
	// lines go: above them when the main one moved down, below otherwise.
	const int kept = face_height - abs(offset);
	const int main_to = offset > 0 ? offset : 0, main_from = offset > 0 ? 0 : -offset;
	const int other_to = offset > 0 ? 0 : kept, other_from = offset > 0 ? kept : 0;
	if (canvas_is_main) {
		memmove(canvas.pixels + main_to * face_width, canvas.pixels + main_from * face_width, line * kept);
		memcpy(canvas.pixels + other_to * face_width, second.pixels + other_from * face_width, line * abs(offset));
	} else {
		memmove(canvas.pixels + other_to * face_width, canvas.pixels + other_from * face_width, line * abs(offset));
		memcpy(canvas.pixels + main_to * face_width, second.pixels + main_from * face_width, line * kept);
	}
}

// Only the corners need their coverage worked out, which is slow: a box
// covers most of its pixels whole, and a frame leaves most of its alone.
void box(Canvas &canvas, int x, int y, int w, int h, int radius, Colour colour)
{
	for (int py = 0; py < h; ++py) {
		const bool corners = py < radius || py >= h - radius;
		const int left = corners ? (radius < w ? radius : w) : 0;
		const int right = corners ? (w - radius > left ? w - radius : left) : w;
		for (int px = 0; px < left; ++px)
			blend(canvas, x + px, y + py, colour, unsigned(rounded(px, py, w, h, radius) * 255));
		fill(canvas, x + left, x + right, y + py, colour);
		for (int px = right; px < w; ++px)
			blend(canvas, x + px, y + py, colour, unsigned(rounded(px, py, w, h, radius) * 255));
	}
}

void frame(Canvas &canvas, int x, int y, int w, int h, int radius, int thickness, Colour colour)
{
	const float inner = radius > thickness ? radius - thickness : 0;
	const int side = radius > thickness ? radius : thickness;
	for (int py = 0; py < h; ++py) {
		const bool corners = py < side || py >= h - side;
		// Where the hole begins and ends on this line, if it has any.
		const int margin = corners ? side : thickness;
		const bool hole_here = py >= thickness && py < h - thickness && w > 2 * margin;
		for (int px = 0; px < w; ++px) {
			if (hole_here && px == margin) px = w - margin;
			const float hole = rounded(px - thickness, py - thickness, w - 2 * thickness, h - 2 * thickness, inner);
			blend(canvas, x + px, y + py, colour, unsigned(clamp01(rounded(px, py, w, h, radius) - hole) * 255));
		}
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

void stroke(Canvas &canvas, const Point *points, int count, float thickness, Colour colour)
{
	const float half = thickness / 2;
	float left = points[0].x, right = left, top = points[0].y, bottom = top;
	for (int i = 1; i < count; ++i) {
		left = fminf(left, points[i].x);
		right = fmaxf(right, points[i].x);
		top = fminf(top, points[i].y);
		bottom = fmaxf(bottom, points[i].y);
	}
	const auto within = [](float value, int low, int high) { return value < low ? low : value > high ? high : int(value); };
	const int x0 = within(floorf(left - half - 1), canvas.clip_left, canvas.clip_right);
	const int x1 = within(ceilf(right + half + 1), canvas.clip_left, canvas.clip_right);
	const int y0 = within(floorf(top - half - 1), canvas.clip_top, canvas.clip_bottom);
	const int y1 = within(ceilf(bottom + half + 1), canvas.clip_top, canvas.clip_bottom);
	for (int py = y0; py < y1; ++py)
		for (int px = x0; px < x1; ++px) {
			const float x = px + 0.5f, y = py + 0.5f;
			// To the nearest piece of the line, squared.
			float nearest = 1e9f;
			for (int i = 0; i < count; ++i) {
				const Point &a = points[i], &b = points[i + 1 < count ? i + 1 : i];
				const float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
				const float along = length > 0 ? clamp01(((x - a.x) * dx + (y - a.y) * dy) / length) : 0;
				const float ex = x - a.x - along * dx, ey = y - a.y - along * dy;
				nearest = fminf(nearest, ex * ex + ey * ey);
			}
			if (nearest >= (half + 0.5f) * (half + 0.5f)) continue;
			// The root is only worth its time at the edge.
			const bool whole = half > 0.5f && nearest <= (half - 0.5f) * (half - 0.5f);
			blend(canvas, px, py, colour, whole ? 255 : unsigned(clamp01(half + 0.5f - sqrtf(nearest)) * 255));
		}
}

void dim(Canvas &canvas, float part) { dimmed(canvas.pixels, canvas.pixels, face_width * face_height, part); }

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
