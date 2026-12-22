#ifndef OLED_PANEL_H_
#define OLED_PANEL_H_

// The NanoKVM Pro's mini-display.
//
// The panel is a JD9853 TFT behind fbtft: /dev/fb0, 172x320 RGB565, portrait,
// mounted turned so its face is 320x172 landscape. The board service shows
// whole pictures of the face (panel_main.cpp draws them) and keeps the
// display's on and off commands, which switch the backlight here.

#include <stdint.h>

// Map the framebuffer without disturbing the boot screen or backlight.
bool panel_open(void);

// One run as the board service sends it: run[0] is OLED_CMD or OLED_DATA,
// then len - 1 command or data bytes. Only display on and off act.
bool panel_write(const uint8_t *run, int len);

// A picture of the face: 172 rows of 320 RGB565 pixels from the top left.
void panel_show(const uint16_t *face);

// The backlight's level, 1 to 100.
void panel_brightness(int percent);
int panel_brightness_now(void);

#endif // OLED_PANEL_H_
