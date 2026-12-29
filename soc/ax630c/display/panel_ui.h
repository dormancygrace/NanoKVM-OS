#ifndef PANEL_UI_H_
#define PANEL_UI_H_

// The mini-display's screens: the status and the menu the knob drives.
// A turn selects a line or changes a value, a press opens or applies, a
// hold goes back; a dangerous action asks for a longer hold of its own.
// A finger does the same on the panel: a tap opens what it lands on, a drag
// moves the sections, a list or a value, a swipe to the right goes back. A
// hold is the knob's alone.
// What is drawn follows what is selected in a short motion, and one screen
// slides over another.
// Nothing here touches the device: it draws on a canvas from the status it
// is given and asks the Host for every change.

#include "panel_gfx.h"
#include "panel_saver.h"

#include <stddef.h>

namespace panel {

constexpr int max_channels = 8;
constexpr int frame_ms = 16; // draw() asks for the next frame while something moves

// The connected computer's controls, which the server holds.
struct Computer {
	bool power;       // its power and reset buttons can be pressed from here
	bool code_set;    // the code that opens them is set
	int power_led;    // 1 on, 0 off, negative when unknown
	int channels;     // of the KVM switch in front of it, 0 without one
	int channel;      // the one in use, 0 when unknown
	bool channel_on[max_channels];
	char channel_name[max_channels][24]; // empty for "Channel n"
};

struct Status {
	char hostname[40];
	char eth_ip[16], wifi_ip[16]; // empty without an address
	char mac[18];
	bool eth_link, wifi_module, wifi_link, bluetooth, hdmi, usb, atx;
	bool hdmi_out;       // a monitor on the output
	bool keyboard, mouse; // the computer has them from us
	bool sd;             // a card is in
	bool internet;       // the screensaver's address answers; asked while it shows that
	bool capture_paused; // the HDMI receiver has no power; hdmi: a cable is in
	int viewers, width, height, fps;
	const char *codec;   // "H.265", or nullptr while nothing is encoded
	char version[32];
	int temperature;     // degrees Celsius, negative when unknown
	long uptime_minutes;
	char clock[6];       // HH:MM
	int weekday, day, month; // 0 to 6 from Sunday, 1 to 31, 0 to 11
	Computer computer;
};

enum Language { ENGLISH, RUSSIAN, LANGUAGES };

struct Settings {
	int brightness; // per cent, 10 to 100
	int sleep;      // seconds until the display sleeps, 0 for never
	int language;
	lcd_saver::Saver saver;
};

constexpr int qr_side_max = 33; // QR version 4
constexpr int code_digits = 4;

enum Button { BUTTON_POWER, BUTTON_POWER_LONG, BUTTON_RESET };
enum Reply { REPLY_OK, REPLY_WRONG_CODE, REPLY_LOCKED, REPLY_FAILED };

struct Host {
	// Applied at once; saved when the value is accepted.
	void (*brightness)(int percent, bool save);
	void (*sleep)(int seconds);
	void (*language)(int language);
	void (*saver)(const lcd_saver::Saver &saver);
	// False when the restart could not be asked for.
	bool (*reboot)();
	// Whether the knob's button is down and everything it did has reached the
	// menu: a hold counts only then, as a release may be on its way.
	bool (*knob_held)();
	// Fills side x side modules (1 is dark) and returns the side, 0 on failure.
	int (*qr)(const char *text, uint8_t *modules);
	// The server's part. These take their time: the frame that says so is
	// drawn before the call. wait is how long a locked code stays locked.
	Reply (*unlock)(const char *code, int *wait_seconds);
	Reply (*press)(Button button, const char *code);
	Reply (*channel)(int channel);
};

class Menu {
public:
	Menu(const Host &host, const Settings &settings);
	// The knob, in the order it happened; `now` is the monotonic time in ms
	// at which it happened, not the one at which it was read.
	void turn(int steps, uint64_t now);
	void button(bool down, uint64_t now);
	// A finger on the panel, in face pixels: landing and moving (down), then
	// lifting where it last was.
	void touch(bool down, int x, int y, uint64_t now);
	// The input was lost (an event dropped, the knob or the touchscreen
	// switched off or gone): what was held is let go without acting, and only
	// a fresh press or touch counts. `followed`: a finger that is down may
	// still be reported, up to its lift.
	void cancel(bool followed = false);
	// Draws the frame on the canvas the last one was drawn on. `now` is no
	// later than the time up to which the knob's events were all passed in: a
	// hold is measured against it. `shown` is when the panel will show the
	// frame, in microseconds: what moves is drawn where it will be then.
	// Returns in how many ms the next frame is due if nothing happens before.
	int draw(Canvas &canvas, const Status &status, uint64_t now, uint64_t shown);
	bool at_home() const { return screen_ == HOME; }
	// Back to the status, as after a sleep.
	void reset();
	// The display was off or showed something else: the screensaver ends and
	// its delay starts with the next frame.
	void rouse();
	bool saver_shown() const { return saver_on_; }
	// Settings changed elsewhere (the web interface writes the same files).
	void settings(const Settings &settings);

private:
	enum Screen {
		HOME, SECTIONS, CODE, POWER, CHANNELS, NETWORK, ADDRESS_QR, DISPLAY, BRIGHTNESS, SLEEP,
		SAVER, SAVER_STYLE, SAVER_DELAY, SAVER_LEVEL, SYSTEM, LANGUAGE, HOLD, SCREENS
	};
	enum Held { HELD_RESTART, HELD_POWER_LONG, HELD_RESET };
	enum Task { TASK_NONE, TASK_UNLOCK, TASK_PRESS, TASK_CHANNEL, TASK_RESTART };
	struct Row;
	static constexpr int max_rows = 10, max_sections = 5;
	// How far what is drawn is from what is selected, and how fast it moves.
	struct Motion {
		float x = 0, v = 0;
	};
	enum Axis { AXIS_NONE, AXIS_ACROSS, AXIS_ALONG };
	// What a finger takes along as a whole: the screen to the right, back to
	// the one it came from, or the status and the menu, one above the other.
	enum Pull { PULL_NONE, PULL_BACK, PULL_PAGE };

