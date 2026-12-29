#include "panel_ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace panel {

namespace {

// Greys with equal parts in RGB565, where green has one more bit.
constexpr Colour grey(unsigned level) { return Colour(level << 11 | level << 6 | level); }
constexpr Colour black = grey(0), white = grey(31), ink = grey(30), soft = grey(26), muted = grey(20), faint = grey(10),
		 tile = grey(3), track = grey(5),
		 accent = rgb(0x45e9a0), on_accent = rgb(0x04291a), danger = rgb(0xf87171), on_danger = rgb(0x2a0606);

constexpr int back_hold_ms = 700, confirm_hold_ms = 2000, idle_ms = 30000, confirm_idle_ms = 8000, notice_ms = 2000;
// A restart that was asked for and did not come is given up after this long.
constexpr int restart_ms = 60000;
constexpr uint64_t next_frame = UINT64_MAX; // a notice's end before it was shown
constexpr int visible_rows = 3, row_height = 38, row_step = 42, list_top = 34;
// Motion: a screen's slide over another, and the distance between two
// sections.
constexpr int slide_ms = 240, section_step = 105;
// A finger: it may wander this far and rest this long and still tap; a swipe
// is at least this long. The panel has some 10 pixels a millimetre.
constexpr int tap_slop = 16, tap_ms = 600, swipe_length = 28, digit_drag = 24;
// A screen the finger takes along goes on its way when let go this far (of
// the width, of the height), or sooner when it was flicked (pixels a ms).
constexpr float back_pull = 0.22f, page_pull = 0.3f, flick = 0.35f;
// The brightness bar keeps clear of the panel's ends: on the Desk the touch
// controller reported fingers from 17 to 292 of the 320 along, no further.
constexpr int bar_left = 40, bar_width = 240;
// The durations the web interface offers.
constexpr int sleep_choices[] = {0, 15, 30, 60, 180, 300, 600, 1800, 3600};
// The screen that is left goes dark in this time, and the screensaver comes
// up from the dark in the same; the backlight takes both.
constexpr int saver_fade_ms = 450;

enum Text {
	T_MENU, T_NETWORK, T_DISPLAY, T_SYSTEM, T_NO_NETWORK, T_NO_ADDRESS, T_NO_SIGNAL, T_FPS, T_NAME, T_QR, T_NO_LINK,
	T_SCAN, T_BRIGHTNESS, T_SLEEP, T_NEVER, T_SECONDS, T_MINUTES, T_DONE, T_VERSION, T_TEMPERATURE, T_UPTIME,
	T_LANGUAGE, T_RESTART, T_RESTART_DEVICE, T_HOLD, T_HOLD_KNOB, T_RESTARTING, T_RELEASE, T_DAYS, T_HOURS,
	T_POWER, T_CHANNEL, T_ON, T_OFF, T_POWER_BUTTON, T_PRESS, T_FORCE_OFF, T_FORCE_OFF_LONG, T_RESET, T_RESET_LONG,
	T_ENTER_CODE, T_CODE_HINT, T_NO_CODE, T_NO_CODE_HINT, T_NO_CODE_WHERE, T_WRONG_CODE, T_WAIT, T_CHECKING,
	T_PRESSING, T_SWITCHING, T_OK, T_FAILED, T_CHANNEL_N, T_SWITCH_TO, T_ON_SCREEN, T_SAVER,
	T_SAVER_STYLE, T_SAVER_DELAY, T_SAVER_LEVEL, T_SAVER_SHOW, T_SAVER_LATE, T_AS_USUAL, T_SAVER_OFF, T_SAVER_HOME,
	T_SAVER_CLOCK, T_SAVER_CLOCK_STARS, T_SAVER_LOGO, T_SAVER_STARS, T_CAPTURE_PAUSED, T_COUNT
};
const char *const texts[LANGUAGES][T_COUNT] = {
	{"Menu", "Network", "Display", "System", "NO NETWORK", "No address", "No HDMI signal", "fps", "Name",
	 "Address as QR code", "no link", "Open it in a browser", "Brightness", "Sleep after", "Never", "s", "min",
	 "Press: done", "Version", "Temperature", "Uptime", "Language", "Restart", "Restart NanoKVM", "hold",
	 "Hold the knob", "Restarting", "Release to cancel", "d", "h",
	 "Power", "KVM channel", "On", "Off", "Power button", "press", "Force off", "Force power off", "Reset",
	 "Computer reset", "Enter the code", "Turn: digit · Press: next", "No code is set",
	 "Set it in the web interface:", "Settings > Device", "Wrong code", "Wait", "Checking", "Pressing", "Switching",
	 "Done", "Failed", "Channel", "Press: switch to", "On the screen now", "Screensaver", "Picture", "Start after",
	 "Brightness", "Show it now", "Display sleeps first", "As usual", "Off", "Main screen", "Clock",
	 "Clock and stars", "Logo", "Stars", "HDMI capture is paused"},
	{"Меню", "Сеть", "Экран", "Система", "НЕТ СЕТИ", "Нет адреса", "Нет сигнала HDMI", "кадр/с", "Имя",
	 "Адрес QR-кодом", "нет связи", "Откройте в браузере", "Яркость", "Гаснет через", "Никогда", "с", "мин",
	 "Нажмите: готово", "Версия", "Температура", "Время работы", "Язык", "Перезагрузка", "Перезагрузить NanoKVM",
	 "держать", "Держите ручку", "Перезагрузка", "Отпустите для отмены", "д", "ч",
	 "Питание", "KVM-канал", "Включён", "Выключен", "Кнопка питания", "нажать", "Выключить силой",
	 "Выключение силой", "Reset", "Сброс компьютера", "Введите код", "Поворот: цифра · Нажатие: дальше",
	 "Код не задан", "Задайте его в веб-интерфейсе:", "Настройки > Устройство", "Неверный код", "Подождите",
	 "Проверяю", "Нажимаю", "Переключаю", "Готово", "Не удалось", "Канал", "Нажмите: переключить на",
	 "Сейчас на экране", "Заставка", "Картинка", "Включать через", "Яркость", "Показать сейчас", "Экран гаснет раньше",
	 "Как обычно", "Выключена", "Главный экран", "Часы", "Часы и звёзды", "Логотип",
	 "Звёзды", "Захват HDMI приостановлен"},
};
const char *const language_names[LANGUAGES] = {"English", "Русский"};
const char *const weekdays[LANGUAGES][7] = {
	{"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
	{"Воскресенье", "Понедельник", "Вторник", "Среда", "Четверг", "Пятница", "Суббота"},
};
const char *const months[LANGUAGES][12] = {
	{"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November",
	 "December"},
	{"января", "февраля", "марта", "апреля", "мая", "июня", "июля", "августа", "сентября", "октября", "ноября",
	 "декабря"},
};

void pill(Canvas &canvas, const char *label, Colour background, Colour colour)
{
	// Over the right of the header, clear of the screen's title.
	const int width = text_width(panel_font_text, label) + 28, x = face_width - 8 - width;
	box(canvas, x - 4, 0, width + 12, 32, 0, black);
	box(canvas, x, 3, width, 26, 13, background);
	text(canvas, panel_font_text, x + width / 2, 8, label, colour, CENTRE);
}

int wrap(int value, int count) { return ((value % count) + count) % count; }
int clamp(int value, int low, int high) { return value < low ? low : value > high ? high : value; }
float clampf(float value, float low, float high) { return value < low ? low : value > high ? high : value; }

// A damped spring pulls a motion to rest: `omega` is how fast, `damping`
// below 1 lets it swing a little past. Returns whether it still moves.
template <class Motion> bool settle(Motion &motion, float ms, float omega, float damping)
{
	// In steps short enough to stay stable.
	for (float left = ms; left > 0; left -= 4) {
		const float dt = (left < 4 ? left : 4) / 1000;
		motion.v += (-omega * omega * motion.x - 2 * damping * omega * motion.v) * dt;
		motion.x += motion.v * dt;
	}
	if (fabsf(motion.x) < 0.004f && fabsf(motion.v) < 0.05f) motion.x = motion.v = 0;
	return motion.x != 0 || motion.v != 0;
}

// The text, shortened with an ellipsis to fit the width.
const char *fit(const PanelFont &font, const char *text, int width, char *buffer, size_t size)
{
	if (text_width(font, text) <= width) return text;
	size_t length = strlen(text);
	while (length > 0) {
		// Step back one whole UTF-8 character.
		do --length;
		while (length > 0 && (text[length] & 0xc0) == 0x80);
		snprintf(buffer, size, "%.*s…", int(length), text);
		if (text_width(font, buffer) <= width) break;
	}
	return buffer;
}

// What is connected: an icon on a coloured ground, or only its outline.
void chip(Canvas &canvas, int &x, int y, PanelIcon which, bool on)
{
	const int width = 38, height = 30, side = panel_icon_sizes[ICON_LARGE];
	if (on) box(canvas, x, y, width, height, 7, accent);
	else frame(canvas, x, y, width, height, 7, 1, faint);
	icon(canvas, which, ICON_LARGE, x + (width - side) / 2, y + (height - side) / 2, on ? on_accent : muted);
	x += width + 7;
}

void header(Canvas &canvas, const char *title)
{
	icon(canvas, ICON_BACK, ICON_MEDIUM, 9, 8, muted);
	text(canvas, panel_font_title, 30, 7, title, ink);
}

} // namespace

struct Menu::Row {
	enum Kind { INFO, OPEN, CHOICE, SHOW, ACTION, DANGER };
	Kind kind;
	int icon; // a PanelIcon, or -1
	char label[64], value[64];
	Screen target; // OPEN
	int choice;    // CHOICE; ACTION: the Button; DANGER: the Held
	bool current;  // CHOICE
};

Menu::Menu(const Host &host, const Settings &settings) : host_(host), status_() { this->settings(settings); }

void Menu::settings(const Settings &settings)
{
	settings_ = settings;
	settings_.brightness = clamp(settings_.brightness, 10, 100);
	settings_.language = clamp(settings_.language, 0, LANGUAGES - 1);
}

const char *Menu::tr(int id) const { return texts[settings_.language][id]; }

void Menu::duration(int seconds, char *out, size_t size) const
{
	if (seconds <= 0) snprintf(out, size, "%s", tr(T_NEVER));
	else if (seconds < 60) snprintf(out, size, "%d %s", seconds, tr(T_SECONDS));
	else snprintf(out, size, "%d %s", seconds / 60, tr(T_MINUTES));
}

// The lines of a list screen; 0 for a screen that is not a list.
int Menu::rows(Screen screen, Row *out) const
{
	int n = 0;
	const auto add = [&](Row::Kind kind, int icon, const char *label, const char *value) -> Row & {
		Row &row = out[n++];
		row = Row();
		row.kind = kind;
		row.icon = icon;
		snprintf(row.label, sizeof(row.label), "%s", label);
		snprintf(row.value, sizeof(row.value), "%s", value);
		return row;
	};
	char value[64];
	switch (screen) {
	case POWER:
		add(Row::ACTION, ICON_POWER, tr(T_POWER_BUTTON), tr(T_PRESS)).choice = BUTTON_POWER;
		add(Row::DANGER, ICON_POWER, tr(T_FORCE_OFF), tr(T_HOLD)).choice = HELD_POWER_LONG;
		add(Row::DANGER, ICON_RESET, tr(T_RESET), tr(T_HOLD)).choice = HELD_RESET;
		break;
	case NETWORK:
		add(Row::INFO, -1, "Ethernet", status_.eth_ip[0] ? status_.eth_ip : tr(T_NO_LINK));
		if (status_.wifi_module) add(Row::INFO, -1, "Wi-Fi", status_.wifi_ip[0] ? status_.wifi_ip : tr(T_NO_LINK));
		add(Row::OPEN, -1, tr(T_QR), "").target = ADDRESS_QR;
		add(Row::INFO, -1, tr(T_NAME), status_.hostname);
		add(Row::INFO, -1, "MAC", status_.mac);
		break;
	case DISPLAY:
		snprintf(value, sizeof(value), "%d%%", settings_.brightness);
		add(Row::OPEN, ICON_SCREEN, tr(T_BRIGHTNESS), value).target = BRIGHTNESS;
		add(Row::OPEN, ICON_SAVER, tr(T_SAVER), tr(T_SAVER_OFF + settings_.saver.picture)).target = SAVER;
		duration(settings_.sleep, value, sizeof(value));
		add(Row::OPEN, ICON_MOON, tr(T_SLEEP), value).target = SLEEP;
		break;
	case SAVER:
		add(Row::OPEN, -1, tr(T_SAVER_STYLE), tr(T_SAVER_OFF + settings_.saver.picture)).target = SAVER_STYLE;
		if (settings_.saver.picture == lcd_saver::OFF) break;
		duration(settings_.saver.delay, value, sizeof(value));
		add(Row::OPEN, -1, tr(T_SAVER_DELAY), value).target = SAVER_DELAY;
		if (settings_.sleep > 0 && settings_.sleep <= settings_.saver.delay) {
			// It would never show.
			duration(settings_.sleep, value, sizeof(value));
			add(Row::INFO, -1, tr(T_SAVER_LATE), value);
		}
		// Each picture has its own; the rest of its settings are the web
		// interface's.
		if (saver_dims()) snprintf(value, sizeof(value), "%d%%", settings_.saver[lcd_saver::BRIGHTNESS]);
		else snprintf(value, sizeof(value), "%s", tr(T_AS_USUAL));
		add(Row::OPEN, -1, tr(T_SAVER_LEVEL), value).target = SAVER_LEVEL;
		add(Row::SHOW, -1, tr(T_SAVER_SHOW), "");
		break;
	case SAVER_STYLE:
		for (int i = 0; i < lcd_saver::PICTURES; ++i) {
			Row &row = add(Row::CHOICE, -1, tr(T_SAVER_OFF + i), "");
			row.choice = i;
			row.current = i == settings_.saver.picture;
		}
		break;
	case SAVER_DELAY:
		for (const int seconds : lcd_saver::delays) {
			duration(seconds, value, sizeof(value));
			Row &row = add(Row::CHOICE, -1, value, "");
			row.choice = seconds;
			row.current = seconds == settings_.saver.delay;
		}
		break;
	case SAVER_LEVEL:
		if (lcd_saver::has(settings_.saver.picture, lcd_saver::DIM)) {
			Row &row = add(Row::CHOICE, -1, tr(T_AS_USUAL), "");
			row.choice = 0;
			row.current = !saver_dims();
		}
		for (const int percent : lcd_saver::levels) {
			snprintf(value, sizeof(value), "%d%%", percent);
			Row &row = add(Row::CHOICE, -1, value, "");
			row.choice = percent;
			row.current = saver_dims() && percent == settings_.saver[lcd_saver::BRIGHTNESS];
		}
		break;
	case SLEEP:
		for (const int seconds : sleep_choices) {
			duration(seconds, value, sizeof(value));
			Row &row = add(Row::CHOICE, -1, value, "");
			row.choice = seconds;
			row.current = seconds == settings_.sleep;
		}
		break;
	case SYSTEM:
		add(Row::INFO, -1, tr(T_VERSION), status_.version);
		if (status_.temperature >= 0) {
			snprintf(value, sizeof(value), "%d °C", status_.temperature);
			add(Row::INFO, -1, tr(T_TEMPERATURE), value);
		}
		if (status_.uptime_minutes >= 1440)
			snprintf(value, sizeof(value), "%ld %s %ld %s", status_.uptime_minutes / 1440, tr(T_DAYS),
				 status_.uptime_minutes / 60 % 24, tr(T_HOURS));
		else if (status_.uptime_minutes >= 60)
			snprintf(value, sizeof(value), "%ld %s %ld %s", status_.uptime_minutes / 60, tr(T_HOURS),
				 status_.uptime_minutes % 60, tr(T_MINUTES));
		else snprintf(value, sizeof(value), "%ld %s", status_.uptime_minutes, tr(T_MINUTES));
		add(Row::INFO, -1, tr(T_UPTIME), value);
		add(Row::OPEN, ICON_LANGUAGE, tr(T_LANGUAGE), language_names[settings_.language]).target = LANGUAGE;
		add(Row::DANGER, ICON_RESET, tr(T_RESTART), tr(T_HOLD)).choice = HELD_RESTART;
		break;
	case LANGUAGE:
		for (int i = 0; i < LANGUAGES; ++i) {
			Row &row = add(Row::CHOICE, -1, language_names[i], "");
			row.choice = i;
			row.current = i == settings_.language;
		}
		break;
	default: break;
	}
	return n;
}

void Menu::channel_name(int channel, char *out, size_t size) const
{
	const char *name = channel >= 1 && channel <= max_channels ? status_.computer.channel_name[channel - 1] : "";
	if (name[0]) snprintf(out, size, "%s", name);
	else snprintf(out, size, "%s %d", tr(T_CHANNEL_N), channel);
}

// The sections there are on this device, in the menu's order.
int Menu::section_list(Screen *out) const
{
	int n = 0;
	if (status_.computer.power) out[n++] = POWER;
	if (status_.computer.channels > 0) out[n++] = CHANNELS;
	out[n++] = NETWORK;
	out[n++] = DISPLAY;
	out[n++] = SYSTEM;
	return n;
}

// The channel `steps` channels that are turned on away, as far as they go.
int Menu::channel_step(int from, int steps) const
{
	const int direction = steps < 0 ? -1 : 1;
	for (int left = steps * direction; left > 0; --left) {
		int next = from + direction;
		while (next >= 0 && next < status_.computer.channels && !status_.computer.channel_on[next]) next += direction;
		if (next < 0 || next >= status_.computer.channels) break;
		from = next;
	}
	return from;
}

void Menu::reset()
{
	if (screen_ == BRIGHTNESS) host_.brightness(settings_.brightness, false);
	screen_ = HOME;
	section_ = focus_ = top_ = 0;
	memset(focus_of_, 0, sizeof(focus_of_));
	lock();
	down_ = used_ = false;
	// Nothing that was asked for outlives the screen it was asked on.
	task_ = TASK_NONE;
	task_argument_ = 0;
	task_shown_ = retime_ = false;
	lock_wait_ = 0;
	notice_ = -1;
	// A finger still down has nothing more to say.
	finger_ignored_ = finger_ignored_ || finger_;
	finger_ = false;
	still();
}

// What is drawn is where it belongs: nothing moves into a screen that opens.
void Menu::still()
{
	section_motion_ = focus_motion_ = scroll_motion_ = value_motion_ = pull_ = Motion();
	placed_ = false;
	pull_axis_ = PULL_NONE;
	pull_shown_ = false;
	pointed_ = -1;
}

// Another line of the list; the highlight glides to it.
void Menu::focus(int row)
{
	focus_motion_.x -= row - focus_;
	focus_ = row;
}

// The power section closes: the code is asked for again.
void Menu::lock()
{
	memset(code_, 0, sizeof(code_));
	code_length_ = 0;
	unlocked_ = false;
}

void Menu::cancel(bool followed)
{
	down_ = used_ = false;
	pointed_ = -1;
	// A finger still reported is not followed until it lifts. One that is
	// not has no lift to come: the next touch is a fresh one.
	finger_ignored_ = followed && (finger_ignored_ || finger_);
	finger_ = false;
}

void Menu::open(Screen screen)
{
	focus_of_[screen_] = focus_;
	screen_ = screen;
	focus_ = top_ = 0;
	still();
	// Only a press that starts on the confirmation counts there.
	if (screen == HOLD) down_ = used_ = false;
	Row list[max_rows];
	const int count = rows(screen, list);
	// A list of choices opens on the one in use.
	for (int i = 0; i < count; ++i)
		if (list[i].kind == Row::CHOICE && list[i].current) focus_ = i;
	if (screen == BRIGHTNESS) edit_ = settings_.brightness;
	if (screen == CODE) edit_ = code_length_ = 0;
	if (screen == CHANNELS) {
		const int current = status_.computer.channel - 1;
		focus_ = current >= 0 && current < status_.computer.channels ? current : channel_step(-1, 1);
	}
}

// Where back() leads from here.
Menu::Screen Menu::parent() const
{
	switch (screen_) {
	case HOME: case SECTIONS: case SCREENS: return HOME;
	case ADDRESS_QR: return NETWORK;
	case BRIGHTNESS: case SLEEP: case SAVER: return DISPLAY;
	case SAVER_STYLE: case SAVER_DELAY: case SAVER_LEVEL: return SAVER;
	case LANGUAGE: return SYSTEM;
	case HOLD: return held_ == HELD_RESTART ? SYSTEM : POWER;
	default: return SECTIONS;
	}
}

void Menu::back()
{
	if (screen_ == BRIGHTNESS) host_.brightness(settings_.brightness, false);
	switch (screen_) {
	case HOME: case SCREENS: return;
	// The status starts the menu afresh, the next time.
	case SECTIONS: {
		const bool down = down_, used = used_;
		reset();
		down_ = down;
		used_ = used;
		return;
	}
	// Only the confirmation returns to an open power section.
	case CODE: case POWER: lock(); break;
	default: break;
	}
	screen_ = parent();
	focus_ = focus_of_[screen_];
	top_ = 0;
	still();
}

void Menu::start(Task task, int argument)
{
	task_ = task;
	task_argument_ = argument;
	task_shown_ = false;
}

void Menu::notice(int text, bool bad, uint64_t now)
{
	notice_ = text;
	notice_bad_ = bad;
	notice_until_ = now;
}

// The server's part of an action, after the frame that announced it.
void Menu::run(uint64_t now)
{
	const Task task = task_;
	if (task == TASK_RESTART) {
		if (!host_.reboot()) return fail_restart();
		task_argument_ = 1; // asked for; the screen stays
		restart_at_ = now;
		return;
	}
	task_ = TASK_NONE;
	int wait = 0;
	Reply reply = REPLY_FAILED;
	if (task == TASK_UNLOCK) reply = host_.unlock(code_, &wait);
	else if (task == TASK_PRESS) reply = host_.press(Button(task_argument_), code_);
	else if (task == TASK_CHANNEL) reply = host_.channel(task_argument_);
	// The call took its time: what follows is timed from the next frame.
	(void)now;
	retime_ = true;
	if (reply == REPLY_OK) {
		if (task == TASK_UNLOCK) {
			unlocked_ = true;
			screen_ = POWER;
			focus_ = top_ = 0;
			still();
		} else {
			notice(T_OK, false, next_frame);
		}
		return;
	}
	if (reply == REPLY_WRONG_CODE || reply == REPLY_LOCKED) {
		// Also when the code was changed since it opened the section.
		unlocked_ = false;
		memset(code_, 0, sizeof(code_));
		if (screen_ != CODE) screen_ = CODE;
		edit_ = code_length_ = 0;
		still();
		if (reply == REPLY_LOCKED) lock_wait_ = wait > 0 ? wait : 60;
		else notice(T_WRONG_CODE, true, next_frame);
		return;
	}
	notice(T_FAILED, true, next_frame);
}

// The restart did not happen: the menu is usable again, and says so.
void Menu::fail_restart()
{
	task_ = TASK_NONE;
	task_argument_ = 0;
	task_shown_ = false;
	down_ = used_ = false;
	if (screen_ == HOLD) back();
	retime_ = true;
	notice(T_FAILED, true, next_frame);
}

void Menu::press(uint64_t now)
{
	switch (screen_) {
	case HOME: open(SECTIONS); return;
	case SECTIONS: {
		Screen list[max_sections];
		const int count = section_list(list);
		const Screen target = list[clamp(section_, 0, count - 1)];
		open(target == POWER && !unlocked_ ? CODE : target);
		return;
	}
	case ADDRESS_QR: back(); return;
	case BRIGHTNESS:
		settings_.brightness = edit_;
		host_.brightness(edit_, true);
		back();
		return;
	case CODE:
		if (!status_.computer.code_set) return back();
		if (now < locked_until_ || code_length_ >= code_digits) return;
		code_[code_length_++] = char('0' + edit_);
		edit_ = 0;
		value_motion_ = Motion();
		if (code_length_ == code_digits) start(TASK_UNLOCK, 0);
		return;
	case CHANNELS:
		if (focus_ >= 0 && focus_ < status_.computer.channels && status_.computer.channel_on[focus_] &&
		    focus_ + 1 != status_.computer.channel)
			start(TASK_CHANNEL, focus_ + 1);
		return;
	default: break;
	}
	Row list[max_rows];
	const int count = rows(screen_, list);
	if (focus_ >= count) return;
	const Row &row = list[focus_];
	if (row.kind == Row::OPEN) {
		if (row.target == ADDRESS_QR && !status_.eth_ip[0] && !status_.wifi_ip[0]) return;
		open(row.target);
	} else if (row.kind == Row::DANGER) {
		held_ = Held(row.choice);
		open(HOLD);
	} else if (row.kind == Row::ACTION) {
		start(TASK_PRESS, row.choice);
	} else if (row.kind == Row::CHOICE) {
		if (screen_ == SLEEP) host_.sleep(settings_.sleep = row.choice);
		else if (screen_ == LANGUAGE) host_.language(settings_.language = row.choice);
		else {
			lcd_saver::Saver &saver = settings_.saver;
			if (screen_ == SAVER_STYLE) saver.picture = row.choice;
			else if (screen_ == SAVER_DELAY) saver.delay = row.choice;
			else {
				saver[lcd_saver::DIM] = row.choice > 0;
				if (row.choice > 0) saver[lcd_saver::BRIGHTNESS] = row.choice;
			}
			host_.saver(saver);
		}
		back();
	} else if (row.kind == Row::SHOW) {
		start_saver();
	}
}

void Menu::turn(int steps, uint64_t now)
{
	input_at_ = now;
	if (wakes(steps != 0)) return;
	// What a finger or a press has begun is theirs to its end.
	if (down_ || finger_ || !steps || task_ != TASK_NONE) return;
	pointed_ = -1;
	switch (screen_) {
	case HOME: case ADDRESS_QR: case SCREENS: break;
	case SECTIONS: {
		Screen list[max_sections];
		section_ = wrap(section_ + steps, section_list(list));
		// What is drawn stays where it was and follows.
		section_motion_.x = clampf(section_motion_.x - steps, -3, 3);
		break;
	}
	case BRIGHTNESS: {
		const int before = edit_;
		edit_ = clamp(edit_ + 5 * steps, 10, 100);
		value_motion_.x -= edit_ - before;
		host_.brightness(edit_, false);
		break;
	}
	case CODE:
		if (status_.computer.code_set && now >= locked_until_) {
			edit_ = wrap(edit_ + steps, 10);
			value_motion_.x = clampf(value_motion_.x - steps, -2, 2);
		}
		break;
	case CHANNELS: {
		const int before = focus_;
		focus_ = channel_step(focus_, steps);
		// The frame glides within a page of four.
		if (focus_ / 4 == before / 4) focus_motion_.x -= focus_ - before;
		else focus_motion_ = Motion();
		break;
	}
	case HOLD: back(); break;
	default: {
		Row list[max_rows];
		focus(clamp(focus_ + steps, 0, rows(screen_, list) - 1));
	}
	}
}

void Menu::button(bool down, uint64_t now)
{
	input_at_ = now;
	if (wakes(down)) return;
	if (task_ != TASK_NONE) {
		down_ = false;
		return;
	}
	if (down) {
		// Under a finger the knob does nothing, nor does the release.
		if (finger_) return;
		pointed_ = -1;
		down_ = true;
		used_ = false;
		down_at_ = now;
		return;
	}
	if (down_ && !used_) {
		// The two events tell how long it was held, also when no frame was
		// drawn in between. On HOLD only a hold that a frame saw complete acts.
		const uint64_t held = now - down_at_;
		if (screen_ == HOLD) {
		} else if (held >= back_hold_ms && screen_ != HOME) {
			back();
		} else {
			press(now);
		}
	}
	down_ = false;
}

void Menu::set_brightness(int x)
{
	// The bar is the slider, in the steps the knob takes.
	const int value = clamp(((x - bar_left) * 100 / bar_width + 2) / 5 * 5, 10, 100);
	if (value == edit_) return;
	// Under a finger that drags the bar it is where the finger is; after a
	// tap it glides there.
	if (finger_moved_) value_motion_ = Motion();
	else value_motion_.x -= value - edit_;
	edit_ = value;
	host_.brightness(edit_, false);
}

void Menu::touch(bool down, int x, int y, uint64_t now)
{
	input_at_ = now;
	if (wakes(down)) {
		// It is not followed until it lifts.
		finger_ignored_ = down;
		return;
	}
	if (!down) {
		const bool ignored = finger_ignored_ || !finger_ || screen_ != finger_screen_;
		finger_ = finger_ignored_ = false;
		if (ignored) return;
		const int dx = finger_x_ - finger_x0_, dy = finger_y_ - finger_y0_;
		if (finger_moved_) release(dx, dy);
		else if (now - finger_at_ < tap_ms) tap(finger_x0_, finger_y0_, now);
		return;
	}
	if (finger_ignored_) return;
	if (!finger_) {
		// A finger that lands while something else goes on is not followed.
		if (task_ != TASK_NONE || down_) {
			finger_ignored_ = true;
			return;
		}
		finger_ = true;
		finger_moved_ = false;
		finger_axis_ = AXIS_NONE;
		finger_screen_ = screen_;
		finger_x0_ = finger_x_ = x;
		finger_y0_ = finger_y_ = y;
		finger_at_ = finger_seen_ = now;
		finger_vx_ = finger_vy_ = 0;
		if (screen_ == SECTIONS) point_section(x);
		return;
	}
	if (screen_ != finger_screen_ || task_ != TASK_NONE) {
		// The screen changed under it.
		finger_ = false;
		finger_ignored_ = true;
		return;
	}
	if (now > finger_seen_) {
		const float ms = float(now - finger_seen_);
		finger_vx_ = 0.5f * finger_vx_ + 0.5f * (x - finger_x_) / ms;
		finger_vy_ = 0.5f * finger_vy_ + 0.5f * (y - finger_y_) / ms;
		finger_seen_ = now;
	}
	finger_x_ = x;
	finger_y_ = y;
	const int dx = x - finger_x0_, dy = y - finger_y0_;
	if (!finger_moved_ && (abs(dx) > tap_slop || abs(dy) > tap_slop)) {
		finger_moved_ = true;
		pointed_ = -1;
		finger_axis_ = abs(dx) >= abs(dy) ? AXIS_ACROSS : AXIS_ALONG;
		drag_from_ = screen_ == SECTIONS ? section_motion_.x : top_ + scroll_motion_.x;
		drag_steps_ = 0;
		// The screen itself goes with the finger: down or up between the
		// status and the menu, to the right to where it came from.
		const bool paged = finger_axis_ == AXIS_ALONG && (screen_ == HOME || screen_ == SECTIONS);
		const bool backed = finger_axis_ == AXIS_ACROSS && dx > 0 && swipes_back();
		pull_axis_ = paged ? PULL_PAGE : backed ? PULL_BACK : PULL_NONE;
		pull_ = Motion();
		pull_fresh_ = paged;
		pull_shown_ = false;
		if (pull_axis_ != PULL_NONE) sliding_ = false;
	}
	if (finger_moved_) drag(dx, dy, now);
}

// Whether a finger that goes to the right takes the screen back. The
// brightness bar is the finger's own, and so are the channels' later pages.
bool Menu::swipes_back() const
{
	switch (screen_) {
	case HOME: case SECTIONS: case SCREENS: return false;
	case CHANNELS: return focus_ / 4 == 0;
	case BRIGHTNESS: return finger_y0_ < 84 || finger_y0_ >= 130;
	default: return true;
	}
}

// What follows the finger while it moves.
void Menu::drag(int dx, int dy, uint64_t now)
{
	if (pull_axis_ == PULL_BACK) {
		pull_.x = clampf(float(dx) / face_width, 0, 1);
		return;
	}
	if (pull_axis_ == PULL_PAGE) {
		pull_.x = clampf(float(dy) / face_height, -1, 1);
		return;
	}
	switch (screen_) {
	case SECTIONS: {
		if (finger_axis_ != AXIS_ACROSS) return;
		Screen list[max_sections];
		const int count = section_list(list);
		float shift = drag_from_ - float(dx) / section_step;
		// The section under the middle is the one selected.
		const int steps = int(lroundf(shift));
		section_ = wrap(section_ + steps, count);
		shift -= steps;
		drag_from_ -= steps;
		section_motion_.x = shift;
		section_motion_.v = 0;
		return;
	}
	case BRIGHTNESS:
		// The bar goes with a finger that landed on it.
		if (finger_axis_ == AXIS_ACROSS && finger_y0_ >= 84 && finger_y0_ < 130) set_brightness(finger_x_);
		return;
	case CODE: {
		if (finger_axis_ != AXIS_ALONG || !status_.computer.code_set || now < locked_until_) return;
		// Upwards for the next digit, as the wheel would roll.
		const int steps = int(lroundf(float(-dy) / digit_drag)) - drag_steps_;
		if (!steps) return;
		drag_steps_ += steps;
		edit_ = wrap(edit_ + steps, 10);
		value_motion_.x = clampf(value_motion_.x - steps, -2, 2);
		return;
	}
	case HOME: case CHANNELS: case ADDRESS_QR: case HOLD: case SCREENS: return;
	default: break;
	}
	if (finger_axis_ != AXIS_ALONG) return;
	Row list[max_rows];
	const int count = rows(screen_, list);
	if (count <= visible_rows) return;
	// The list goes with the finger; the highlight stays among the lines shown.
	const float scroll = clampf(drag_from_ - float(dy) / row_step, 0, count - visible_rows);
	top_ = int(lroundf(scroll));
	scroll_motion_.x = scroll - top_;
	scroll_motion_.v = 0;
	focus(clamp(focus_, top_, top_ + visible_rows - 1));
}

// The finger lifted after a drag.
void Menu::release(int dx, int dy)
{
	if (pull_axis_ == PULL_BACK) {
		// Far enough or flicked, the screen goes; otherwise it returns.
		const float at = pull_.x;
		const bool shown = pull_shown_;
		if (at < back_pull && !(dx >= swipe_length && finger_vx_ > flick)) return;
		back();
		carried_ = true;
		carry_ = at;
		kept_ = shown;
		return;
	}
	if (pull_axis_ == PULL_PAGE) {
		const int way = dy > 0 ? 1 : -1;
		const float at = pull_.x;
		const bool shown = pull_shown_;
		if (fabsf(at) < page_pull && !(abs(dy) >= swipe_length && finger_vy_ * way > flick)) return;
		if (screen_ == HOME) open(SECTIONS);
		else back();
		// The screen that comes is this far from its place.
		carried_ = true;
		carry_ = at - way;
		kept_ = shown;
		return;
	}
	const bool across = finger_axis_ == AXIS_ACROSS;
	const bool right = across && dx >= swipe_length, left = across && dx <= -swipe_length;
	switch (screen_) {
	case HOME:
		open(SECTIONS);
		return;
	case SECTIONS: {
		if (!across) return;
		Screen list[max_sections];
		const int count = section_list(list);
		// A flick carries on to the next section; the spring takes its speed.
		const float speed = clampf(-finger_vx_ * 1000 / section_step, -12, 12);
		const float shift = section_motion_.x;
		const int more = speed > 2.5f && shift > 0.08f ? 1 : speed < -2.5f && shift < -0.08f ? -1 : 0;
		section_ = wrap(section_ + more, count);
		section_motion_.x = shift - more;
		section_motion_.v = speed;
		return;
	}
	case CHANNELS: {
		// A page of four at a time; from the first page, back.
		const int before = focus_;
		if (left) focus_ = channel_step(focus_, 4);
		else if (right && focus_ / 4 > 0) focus_ = channel_step(focus_, -4);
		else if (right) return back();
		if (focus_ / 4 != before / 4) focus_motion_ = Motion();
		else focus_motion_.x -= focus_ - before;
		return;
	}
	case BRIGHTNESS: case SCREENS: return;
	default:
		if (right) back();
		return;
	}
}

// The section a finger lands on, where it is drawn now: by the time the
// finger lifts another one may be there.
void Menu::point_section(int x)
{
	Screen list[max_sections];
	const int count = section_list(list);
	const int nearest = int(lroundf(section_motion_.x));
	const int from_middle = x - 160 - int(lroundf((nearest - section_motion_.x) * section_step));
	const int beside = from_middle < -52 ? -1 : from_middle >= 52 ? 1 : 0;
	finger_section_ = list[wrap(section_ + nearest + beside, count)];
	finger_steps_ = nearest + beside;
	finger_opens_ = !beside;
}

// A touch that did not move: what is under it is pressed.
void Menu::tap(int x, int y, uint64_t now)
{
	const int pointed = pointed_;
	pointed_ = -1;
	const bool header = screen_ != HOME && screen_ != SECTIONS && screen_ != HOLD;
	if (header && x < 96 && y < 32) return back();
	switch (screen_) {
	case HOME: case CODE: case ADDRESS_QR:
		press(now);
		return;
	case SECTIONS: {
		Screen list[max_sections];
		const int count = section_list(list);
		if (y < 28 || y >= 142) return;
		// The section comes to the middle; the one that was there opens.
		const int target = wrap(section_ + finger_steps_, count);
		if (list[target] != finger_section_) return;
		section_ = target;
		section_motion_.x = clampf(section_motion_.x - finger_steps_, -3, 3);
		if (finger_opens_) press(now);
		return;
	}
	case BRIGHTNESS:
		if (y >= 84 && y < 130) set_brightness(x);
		else press(now);
		return;
	case CHANNELS: {
		const int first = focus_ / 4 * 4, column = (x - 8) / 76, channel = first + column;
		if (x < 8 || column > 3 || y < 32 || y >= 136 || channel >= status_.computer.channels) return;
		if (!status_.computer.channel_on[channel]) return;
		// The first tap points at a channel, the second switches to it.
		focus_motion_.x -= channel - focus_;
		focus_ = channel;
		if (channel == pointed) press(now);
		else pointed_ = channel;
		return;
	}
	// What asks for a hold is confirmed with the knob alone: a release the
	// panel does not report must not become one. A tap leaves.
	case HOLD: return back();
	case SCREENS: return;
	default: break;
	}
	Row list[max_rows];
	const int count = rows(screen_, list);
	const float line = float(y - list_top + 2) / row_step + top_ + scroll_motion_.x;
	const int row = int(floorf(line));
	if (y < 32 || row < 0 || row >= count) return;
	// A line that acts on the computer or the device is pointed at first, by
	// a tap of its own: that it is the one highlighted is not enough.
	const bool guarded = list[row].kind == Row::ACTION || list[row].kind == Row::DANGER;
	focus(row);
	if (row == pointed || !guarded) press(now);
	else pointed_ = row;
}

void Menu::draw_home(Canvas &canvas) const
{
	char line[96], buffer[96];
	icon(canvas, ICON_LOGO, ICON_SMALL, 14, 10, accent);
	// The digits end where the address' begin, a line below.
	int right = 306 - text(canvas, panel_font_value, 306, 0, status_.clock, ink, RIGHT) - 10;
	if (status_.viewers > 0) {
		snprintf(line, sizeof(line), "%d", status_.viewers);
		right -= text(canvas, panel_font_small, right, 9, line, muted, RIGHT) + 3 + panel_icon_sizes[ICON_SMALL];
		icon(canvas, ICON_EYE, ICON_SMALL, right, 9, muted);
		right -= 10;
	}
	text(canvas, panel_font_small, 36, 9, fit(panel_font_small, status_.hostname, right - 36, buffer, sizeof(buffer)), muted);

	const bool eth = status_.eth_link && status_.eth_ip[0], wifi = !eth && status_.wifi_ip[0];
	text(canvas, panel_font_small, 16, 38, eth ? "ETHERNET" : wifi ? "WI-FI" : tr(T_NO_NETWORK), muted);
	if (eth || wifi) {
		const char *address = eth ? status_.eth_ip : status_.wifi_ip;
		// The longest addresses do not fit in the large digits.
		if (text_width(panel_font_value, address) <= 292) text(canvas, panel_font_value, 14, 52, address, white);
		else text(canvas, panel_font_title, 16, 66, address, white);
	} else {
		text(canvas, panel_font_title, 16, 66, tr(T_NO_ADDRESS), soft);
	}
	if (status_.capture_paused) snprintf(line, sizeof(line), "%s", tr(T_CAPTURE_PAUSED));
	else if (!status_.hdmi || status_.width <= 0) snprintf(line, sizeof(line), "%s", tr(T_NO_SIGNAL));
	else if (status_.codec && status_.fps > 0)
		snprintf(line, sizeof(line), "%d × %d · %d %s · %s", status_.width, status_.height, status_.fps, tr(T_FPS),
			 status_.codec);
	else snprintf(line, sizeof(line), "%d × %d", status_.width, status_.height);
	text(canvas, panel_font_text, 16, 100, line, soft);

	int x = 16;
	chip(canvas, x, 130, ICON_HDMI, status_.hdmi);
	chip(canvas, x, 130, ICON_USB, status_.usb);
	chip(canvas, x, 130, ICON_POWER, status_.atx);
	if (status_.wifi_module) chip(canvas, x, 130, ICON_WIFI, status_.wifi_link);
	right = 306 - text(canvas, panel_font_small, 306, 138, tr(T_MENU), muted, RIGHT) - 4 - panel_icon_sizes[ICON_SMALL];
	icon(canvas, ICON_KNOB, ICON_SMALL, right, 138, muted);
}

void Menu::draw_sections(Canvas &canvas)
{
	struct Look {
		Screen screen;
		PanelIcon icon;
		Text title;
	};
	static const Look looks[] = {{POWER, ICON_POWER, T_POWER}, {CHANNELS, ICON_SWITCH, T_CHANNEL},
				     {NETWORK, ICON_NETWORK, T_NETWORK}, {DISPLAY, ICON_SCREEN, T_DISPLAY},
				     {SYSTEM, ICON_SYSTEM, T_SYSTEM}};
	Screen list[max_sections];
	const int count = section_list(list);
	section_ = clamp(section_, 0, count - 1);
	const auto look = [&](int index) -> const Look & {
		const Screen screen = list[wrap(index, count)];
		for (const Look &one : looks)
			if (one.screen == screen) return one;
		return looks[0];
	};
	char line[96], value[48], buffer[96];
	// What is drawn is this far from the section selected; the nearest one
	// is the large tile.
	const float shift = section_motion_.x;
	const int nearest = int(lroundf(shift));
	text(canvas, panel_font_small, 16, 9, tr(T_MENU), muted);
	snprintf(line, sizeof(line), "%d / %d", wrap(section_ + nearest, count) + 1, count);
	text(canvas, panel_font_small, 306, 9, line, muted, RIGHT);
	const auto tile_at = [&](int index) {
		const Look &section = look(section_ + index);
		const float distance = index - shift, away = fabsf(distance);
		if (away >= 2) return;
		// How much of the large tile it is: it grows and lights up on the way to the middle.
		float part = away < 1 ? 1 - away : 0;
		part = part * part * (3 - 2 * part);
		const int w = 82 + int(22 * part + 0.5f), h = 82 + int(26 * part + 0.5f);
		const int cx = 160 + int(lroundf(distance * section_step)), x = cx - w / 2, y = 85 - h / 2;
		const Colour fill = mix(tile, rgb(0x08140e), part);
		box(canvas, x, y, w, h, 14, fill);
		if (part > 0.02f) frame(canvas, x, y, w, h, 14, 2, mix(fill, accent, part));
		const bool large = part > 0.5f;
		const PanelIconSize size = large ? ICON_HUGE : ICON_LARGE;
		icon(canvas, section.icon, size, cx - panel_icon_sizes[size] / 2, y + 16 + int(5 * part + 0.5f),
		     mix(muted, accent, part));
		const PanelFont &font = large ? panel_font_title : panel_font_small;
		text(canvas, font, cx, y + 50 + int(17 * part + 0.5f), fit(font, tr(section.title), w - 8, buffer, sizeof(buffer)),
		     mix(muted, white, part), CENTRE);
	};
	// The nearest last, over its neighbours.
	static const int order[] = {-2, 2, -1, 1, 0};
	for (const int index : order) tile_at(nearest + index);
	const Look &section = look(section_ + nearest);
	// What the section holds now.
	const Computer &computer = status_.computer;
	line[0] = 0;
	switch (section.screen) {
	case POWER:
		if (computer.power_led >= 0) snprintf(line, sizeof(line), "%s", tr(computer.power_led ? T_ON : T_OFF));
		break;
	case CHANNELS:
		if (computer.channel > 0) {
			channel_name(computer.channel, value, sizeof(value));
			snprintf(line, sizeof(line), "%d · %s", computer.channel, value);
		}
		break;
	case NETWORK: {
		const bool eth = status_.eth_link && status_.eth_ip[0];
		snprintf(line, sizeof(line), "%s", eth ? status_.eth_ip : status_.wifi_ip[0] ? status_.wifi_ip : tr(T_NO_ADDRESS));
		break;
	}
	case DISPLAY:
		duration(settings_.sleep, value, sizeof(value));
		snprintf(line, sizeof(line), "%d%% · %s", settings_.brightness, value);
		break;
	default: snprintf(line, sizeof(line), "%s", status_.version); break;
	}
	// It gives way while the sections move.
	const float settled = clampf(1 - 2.5f * fabsf(shift - nearest), 0, 1);
	text(canvas, panel_font_small, 160, 150, fit(panel_font_small, line, 288, buffer, sizeof(buffer)),
	     mix(black, muted, settled), CENTRE);
}

void Menu::draw_list(Canvas &canvas)
{
	const Text title = screen_ == POWER ? T_POWER : screen_ == NETWORK ? T_NETWORK : screen_ == DISPLAY ? T_DISPLAY
			   : screen_ == SLEEP ? T_SLEEP : screen_ == SAVER ? T_SAVER : screen_ == SAVER_STYLE ? T_SAVER_STYLE
			   : screen_ == SAVER_DELAY ? T_SAVER_DELAY : screen_ == SAVER_LEVEL ? T_SAVER_LEVEL
			   : screen_ == LANGUAGE ? T_LANGUAGE : T_SYSTEM;
	header(canvas, tr(title));
	if (screen_ == POWER && status_.computer.power_led >= 0) {
		const bool on = status_.computer.power_led > 0;
		const int width = text(canvas, panel_font_small, 306, 9, tr(on ? T_ON : T_OFF), ink, RIGHT);
		box(canvas, 306 - width - 14, 12, 8, 8, 4, on ? accent : faint);
	}
	Row list[max_rows];
	const int count = rows(screen_, list);
	focus_ = clamp(focus_, 0, count - 1);
	const int before = top_;
	top_ = clamp(top_, focus_ - visible_rows + 1, focus_);
	top_ = clamp(top_, 0, count > visible_rows ? count - visible_rows : 0);
	// The lines stay where they were drawn and follow.
	if (placed_) scroll_motion_.x -= top_ - before;
	placed_ = true;
	const float scroll = top_ + scroll_motion_.x, lit = focus_ + focus_motion_.x;
	const int width = count > visible_rows ? 290 : 296;
	const auto row_y = [&](float row) { return list_top + int(lroundf((row - scroll) * row_step)); };
	const auto shown = [&](int y) { return y > 32 - row_height && y < face_height; };
	char buffer[96];
	clip(canvas, 0, 32, face_width, face_height - 32);
	for (int i = 0; i < count; ++i)
		if (shown(row_y(i))) box(canvas, 12, row_y(i), width, row_height, 10, tile);
	if (count > 0) {
		// The highlight glides from line to line and takes each one's colour:
		// a line with nothing to press is only a little lighter.
		const auto colour = [&](int i) {
			const Row &row = list[clamp(i, 0, count - 1)];
			return row.kind == Row::INFO ? grey(8) : row.kind == Row::DANGER ? danger : accent;
		};
		const int under = int(floorf(lit));
		box(canvas, 12, row_y(lit), width, row_height, 10, mix(colour(under), colour(under + 1), lit - under));
	}
	for (int i = 0; i < count; ++i) {
		const Row &row = list[i];
		const int y = row_y(i);
		if (!shown(y)) continue;
		const bool risky = row.kind == Row::DANGER, plain = row.kind == Row::INFO;
		// How much of the highlight is on this line.
		const float near = clampf(1 - fabsf(i - lit), 0, 1);
		const Colour over = plain ? ink : risky ? on_danger : on_accent;
		const Colour main = mix(risky ? danger : ink, over, near);
		const Colour side = mix(muted, plain ? soft : over, near);
		int x = 24;
		if (row.icon >= 0) {
			icon(canvas, PanelIcon(row.icon), ICON_MEDIUM, x, y + 10, main);
			x += 28;
		}
		int right = 12 + width - 12;
		if (row.kind == Row::CHOICE) {
			if (row.current) icon(canvas, ICON_CHECK, ICON_MEDIUM, right - 18, y + 10, main);
			right -= 26;
		} else if (row.kind == Row::INFO) {
			// The value is what the line is for; its name gives way.
			const int most = right - x - 60;
			right -= text(canvas, panel_font_text, right, y + 10,
				      fit(panel_font_text, row.value, most, buffer, sizeof(buffer)), main, RIGHT) + 10;
			text(canvas, panel_font_text, x, y + 10, fit(panel_font_text, row.label, right - x, buffer, sizeof(buffer)),
			     side);
			continue;
		} else if (row.value[0]) {
			right -= text(canvas, panel_font_small, right, y + 12, row.value, side, RIGHT) + 10;
		}
		text(canvas, panel_font_title, x, y + 9, fit(panel_font_title, row.label, right - x, buffer, sizeof(buffer)), main);
	}
	unclip(canvas);
	if (count > visible_rows) {
		const int span = visible_rows * row_step - 4, thumb = span * visible_rows / count;
		const float part = clampf(scroll / (count - visible_rows), 0, 1);
		box(canvas, 309, list_top, 3, span, 1, track);
		box(canvas, 309, list_top + int((span - thumb) * part + 0.5f), 3, thumb, 1, muted);
	}
}

void Menu::draw_brightness(Canvas &canvas) const
{
	char line[16];
	header(canvas, tr(T_DISPLAY));
	snprintf(line, sizeof(line), "%d%%", edit_);
	const int width = text(canvas, panel_font_value, bar_left, 34, line, white);
	text(canvas, panel_font_text, bar_left + width + 10, 55, tr(T_BRIGHTNESS), muted);
	box(canvas, bar_left, 100, bar_width, 14, 7, track);
	box(canvas, bar_left, 100, clamp(int(bar_width * (edit_ + value_motion_.x) / 100 + 0.5f), 14, bar_width), 14, 7, accent);
	text(canvas, panel_font_small, bar_left + bar_width, 132, tr(T_DONE), soft, RIGHT);
}

void Menu::draw_qr(Canvas &canvas) const
{
	header(canvas, tr(T_QR));
	const char *address = status_.eth_link && status_.eth_ip[0] ? status_.eth_ip : status_.wifi_ip[0] ? status_.wifi_ip
												     : status_.eth_ip;
	char url[40];
	snprintf(url, sizeof(url), "https://%s", address);
	uint8_t modules[qr_side_max * qr_side_max];
	const int side = host_.qr(url, modules);
	if (side > 0) {
		// Four panel pixels a module, with a light margin of two modules.
		const int scale = side <= 29 ? 4 : 3, size = (side + 4) * scale, x = 16, y = 32 + (136 - size) / 2;
		box(canvas, x, y, size, size, 4, white);
		for (int row = 0; row < side; ++row)
			for (int column = 0; column < side; ++column)
				if (modules[row * side + column])
					box(canvas, x + (column + 2) * scale, y + (row + 2) * scale, scale, scale, 0, black);
	}
	text(canvas, panel_font_small, 164, 70, "https://", muted);
	text(canvas, panel_font_title, 164, 86, address, white);
	text(canvas, panel_font_small, 164, 116, tr(T_SCAN), muted);
}

void Menu::draw_code(Canvas &canvas, uint64_t now) const
{
	header(canvas, tr(T_POWER));
	if (!status_.computer.code_set) {
		text(canvas, panel_font_title, 16, 56, tr(T_NO_CODE), ink);
		text(canvas, panel_font_text, 16, 86, tr(T_NO_CODE_HINT), muted);
		text(canvas, panel_font_text, 16, 106, tr(T_NO_CODE_WHERE), soft);
		return;
	}
	const bool locked = now < locked_until_;
	text(canvas, panel_font_small, 16, 38, tr(T_ENTER_CODE), muted);
	for (int i = 0; i < code_digits; ++i) {
		const int x = 16 + 62 * i, y = 58;
		box(canvas, x, y, 52, 64, 10, tile);
		if (i < code_length_) {
			box(canvas, x + 20, y + 26, 12, 12, 6, ink);
		} else if (i == code_length_ && !locked) {
			// The digits roll past like a counter's wheel.
			const float turned = value_motion_.x;
			clip(canvas, x, y + 3, 52, 58);
			for (int next = int(floorf(turned)) - 1; next <= int(floorf(turned)) + 2; ++next) {
				const float away = next - turned;
				if (fabsf(away) >= 1.2f) continue;
				char digit[2] = {char('0' + wrap(edit_ + next, 10)), 0};
				text(canvas, panel_font_value, x + 26, y + 11 + int(lroundf(away * 46)), digit,
				     mix(white, tile, clampf(fabsf(away), 0, 1)), CENTRE);
			}
			unclip(canvas);
			frame(canvas, x, y, 52, 64, 10, 2, accent);
		}
	}
	if (locked) {
		char line[64];
		snprintf(line, sizeof(line), "%s %d %s", tr(T_WAIT), int((locked_until_ - now + 999) / 1000), tr(T_SECONDS));
		text(canvas, panel_font_small, 16, 136, line, danger);
	} else {
		text(canvas, panel_font_small, 16, 136, tr(T_CODE_HINT), muted);
	}
}

void Menu::draw_channels(Canvas &canvas) const
{
	const Computer &computer = status_.computer;
	char line[96], name[48], buffer[64];
	header(canvas, tr(T_CHANNEL));
	const int first = focus_ / 4 * 4;
	if (computer.channels > 4) {
		snprintf(line, sizeof(line), "%d–%d / %d", first + 1, first + 4 < computer.channels ? first + 4 : computer.channels,
			 computer.channels);
		text(canvas, panel_font_small, 306, 9, line, muted, RIGHT);
	}
	for (int i = first; i < first + 4 && i < computer.channels; ++i) {
		const int x = 12 + 76 * (i - first), y = 34;
		const bool current = i + 1 == computer.channel, on = computer.channel_on[i];
		if (current) box(canvas, x, y, 68, 98, 12, accent);
		else if (on) box(canvas, x, y, 68, 98, 12, tile);
		else frame(canvas, x, y, 68, 98, 12, 1, faint);
		const Colour colour = current ? on_accent : on ? white : faint;
		snprintf(line, sizeof(line), "%d", i + 1);
		text(canvas, panel_font_value, x + 34, y + 12, line, colour, CENTRE);
		channel_name(i + 1, name, sizeof(name));
		text(canvas, panel_font_small, x + 34, y + 72,
		     fit(panel_font_small, computer.channel_name[i][0] ? name : "", 60, buffer, sizeof(buffer)),
		     current ? on_accent : on ? soft : faint, CENTRE);
	}
	if (focus_ >= first && focus_ < first + 4)
		frame(canvas, 12 + int(lroundf(76 * (focus_ - first + focus_motion_.x))), 34, 68, 98, 12, 2, white);
	if (focus_ + 1 == computer.channel) snprintf(line, sizeof(line), "%s", tr(T_ON_SCREEN));
	else snprintf(line, sizeof(line), "%s %d", tr(T_SWITCH_TO), focus_ + 1);
	text(canvas, panel_font_small, 160, 144, line, soft, CENTRE);
}

void Menu::draw_hold(Canvas &canvas, float part) const
{
	const bool restarting = task_ == TASK_RESTART;
	const Text what = held_ == HELD_RESTART ? T_RESTART_DEVICE : held_ == HELD_POWER_LONG ? T_FORCE_OFF_LONG : T_RESET_LONG;
	char buffer[96];
	ring(canvas, 72, 86, 46, 8, part, danger, track);
	icon(canvas, held_ == HELD_POWER_LONG ? ICON_POWER : ICON_RESET, ICON_HUGE, 56, 70, danger);
	text(canvas, panel_font_title, 138, 48, restarting ? tr(T_RESTARTING) : tr(T_HOLD_KNOB), white);
	text(canvas, panel_font_text, 138, 74, fit(panel_font_text, tr(what), 172, buffer, sizeof(buffer)), danger);
	if (!restarting) text(canvas, panel_font_small, 138, 112, tr(T_RELEASE), muted);
}

// Whether the chosen picture turns the backlight down.
bool Menu::saver_dims() const { return !lcd_saver::has(settings_.saver.picture, lcd_saver::DIM) || settings_.saver[lcd_saver::DIM]; }

void Menu::start_saver()
{
	saver_on_ = saver_fresh_ = true;
	saver_lit_ = settings_.brightness;
}

// The screen it covered is back at once, in its own light.
void Menu::wake()
{
	if (!saver_on_) return;
	saver_on_ = false;
	if (saver_lit_ != settings_.brightness) host_.brightness(settings_.brightness, false);
	still();
	sliding_ = carried_ = kept_ = false;
	drawn_ = screen_;
}

// Whether the input only concerns a screensaver: what uses the knob or the
// panel ends it.
bool Menu::wakes(bool used)
{
	if (!saver_on_) return false;
	if (used) wake();
	return true;
}

void Menu::rouse()
{
	wake();
	roused_ = true;
}

int Menu::saver_frame(Canvas &canvas, uint64_t shown)
{
	if (saver_fresh_) {
		saver_fresh_ = false;
		saver_from_ = shown;
		memcpy(from_.pixels, canvas.pixels, sizeof(from_.pixels));
	}
	const uint64_t ms = (shown - saver_from_) / 1000;
	const float part = clampf(float(ms) / (2 * saver_fade_ms), 0, 1);
	int next = 1000;
	// The status that only gets darker stays where it is.
	if (part < 0.5f && !(settings_.saver.picture == lcd_saver::STATUS && drawn_ == HOME)) {
		memcpy(canvas.pixels, from_.pixels, sizeof(canvas.pixels));
		dim(canvas, 2 * part);
	} else {
		clear(canvas, black);
		if (settings_.saver.picture == lcd_saver::STATUS) {
			draw_home(canvas);
		} else {
			char date[64];
			snprintf(date, sizeof(date), "%s, %d %s", weekdays[settings_.language][clamp(status_.weekday, 0, 6)],
				 status_.day, months[settings_.language][clamp(status_.month, 0, 11)]);
			const char *address = status_.eth_link && status_.eth_ip[0] ? status_.eth_ip : status_.wifi_ip;
			next = draw_saver(canvas, settings_.saver,
					  {status_.clock, date, address, status_.viewers, status_.hdmi, status_.hdmi_out, status_.usb,
					   status_.keyboard, status_.mouse, status_.atx, status_.sd, status_.eth_link,
					   status_.wifi_module, status_.wifi_link, status_.bluetooth, status_.internet}, ms);
		}
		if (part < 1 && !(settings_.saver.picture == lcd_saver::STATUS && drawn_ == HOME)) dim(canvas, 2 - 2 * part);
	}
	const int low = settings_.saver.brightness(settings_.brightness);
	const int lit = settings_.brightness + int(lroundf((low - settings_.brightness) * part));
	if (lit != saver_lit_) host_.brightness(saver_lit_ = lit, false);
	return part < 1 ? frame_ms : next;
}

// The screen back() leads to, as it will look, with nothing changed here.
void Menu::draw_parent(Canvas &canvas)
{
	const Screen screen = screen_;
	const int focus = focus_, top = top_;
	const bool placed = placed_;
	const Motion section = section_motion_, lit = focus_motion_, scroll = scroll_motion_;
	screen_ = parent();
	focus_ = focus_of_[screen_];
	top_ = 0;
	placed_ = false;
	section_motion_ = focus_motion_ = scroll_motion_ = Motion();
	clear(canvas, black);
	if (screen_ == SECTIONS) draw_sections(canvas);
	else draw_list(canvas);
	screen_ = screen;
	focus_ = focus;
	top_ = top;
	placed_ = placed;
	section_motion_ = section;
	focus_motion_ = lit;
	scroll_motion_ = scroll;
}

int Menu::draw(Canvas &canvas, const Status &status, uint64_t now, uint64_t shown)
{
	status_ = status;
	// The time the motions get, from one picture on the panel to the next; a
	// frame that comes late (after a sleep, or a slow call) does not move them
	// far. What starts to move now stood still until now, however long ago the
	// last frame was.
	const bool stale = !drawn_at_ || shown > drawn_at_ + 1500000;
	const float most = moving_ ? 100 : frame_ms;
	const float elapsed = drawn_at_ && shown > drawn_at_ ? fminf(float(shown - drawn_at_) / 1000, most) : 0;
	drawn_at_ = shown;
	// What the last frame announced.
	if (task_ != TASK_NONE && task_shown_ && !(task_ == TASK_RESTART && task_argument_)) {
		run(now);
	} else if (retime_) {
		retime_ = false;
		input_at_ = now;
		if (notice_ >= 0 && notice_until_ == next_frame) notice_until_ = now + notice_ms;
		if (lock_wait_) locked_until_ = now + uint64_t(lock_wait_) * 1000;
		lock_wait_ = 0;
	}
	if (notice_ >= 0 && notice_until_ != next_frame && now >= notice_until_) notice_ = -1;
	if (task_ == TASK_RESTART && task_argument_ && now - restart_at_ > restart_ms) fail_restart();

	const uint64_t idle = now - input_at_;
	if (!down_ && !finger_ && task_ == TASK_NONE && !retime_) {
		if (screen_ == HOLD && idle > confirm_idle_ms) back();
		if (screen_ != HOME && idle > idle_ms) reset();
	}
	// A section that went away (the server stopped, a setting changed).
	if ((screen_ == POWER || screen_ == CODE || (screen_ == HOLD && held_ != HELD_RESTART)) && !status_.computer.power)
		reset();
	if (screen_ == CHANNELS && status_.computer.channels <= 0) reset();

	if (roused_) {
		roused_ = false;
		idle_from_ = now;
	}
	const uint64_t rest = idle_from_ > input_at_ ? idle_from_ : input_at_;
	if (!saver_on_ && settings_.saver.picture != lcd_saver::OFF && !down_ && !finger_ && task_ == TASK_NONE && !retime_ && notice_ < 0 &&
	    now >= rest + uint64_t(settings_.saver.delay) * 1000) {
		reset();
		start_saver();
	}
	// Switched off elsewhere.
	if (settings_.saver.picture == lcd_saver::OFF) wake();
	if (saver_on_) {
		moving_ = false;
		return saver_frame(canvas, shown);
	}

	float part = task_ == TASK_RESTART ? 1 : 0;
	if (down_ && !used_) {
		// A hold that looks complete may have ended already, its release not
		// here yet: it counts once the knob says nothing is on its way.
		const uint64_t held = now - down_at_;
		if (screen_ == HOLD) {
			part = float(held) / confirm_hold_ms;
			if (part > 1) part = 1;
			if (held >= confirm_hold_ms && host_.knob_held()) {
				used_ = true;
				if (held_ == HELD_RESTART) {
					start(TASK_RESTART, 0);
				} else {
					back();
					start(TASK_PRESS, held_ == HELD_POWER_LONG ? BUTTON_POWER_LONG : BUTTON_RESET);
				}
			}
		} else if (held >= back_hold_ms && screen_ != HOME && host_.knob_held()) {
			used_ = true;
			back();
		}
	}

	if (screen_ != drawn_) {
		// The canvas still holds the screen that leaves. Deeper screens come
		// in from the right, and leave to it.
		static const uint8_t depth[SCREENS] = {0, 1, 2, 2, 2, 2, 3, 2, 3, 3, 3, 4, 4, 4, 2, 3, 4};
		// The menu comes down over the status and leaves upwards, or the
		// way the finger took it.
		const bool paged = (screen_ == SECTIONS && drawn_ == HOME) || (screen_ == HOME && drawn_ == SECTIONS);
		sliding_ = !stale && !paged;
		if (!stale && !kept_) memcpy(from_.pixels, canvas.pixels, sizeof(from_.pixels));
		if (sliding_) {
			slide_forward_ = depth[screen_] >= depth[drawn_];
			// Carried on from the finger: the time at which the slide is that far.
			const float done = carried_ && !slide_forward_ ? 1 - cbrtf(1 - clampf(carry_, 0, 1)) : 0;
			slide_at_ = shown - uint64_t((done * slide_ms + frame_ms) * 1000);
		} else if (!stale) {
			pull_axis_ = PULL_PAGE;
			pull_ = Motion();
			pull_.x = carried_ ? carry_ : screen_ == SECTIONS ? -1 : 1;
			pull_fresh_ = false;
		}
		carried_ = kept_ = false;
		drawn_ = screen_;
	}
	// A motion the finger holds does not settle.
	const bool held = finger_ && finger_moved_;
	bool moving = false;
	if (!held) moving |= settle(section_motion_, elapsed, 20, 0.8f);
	if (!held) moving |= settle(scroll_motion_, elapsed, 26, 1);
	moving |= settle(focus_motion_, elapsed, 30, 0.9f);
	moving |= settle(value_motion_, elapsed, 28, 1);
	if (pull_axis_ != PULL_NONE && !held) {
		moving |= settle(pull_, elapsed, 20, 1);
		if (pull_.x == 0 && pull_.v == 0) pull_axis_ = PULL_NONE;
	}

	clear(canvas, black);
	switch (screen_) {
	case HOME: draw_home(canvas); break;
	case SECTIONS: draw_sections(canvas); break;
	case CODE: draw_code(canvas, now); break;
	case CHANNELS: draw_channels(canvas); break;
	case BRIGHTNESS: draw_brightness(canvas); break;
	case ADDRESS_QR: draw_qr(canvas); break;
	case HOLD: draw_hold(canvas, part); break;
	default: draw_list(canvas); break;
	}
	if (pull_axis_ == PULL_BACK && pull_.x > 0) {
		// The screen as it is, to the right over the one it came from.
		memcpy(from_.pixels, canvas.pixels, sizeof(from_.pixels));
		pull_shown_ = true;
		draw_parent(canvas);
		slide(canvas, from_, pull_.x, false);
	} else if (pull_axis_ == PULL_PAGE && pull_.x != 0) {
		const int offset = int(lroundf(pull_.x * face_height));
		if (pull_fresh_) {
			// Under the finger: the other of the two as it would open now.
			memcpy(from_.pixels, canvas.pixels, sizeof(from_.pixels));
			pull_shown_ = true;
			clear(canvas, black);
			if (screen_ == HOME) draw_sections(canvas);
			else draw_home(canvas);
			page(canvas, from_, offset, false);
		} else {
			page(canvas, from_, offset, true);
		}
	}
	if (sliding_) {
		// Fast at first, then easing in.
		const float left = 1 - float(shown - slide_at_) / (slide_ms * 1000);
		if (left <= 0) sliding_ = false;
		else slide(canvas, from_, 1 - left * left * left, slide_forward_);
	}
	if (task_ != TASK_NONE && !task_shown_) {
		// Shown now, run with the next frame.
		const Text doing = task_ == TASK_UNLOCK ? T_CHECKING : task_ == TASK_CHANNEL ? T_SWITCHING : T_PRESSING;
		if (task_ != TASK_RESTART) pill(canvas, tr(doing), ink, black);
		task_shown_ = true;
		moving_ = false;
		return 0;
	}
	moving_ = !retime_ && (sliding_ || moving);
	if (retime_) return 0;
	if (notice_ >= 0) pill(canvas, tr(notice_), notice_bad_ ? danger : accent, notice_bad_ ? on_danger : on_accent);
	if (moving_ || (screen_ == HOLD && down_ && !used_)) return frame_ms;
	if (down_ && !used_) return 33;
	return notice_ >= 0 || now < locked_until_ ? 250 : 1000;
}

} // namespace panel
