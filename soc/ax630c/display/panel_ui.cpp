#include "panel_ui.h"

#include <stdio.h>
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
// The durations the web interface offers.
constexpr int sleep_choices[] = {0, 15, 30, 60, 180, 300, 600, 1800, 3600};

enum Text {
	T_MENU, T_NETWORK, T_DISPLAY, T_SYSTEM, T_NO_NETWORK, T_NO_ADDRESS, T_NO_SIGNAL, T_FPS, T_NAME, T_QR, T_NO_LINK,
	T_SCAN, T_BRIGHTNESS, T_SLEEP, T_NEVER, T_SECONDS, T_MINUTES, T_DONE, T_VERSION, T_TEMPERATURE, T_UPTIME,
	T_LANGUAGE, T_RESTART, T_RESTART_DEVICE, T_HOLD, T_HOLD_KNOB, T_RESTARTING, T_RELEASE, T_DAYS, T_HOURS,
	T_POWER, T_CHANNEL, T_ON, T_OFF, T_POWER_BUTTON, T_PRESS, T_FORCE_OFF, T_FORCE_OFF_LONG, T_RESET, T_RESET_LONG,
	T_ENTER_CODE, T_CODE_HINT, T_NO_CODE, T_NO_CODE_HINT, T_NO_CODE_WHERE, T_WRONG_CODE, T_WAIT, T_CHECKING,
	T_PRESSING, T_SWITCHING, T_OK, T_FAILED, T_CHANNEL_N, T_SWITCH_TO, T_ON_SCREEN, T_COUNT
};
const char *const texts[LANGUAGES][T_COUNT] = {
	{"Menu", "Network", "Display", "System", "NO NETWORK", "No address", "No HDMI signal", "fps", "Name",
	 "Address as QR code", "no link", "Open it in a browser", "Brightness", "Sleep after", "Never", "s", "min",
	 "Press: done", "Version", "Temperature", "Uptime", "Language", "Restart", "Restart NanoKVM", "hold",
	 "Hold the knob", "Restarting", "Release to cancel", "d", "h",
	 "Power", "KVM channel", "On", "Off", "Power button", "press", "Force off", "Force power off", "Reset",
	 "Computer reset", "Enter the code", "Turn: digit · Press: next", "No code is set",
	 "Set it in the web interface:", "Settings > Device", "Wrong code", "Wait", "Checking", "Pressing", "Switching",
	 "Done", "Failed", "Channel", "Press: switch to", "On the screen now"},
	{"Меню", "Сеть", "Экран", "Система", "НЕТ СЕТИ", "Нет адреса", "Нет сигнала HDMI", "кадр/с", "Имя",
	 "Адрес QR-кодом", "нет связи", "Откройте в браузере", "Яркость", "Гаснет через", "Никогда", "с", "мин",
	 "Нажмите: готово", "Версия", "Температура", "Время работы", "Язык", "Перезагрузка", "Перезагрузить NanoKVM",
	 "держать", "Держите ручку", "Перезагрузка", "Отпустите для отмены", "д", "ч",
	 "Питание", "KVM-канал", "Включён", "Выключен", "Кнопка питания", "нажать", "Выключить силой",
	 "Выключение силой", "Reset", "Сброс компьютера", "Введите код", "Поворот: цифра · Нажатие: дальше",
	 "Код не задан", "Задайте его в веб-интерфейсе:", "Настройки > Устройство", "Неверный код", "Подождите",
	 "Проверяю", "Нажимаю", "Переключаю", "Готово", "Не удалось", "Канал", "Нажмите: переключить на",
	 "Сейчас на экране"},
};
const char *const language_names[LANGUAGES] = {"English", "Русский"};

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

void chip(Canvas &canvas, int &x, int y, const char *label, bool on)
{
	const int width = text_width(panel_font_small, label) + 16;
	if (on) box(canvas, x, y, width, 22, 6, accent);
	else frame(canvas, x, y, width, 22, 6, 1, faint);
	text(canvas, panel_font_small, x + 8, y + 4, label, on ? on_accent : muted);
	x += width + 6;
}

void header(Canvas &canvas, const char *title)
{
	icon(canvas, ICON_BACK, ICON_MEDIUM, 9, 8, muted);
	text(canvas, panel_font_title, 30, 7, title, ink);
}

} // namespace

struct Menu::Row {
	enum Kind { INFO, OPEN, CHOICE, ACTION, DANGER };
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
		duration(settings_.sleep, value, sizeof(value));
		add(Row::OPEN, ICON_MOON, tr(T_SLEEP), value).target = SLEEP;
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
}

// The power section closes: the code is asked for again.
void Menu::lock()
{
	memset(code_, 0, sizeof(code_));
	code_length_ = 0;
	unlocked_ = false;
}

void Menu::cancel() { down_ = used_ = false; }

