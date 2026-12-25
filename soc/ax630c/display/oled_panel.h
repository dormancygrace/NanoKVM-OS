#ifndef OLED_PANEL_H_
#define OLED_PANEL_H_

// The NanoKVM Pro's mini-display.
//
// The panel is a JD9853 TFT behind fbtft: /dev/fb0, 172x320 RGB565, portrait,
// mounted turned so its face is 320x172 landscape. The board service shows
// whole pictures of the face (panel_main.cpp draws them) and keeps the
// display's on and off commands, which switch the backlight here.

#include <stdint.h>

// Open the framebuffer without disturbing the boot screen or backlight.
bool panel_open(void);

// One run as the board service sends it: run[0] is OLED_CMD or OLED_DATA,
// then len - 1 command or data bytes. Only display on and off act.
bool panel_write(const uint8_t *run, int len);

// Before a picture is drawn. Each picture is meant for one pass of the panel,
// the next that it can still make and never the last one's: this waits until
// it is time to draw for it, and returns when that pass begins, in
// microseconds of CLOCK_MONOTONIC. 0, at once, if the panel's passes are not
// known.
uint64_t panel_aim(void);

// A picture of the face: 172 rows of 320 RGB565 pixels from the top left.
// It is sent while the caller goes on; a second one waits until the first is
// under way.
void panel_show(const uint16_t *face);

// The panel's and the bus's timing, in nanoseconds. Measured on a Desk: the
// tearing-effect line rises every 16.56 ms and stays high 1.01 ms, and the
// driver's flush of a whole picture takes 12 to 15 ms, of half of one 6.5 to
// 9.5 ms, which is a byte in about 103 ns. The slower figure is the bus at
// 52 MHz.
constexpr int64_t panel_sync_least = 8000000, panel_sync_most = 40000000; // a believable pass
constexpr int64_t panel_sync_blank = 1012000; // of a pass, before the first row is shown
constexpr int64_t panel_sync_byte_least = 100, panel_sync_byte_most = 160; // one byte on the bus
constexpr int64_t panel_sync_lead = 1500000; // from the flush to the first pixel on the bus, give or take 1 ms
constexpr int64_t panel_sync_guard = 1500000; // kept clear at both ends of the window

// When to flush a picture so that sending it does not cross the panel's
// pass, in nanoseconds from the moment the panel began to show row 0 of one
// pass, for the picture to be shown whole by the pass after it. `period` is
// the time from pass to pass; the rows and columns are the framebuffer's
// that change.
struct PanelWindow {
	int64_t opens, closes;
};
PanelWindow panel_sync_window(int64_t period, int top, int rows, int columns);

// The backlight's level, 1 to 100.
void panel_brightness(int percent);
int panel_brightness_now(void);

#endif // OLED_PANEL_H_
