#ifndef OLED_PANEL_H_
#define OLED_PANEL_H_

// The NanoKVM Pro's mini-display as the SSD1306 the board service draws for.
//
// The panel is a JD9853 TFT behind fbtft: /dev/fb0, 172x320 RGB565, portrait,
// mounted turned so its face is 320x172 landscape. The board service draws
// 128x64 one-bit pages with SSD1306 commands (oled_ctrl.cpp); this keeps the
// RAM those commands describe and shows it white on black at twice the size,
// centred on the face. Display off and on switch the backlight.

#include <stdint.h>

// Opens and blanks the framebuffer, backlight off until the display is
// switched on. False without the panel.
bool panel_open(void);

// One run as the board service sends it: run[0] is OLED_CMD or OLED_DATA,
// then len - 1 command or data bytes.
bool panel_write(const uint8_t *run, int len);

#endif // OLED_PANEL_H_