void Menu::open(Screen screen)
{
	focus_of_[screen_] = focus_;
	screen_ = screen;
	focus_ = top_ = 0;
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
	case CODE: case POWER: lock(); screen_ = SECTIONS; break;
	case CHANNELS: case NETWORK: case DISPLAY: case SYSTEM: screen_ = SECTIONS; break;
	case ADDRESS_QR: screen_ = NETWORK; break;
	case BRIGHTNESS: case SLEEP: screen_ = DISPLAY; break;
	case LANGUAGE: screen_ = SYSTEM; break;
	case HOLD: screen_ = held_ == HELD_RESTART ? SYSTEM : POWER; break;
	}
	focus_ = focus_of_[screen_];
	top_ = 0;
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
		back();
	}
}

void Menu::turn(int steps, uint64_t now)
{
	input_at_ = now;
	if (down_ || !steps || task_ != TASK_NONE) return;
	switch (screen_) {
	case HOME: case ADDRESS_QR: case SCREENS: break;
	case SECTIONS: {
		Screen list[max_sections];
		section_ = wrap(section_ + steps, section_list(list));
		break;
	}
	case BRIGHTNESS:
		edit_ = clamp(edit_ + 5 * steps, 10, 100);
		host_.brightness(edit_, false);
		break;
	case CODE:
		if (status_.computer.code_set && now >= locked_until_) edit_ = wrap(edit_ + steps, 10);
		break;
	case CHANNELS: focus_ = channel_step(focus_, steps); break;
	case HOLD: back(); break;
	default: {
		Row list[max_rows];
		focus_ = clamp(focus_ + steps, 0, rows(screen_, list) - 1);
	}
	}
}