	int rows(Screen screen, Row *out) const;
	int section_list(Screen *out) const;
	void open(Screen screen);
	void back();
	Screen parent() const;
	bool swipes_back() const;
	void lock();
	void fail_restart();
	void press(uint64_t now);
	void start(Task task, int argument);
	void run(uint64_t now);
	void notice(int text, bool bad, uint64_t now);
	int channel_step(int from, int steps) const;
	void still();
	void focus(int row);
	void drag(int dx, int dy, uint64_t now);
	void release(int dx, int dy);
	void point_section(int x);
	void tap(int x, int y, uint64_t now);
	void set_brightness(int x);
	bool saver_dims() const;
	void start_saver();
	void wake();
	bool wakes(bool used);
	int saver_frame(Canvas &canvas, uint64_t shown);
	void draw_parent(Canvas &canvas);
	void draw_home(Canvas &canvas) const;
	void draw_sections(Canvas &canvas);
	void draw_list(Canvas &canvas);
	void draw_code(Canvas &canvas, uint64_t now) const;
	void draw_channels(Canvas &canvas) const;
	void draw_brightness(Canvas &canvas) const;
	void draw_qr(Canvas &canvas) const;
	void draw_hold(Canvas &canvas, float part) const;
	const char *tr(int id) const;
	void duration(int seconds, char *out, size_t size) const;
	void channel_name(int channel, char *out, size_t size) const;

