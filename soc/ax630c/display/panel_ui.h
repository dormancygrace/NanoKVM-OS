#ifndef PANEL_UI_H_
#define PANEL_UI_H_

// The mini-display's screens: the status and the menu the knob drives.
// A turn selects a line or changes a value, a press opens or applies, a
// hold goes back; a dangerous action asks for a longer hold of its own.
// Nothing here touches the device: it draws on a canvas from the status it
// is given and asks the Host for every change.

#include "panel_gfx.h"

#include <stddef.h>

namespace panel {

struct Status {
	char hostname[40];
	char eth_ip[16], wifi_ip[16]; // empty without an address
	char mac[18];
	bool eth_link, wifi_module, wifi_link, hdmi, usb, atx;
	int viewers, width, height, fps;
	const char *codec;   // "H.265", or nullptr while nothing is encoded
	char version[32];
	int temperature;     // degrees Celsius, negative when unknown
	long uptime_minutes;
	char clock[6];       // HH:MM
};

enum Language { ENGLISH, RUSSIAN, LANGUAGES };

struct Settings {
	int brightness; // per cent, 10 to 100
	int sleep;      // seconds until the display sleeps, 0 for never
	int language;
};

constexpr int qr_side_max = 33; // QR version 4

struct Host {
	// Applied at once; saved when the value is accepted.
	void (*brightness)(int percent, bool save);
	void (*sleep)(int seconds);
	void (*language)(int language);
	void (*reboot)();
	// Fills side x side modules (1 is dark) and returns the side, 0 on failure.
	int (*qr)(const char *text, uint8_t *modules);
};

class Menu {
public:
	Menu(const Host &host, const Settings &settings);
	// The knob, in the order it happened; `now` is a monotonic time in ms.
	void turn(int steps, uint64_t now);
	void button(bool down, uint64_t now);
	// Draws the frame. Returns in how many ms the next one is due if nothing
	// happens before.
	int draw(Canvas &canvas, const Status &status, uint64_t now);
	bool at_home() const { return screen_ == HOME; }
	// Back to the status, as after a sleep.
	void reset();
	// Settings changed elsewhere (the web interface writes the same files).
	void settings(const Settings &settings);

private:
	enum Screen { HOME, SECTIONS, NETWORK, ADDRESS_QR, DISPLAY, BRIGHTNESS, SLEEP, SYSTEM, LANGUAGE, REBOOT };
	struct Row;
	static constexpr int max_rows = 10;

	int rows(Screen screen, Row *out) const;
	void open(Screen screen);
	void back();
	void press();
	void draw_home(Canvas &canvas) const;
	void draw_sections(Canvas &canvas) const;
	void draw_list(Canvas &canvas);
	void draw_brightness(Canvas &canvas) const;
	void draw_qr(Canvas &canvas) const;
	void draw_hold(Canvas &canvas, float part) const;
	const char *tr(int id) const;
	void duration(int seconds, char *out, size_t size) const;

	Host host_;
	Settings settings_;
	Status status_; // of the last frame
	Screen screen_ = HOME;
	int section_ = 0;       // on SECTIONS
	int focus_ = 0, top_ = 0; // of a list
	int focus_of_[REBOOT + 1] = {}; // where each list was left
	int edit_ = 0;          // BRIGHTNESS: the value shown
	bool down_ = false, used_ = false; // the button, and whether this press already acted
	uint64_t down_at_ = 0, input_at_ = 0;
	// The restart: decided, its full ring drawn, asked of the host.
	bool restarting_ = false, restart_sent_ = false, restart_done_ = false;
};

} // namespace panel

#endif // PANEL_UI_H_