void Menu::button(bool down, uint64_t now)
{
	input_at_ = now;
	if (task_ != TASK_NONE) {
		down_ = false;
		return;
	}
	if (down) {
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

void Menu::draw_home(Canvas &canvas) const
{
	char line[96], buffer[96];
	icon(canvas, ICON_LOGO, ICON_SMALL, 14, 10, accent);
	text(canvas, panel_font_small, 36, 9, fit(panel_font_small, status_.hostname, 150, buffer, sizeof(buffer)), muted);
	int right = 306 - text(canvas, panel_font_small, 306, 9, status_.clock, muted, RIGHT) - 10;
	if (status_.viewers > 0) {
		snprintf(line, sizeof(line), "%d", status_.viewers);
		right -= text(canvas, panel_font_small, right, 9, line, muted, RIGHT) + 3 + panel_icon_sizes[ICON_SMALL];
		icon(canvas, ICON_EYE, ICON_SMALL, right, 9, muted);
	}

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
	if (!status_.hdmi || status_.width <= 0) snprintf(line, sizeof(line), "%s", tr(T_NO_SIGNAL));
	else if (status_.codec && status_.fps > 0)
		snprintf(line, sizeof(line), "%d × %d · %d %s · %s", status_.width, status_.height, status_.fps, tr(T_FPS),
			 status_.codec);
	else snprintf(line, sizeof(line), "%d × %d", status_.width, status_.height);
	text(canvas, panel_font_text, 16, 100, line, soft);

	int x = 16;
	chip(canvas, x, 134, "HDMI", status_.hdmi);
	chip(canvas, x, 134, "USB", status_.usb);
	chip(canvas, x, 134, "ATX", status_.atx);
	if (status_.wifi_module) chip(canvas, x, 134, "Wi-Fi", status_.wifi_link);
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
	text(canvas, panel_font_small, 16, 9, tr(T_MENU), muted);
	snprintf(line, sizeof(line), "%d / %d", section_ + 1, count);
	text(canvas, panel_font_small, 306, 9, line, muted, RIGHT);
	const auto side = [&](int x, int index) {
		const Look &section = look(index);
		box(canvas, x, 44, 82, 82, 14, tile);
		icon(canvas, section.icon, ICON_LARGE, x + 29, 60, muted);
		text(canvas, panel_font_small, x + 41, 94, fit(panel_font_small, tr(section.title), 74, buffer, sizeof(buffer)),
		     muted, CENTRE);
	};
	side(14, section_ - 1);
	side(224, section_ + 1);
	const Look &section = look(section_);
	box(canvas, 108, 31, 104, 108, 14, rgb(0x08140e));
	frame(canvas, 108, 31, 104, 108, 14, 2, accent);
	icon(canvas, section.icon, ICON_HUGE, 144, 52, accent);
	text(canvas, panel_font_title, 160, 98, tr(section.title), white, CENTRE);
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
	text(canvas, panel_font_small, 160, 150, fit(panel_font_small, line, 288, buffer, sizeof(buffer)), muted, CENTRE);
}

void Menu::draw_list(Canvas &canvas)
{
	const Text title = screen_ == POWER ? T_POWER : screen_ == NETWORK ? T_NETWORK : screen_ == DISPLAY ? T_DISPLAY
			   : screen_ == SLEEP ? T_SLEEP : screen_ == LANGUAGE ? T_LANGUAGE : T_SYSTEM;
	header(canvas, tr(title));
	if (screen_ == POWER && status_.computer.power_led >= 0) {
		const bool on = status_.computer.power_led > 0;
		const int width = text(canvas, panel_font_small, 306, 9, tr(on ? T_ON : T_OFF), ink, RIGHT);
		box(canvas, 306 - width - 14, 12, 8, 8, 4, on ? accent : faint);
	}
	Row list[max_rows];
	const int count = rows(screen_, list);
	focus_ = clamp(focus_, 0, count - 1);
	top_ = clamp(top_, focus_ - visible_rows + 1, focus_);
	top_ = clamp(top_, 0, count > visible_rows ? count - visible_rows : 0);
	const int width = count > visible_rows ? 290 : 296;
	char buffer[96];
	for (int i = top_; i < count && i < top_ + visible_rows; ++i) {
		const Row &row = list[i];
		const int y = list_top + (i - top_) * row_step;
		const bool risky = row.kind == Row::DANGER, plain = row.kind == Row::INFO;
		// A line with nothing to press is only outlined.
		const bool selected = i == focus_ && !plain;
		box(canvas, 12, y, width, row_height, 10, selected ? (risky ? danger : accent) : tile);
		if (i == focus_ && plain) frame(canvas, 12, y, width, row_height, 10, 2, faint);
		const Colour main = selected ? (risky ? on_danger : on_accent) : risky ? danger : ink;
		const Colour side = selected ? main : muted;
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
	if (count > visible_rows) {
		const int span = visible_rows * row_step - 4, thumb = span * visible_rows / count;
		box(canvas, 309, list_top, 3, span, 1, track);
		box(canvas, 309, list_top + (span - thumb) * top_ / (count - visible_rows), 3, thumb, 1, muted);
	}
}

void Menu::draw_brightness(Canvas &canvas) const
{
	char line[16];
	header(canvas, tr(T_DISPLAY));
	snprintf(line, sizeof(line), "%d%%", edit_);
	const int width = text(canvas, panel_font_value, 16, 34, line, white);
	text(canvas, panel_font_text, 16 + width + 10, 55, tr(T_BRIGHTNESS), muted);
	box(canvas, 16, 100, 288, 14, 7, track);
	box(canvas, 16, 100, 288 * edit_ / 100, 14, 7, accent);
	text(canvas, panel_font_small, 304, 132, tr(T_DONE), soft, RIGHT);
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
			char digit[2] = {char('0' + edit_), 0};
			frame(canvas, x, y, 52, 64, 10, 2, accent);
			text(canvas, panel_font_value, x + 26, y + 11, digit, white, CENTRE);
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
		if (i == focus_) frame(canvas, x, y, 68, 98, 12, 2, white);
		const Colour colour = current ? on_accent : on ? white : faint;
		snprintf(line, sizeof(line), "%d", i + 1);
		text(canvas, panel_font_value, x + 34, y + 12, line, colour, CENTRE);
		channel_name(i + 1, name, sizeof(name));
		text(canvas, panel_font_small, x + 34, y + 72,
		     fit(panel_font_small, computer.channel_name[i][0] ? name : "", 60, buffer, sizeof(buffer)),
		     current ? on_accent : on ? soft : faint, CENTRE);
	}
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

int Menu::draw(Canvas &canvas, const Status &status, uint64_t now)
{
	status_ = status;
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
	if (!down_ && task_ == TASK_NONE && !retime_) {
		if (screen_ == HOLD && idle > confirm_idle_ms) back();
		if (screen_ != HOME && idle > idle_ms) reset();
	}
	// A section that went away (the server stopped, a setting changed).
	if ((screen_ == POWER || screen_ == CODE || (screen_ == HOLD && held_ != HELD_RESTART)) && !status_.computer.power)
		reset();
	if (screen_ == CHANNELS && status_.computer.channels <= 0) reset();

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
	if (task_ != TASK_NONE && !task_shown_) {
		// Shown now, run with the next frame.
		const Text doing = task_ == TASK_UNLOCK ? T_CHECKING : task_ == TASK_CHANNEL ? T_SWITCHING : T_PRESSING;
		if (task_ != TASK_RESTART) pill(canvas, tr(doing), ink, black);
		task_shown_ = true;
		return 0;
	}
	if (retime_) return 0;
	if (notice_ >= 0) pill(canvas, tr(notice_), notice_bad_ ? danger : accent, notice_bad_ ? on_danger : on_accent);
	if (down_ && !used_) return 33;
	return notice_ >= 0 || now < locked_until_ ? 250 : 1000;
}

} // namespace panel