	Host host_;
	Settings settings_;
	Status status_; // of the last frame
	Screen screen_ = HOME;
	int section_ = 0;       // on SECTIONS
	int focus_ = 0, top_ = 0; // of a list; on CHANNELS the channel pointed at
	int focus_of_[SCREENS] = {}; // where each list was left
	int pointed_ = -1;      // the line or channel the last tap pointed at, if nothing came since
	int edit_ = 0;          // BRIGHTNESS: the value shown; CODE: the digit shown
	bool down_ = false, used_ = false; // the button, and whether this press already acted
	uint64_t down_at_ = 0, input_at_ = 0;
	// The code as entered so far; kept while the power section stays open.
	char code_[code_digits + 1] = {};
	int code_length_ = 0;
	bool unlocked_ = false;
	uint64_t locked_until_ = 0;
	Held held_ = HELD_RESTART; // what HOLD asks for
	// The server's part of an action: asked for, then run once a frame has said so.
	Task task_ = TASK_NONE;
	int task_argument_ = 0;
	bool task_shown_ = false;
	uint64_t restart_at_ = 0; // TASK_RESTART: when it was asked for
	int notice_ = -1;       // a text shown for a moment
	bool notice_bad_ = false;
	uint64_t notice_until_ = 0;
	// After a slow call: the times above start with the next frame.
	bool retime_ = false;
	int lock_wait_ = 0;     // seconds

	// The screensaver. It covers the screen that was open (the status, unless
	// the menu itself asked to see it), and what ends it does nothing else.
	bool saver_on_ = false, saver_fresh_ = false;
	uint64_t saver_from_ = 0; // when its first frame was shown, us
	int saver_lit_ = 0;       // the brightness it has set
	bool roused_ = true;      // idle_from_ is the next frame's time
	uint64_t idle_from_ = 0;  // its delay counts from here, or from the last input

	// The sections, in sections; the focus and the top of a list, in rows;
	// BRIGHTNESS in per cent and CODE in digits.
	Motion section_motion_, focus_motion_, scroll_motion_, value_motion_;
	bool placed_ = false;   // the list was drawn since it opened: its top moves in a motion
	uint64_t drawn_at_ = 0; // when the last frame was shown, us
	bool moving_ = false;   // it had something in motion
	Screen drawn_ = HOME;   // the screen of the last frame
	bool sliding_ = false, slide_forward_ = true;
	uint64_t slide_at_ = 0; // us
	Canvas from_;           // the last frame of the screen that leaves

	// How far the finger has taken the screen: PULL_BACK to the right, in
	// widths; PULL_PAGE downwards, in heights. Let go, it runs out to 0.
	Pull pull_axis_ = PULL_NONE;
	Motion pull_;
	bool pull_fresh_ = false; // PULL_PAGE: the other screen is drawn anew, not the one in from_
	bool pull_shown_ = false; // a frame showed the pull: from_ holds the screen as it is, unmoved
	// The finger let go and the screen changed: its motion goes on from where
	// the finger left it (carry_), from_ being right already (kept_).
	bool carried_ = false, kept_ = false;
	float carry_ = 0;

	// The finger: where it landed, where it is and how fast it goes (pixels a ms).
	bool finger_ = false, finger_moved_ = false, finger_ignored_ = false;
	Axis finger_axis_ = AXIS_NONE;
	Screen finger_screen_ = HOME;
	int finger_x0_ = 0, finger_y0_ = 0, finger_x_ = 0, finger_y_ = 0;
	uint64_t finger_at_ = 0, finger_seen_ = 0;
	float finger_vx_ = 0, finger_vy_ = 0;
	float drag_from_ = 0;   // the motion when the drag began
	int drag_steps_ = 0;    // CODE: the digits the drag already turned
	// SECTIONS: what the finger landed on, how far that is from the section
	// selected, and whether it was in the middle.
	Screen finger_section_ = HOME;
	int finger_steps_ = 0;
	bool finger_opens_ = false;
};

} // namespace panel

#endif // PANEL_UI_H_
