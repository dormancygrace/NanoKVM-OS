#ifndef PANEL_MAIN_H_
#define PANEL_MAIN_H_

#include <stdint.h>

// The mini-display's screens for the board service: the status and the
// knob's menu (panel_ui.cpp), drawn from the service's state.

// After panel_open(): the saved brightness and language. `held` is asked
// from the display thread before a hold of the button counts: whether the
// button is down and all it did was passed to panel_button().
void panel_start(bool (*held)(void));
// The knob, from the input thread: a turn in detents, the button going
// down or up. `at` is when it happened (CLOCK_MONOTONIC, ms), as the input
// device stamped it and not when it was read: how long the button was held
// decides what a press does.
void panel_knob(int steps, uint64_t at);
void panel_button(bool down, uint64_t at);
// A finger on the panel, in the touch controller's coordinates (172 across,
// 320 along): down while it rests or moves, then up where it last was. `at`
// as for the knob: how long a finger rested tells a tap from a touch.
void panel_touch(bool down, int x, int y, uint64_t at);
// What is passed between panel_batch(true) and panel_batch(false) reaches
// the display together, or not at all if the queue has no room for it.
void panel_batch(bool open);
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
