#ifndef PANEL_SAVER_H_
#define PANEL_SAVER_H_

// The mini-display's screensavers: what it shows after a while without the
// knob and without a finger, until one of them is used. Each picture follows
// from the time alone, so frames may come at any pace.

#include "panel_gfx.h"

#include <stdint.h>

namespace panel {

enum Saver {
	SAVER_OFF,
	SAVER_HOME,  // the status stays, only darker
	SAVER_CLOCK, // the time, the date and the address
	SAVER_CLOCK_STARS, // the same in front of the stars
	SAVER_LOGO,  // the project's mark, from edge to edge
	SAVER_STARS, // a flight through them
	SAVERS
};

struct SaverText {
	const char *clock, *date, *address; // SAVER_CLOCK and SAVER_CLOCK_STARS
	int viewers;
};

// Draws the clock, the logo or the stars, `ms` after it began, on a canvas
// that is black. Returns in how many ms the next frame is due.
int draw_saver(Canvas &canvas, int saver, const SaverText &text, uint64_t ms);

} // namespace panel

#endif // PANEL_SAVER_H_
