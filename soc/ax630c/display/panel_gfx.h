#ifndef PANEL_GFX_H_
#define PANEL_GFX_H_

// Drawing for the mini-display's menu: a 320x172 RGB565 picture of the
// panel's face, with anti-aliased text, icons and rounded shapes.

#include "panel_assets.h"

#include <stdint.h>

namespace panel {

constexpr int face_width = 320, face_height = 172;

using Colour = uint16_t;
constexpr Colour rgb(unsigned value)
{
	return Colour((value >> 16 & 0xf8) << 8 | (value >> 8 & 0xfc) << 3 | (value & 0xff) >> 3);
}

// The colour `part` (0 to 1) of the way from a to b.
Colour mix(Colour a, Colour b, float part);

struct Canvas {
	Colour pixels[face_width * face_height];
	// Drawing stays inside this rectangle (the right and bottom edges are
	// outside it).
	int clip_left = 0, clip_top = 0, clip_right = face_width, clip_bottom = face_height;
};

void clear(Canvas &canvas, Colour colour);
// Limits drawing to a rectangle; unclip() gives the whole face back.
void clip(Canvas &canvas, int x, int y, int w, int h);
void unclip(Canvas &canvas);
// One screen taking another's place: at `part` 0 the canvas shows `from`, at
// 1 what it held itself. Forward, its own picture comes in from the right
// over the old one; backward, the old one leaves to the right from over it.
void slide(Canvas &canvas, const Canvas &from, float part, bool forward);
// Two pictures one above the other, `offset` lines down: the main one is in
// place at 0 and the other comes in from above (offset > 0) or from below.
// The canvas holds the main one, or the other one if `canvas_is_main` is
// false, and gets the result; `second` is the one it does not hold.
void page(Canvas &canvas, const Canvas &second, int offset, bool canvas_is_main);
// A filled rectangle with corners of the given radius.
void box(Canvas &canvas, int x, int y, int w, int h, int radius, Colour colour);
// Its outline, drawn inside it.
void frame(Canvas &canvas, int x, int y, int w, int h, int radius, int thickness, Colour colour);
struct Point {
	float x, y;
};
// A line with round ends and joints through the points, which may lie
// between pixels; one point alone is a dot of that thickness.
void stroke(Canvas &canvas, const Point *points, int count, float thickness, Colour colour);
// The whole picture on its way to black: at `part` 1 it is.
void dim(Canvas &canvas, float part);
// A ring around (cx, cy), `part` of it (0 to 1, clockwise from the top) in
// `colour` and the rest in `track`.
void ring(Canvas &canvas, int cx, int cy, int radius, int thickness, float part, Colour colour, Colour track);

enum Align { LEFT, CENTRE, RIGHT };
// UTF-8 text with its top at y (the font's ascent above the baseline); x is
// its left edge, centre or right edge. Returns the width drawn.
int text(Canvas &canvas, const PanelFont &font, int x, int y, const char *utf8, Colour colour, Align align = LEFT);
int text_width(const PanelFont &font, const char *utf8);
void icon(Canvas &canvas, PanelIcon id, PanelIconSize size, int x, int y, Colour colour);

} // namespace panel

#endif // PANEL_GFX_H_
