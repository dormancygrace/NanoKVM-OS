#ifndef PANEL_SAVER_H_
#define PANEL_SAVER_H_

// The mini-display's screensavers: what it shows after a while without the
// knob and without a finger, until one of them is used. Each picture follows
// from the time alone, so frames may come at any pace.

#include "lcd_saver.hpp"
#include "panel_gfx.h"

#include <stdint.h>

namespace panel {

// What a clock can show with the time.
struct SaverScene {
	const char *clock, *date, *address;
	int viewers;
	bool hdmi, hdmi_out, usb, keyboard, mouse, atx, sd, ethernet, wifi_module, wifi, bluetooth, internet;
};

// Draws the chosen picture (not the status), `ms` after it began, on a canvas
// that is black. Returns in how many ms the next frame is due.
int draw_saver(Canvas &canvas, const lcd_saver::Saver &saver, const SaverScene &scene, uint64_t ms);

} // namespace panel

#endif // PANEL_SAVER_H_
