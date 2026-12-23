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

// A picture of the face: 172 rows of 320 RGB565 pixels from the top left.
// Returns when the panel has it.
void panel_show(const uint16_t *face);

// The panel's and the bus's timing, in nanoseconds. Measured on a Desk: the
// tearing-effect line rises every 16.56 ms and stays high 1.01 ms, and the
// driver's flush of a whole picture takes 12 to 15 ms, of half of one 6.5 to
// 9.5 ms, which is a byte in about 103 ns. The slower figure is the bus at
// 52 MHz.
constexpr int64_t panel_sync_least = 8000000, panel_sync_most = 40000000; // a believable pass
constexpr int64_t panel_sync_blank = 1012000; // of a pass, before the first row is shown
constexpr int64_t panel_sync_byte_least = 100, panel_sync_byte_most = 160; // one byte on the bus
constexpr int64_t panel_sync_lead = 800000; // from the flush to the first pixel on the bus
constexpr int64_t panel_sync_guard = 1500000; // kept clear at both ends of the window

// How long to hold a picture back so that sending it does not cross the
// panel's pass: `since` is the time since the panel began to show row 0,
// `period` the time from pass to pass, and the rows and columns are the
// framebuffer's that change.
int64_t panel_sync_wait(int64_t since, int64_t period, int top, int rows, int columns);

// The backlight's level, 1 to 100.
void panel_brightness(int percent);
int panel_brightness_now(void);

#endif // OLED_PANEL_H_
