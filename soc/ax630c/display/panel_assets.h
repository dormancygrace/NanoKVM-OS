#ifndef PANEL_ASSETS_H_
#define PANEL_ASSETS_H_

// The fonts and icons of the mini-display's menu, as panel-assets.py writes
// them: coverage masks of four bits a pixel, every row starting a byte.

#include <stdint.h>

struct PanelGlyph {
	uint16_t code;       // Unicode
	uint8_t width, height;
	int8_t left, top;    // of the mask from the pen: right of it, above the baseline
	uint8_t advance;
	uint32_t offset;     // into the font's masks
};

struct PanelFont {
	const PanelGlyph *glyphs; // by code
	uint16_t count;
	uint8_t ascent, descent;
	const uint8_t *alpha;
};

// 11 and 13 pixels medium, 15 semi-bold; Latin and Cyrillic.
extern const PanelFont panel_font_small, panel_font_text, panel_font_title;
// 34 pixels semi-bold: digits and ".:%-x" only.
extern const PanelFont panel_font_value;
// 76 pixels semi-bold: digits and ":" only, for the screensaver.
extern const PanelFont panel_font_clock;

// In the order of panel-assets.py.
enum PanelIcon {
	ICON_POWER, ICON_RESET, ICON_SWITCH, ICON_NETWORK, ICON_SCREEN, ICON_SYSTEM, ICON_EYE, ICON_BACK,
	ICON_CHECK, ICON_MOON, ICON_LANGUAGE, ICON_INFO, ICON_KNOB, ICON_LOGO, ICON_SAVER,
	ICON_HDMI, ICON_USB, ICON_WIFI, ICON_BLUETOOTH, ICON_ETHERNET, ICON_SD, ICON_MONITOR, ICON_KEYBOARD, ICON_MOUSE,
	ICON_COUNT,
	ICON_GLOBE = ICON_LANGUAGE
};
enum PanelIconSize { ICON_SMALL, ICON_MEDIUM, ICON_LARGE, ICON_HUGE, ICON_SIZES };

extern const uint8_t panel_icon_sizes[ICON_SIZES]; // the side in pixels
extern const uint8_t *const panel_icon_alpha[ICON_COUNT][ICON_SIZES];

#endif // PANEL_ASSETS_H_
