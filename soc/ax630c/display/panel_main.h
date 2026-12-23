#ifndef PANEL_MAIN_H_
#define PANEL_MAIN_H_

// The mini-display's screens for the board service: the status and the
// knob's menu (panel_ui.cpp), drawn from the service's state.

// After panel_open(): the saved brightness and language.
void panel_start(void);
// The knob, from the input thread: a turn in detents, the button going
// down or up.
void panel_knob(int steps);
void panel_button(bool down);
// A finger on the panel, in the touch controller's coordinates (172 across,
// 320 along): down while it rests or moves, then up where it last was.
void panel_touch(bool down, int x, int y);
// The input was lost: the knob or the touchscreen was switched off, went
// away or dropped events. What was held is let go without acting.
void panel_cancel(void);
// The display thread: one frame of the status or the menu. Returns in how
// many ms the next one is due.
int panel_frame(void);
// The addresses alone, while a display that is switched off shows a new one.
void panel_addresses(const char *eth, const char *wifi);
// Wait that long, or until the knob is used or panel_wake() is called.
void panel_wait(int ms);
void panel_wake(void);
// The display went to sleep: it wakes on the status.
void panel_asleep(void);

#endif // PANEL_MAIN_H_
