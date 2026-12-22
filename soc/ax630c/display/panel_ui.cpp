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

constexpr int back_hold_ms = 700, reboot_hold_ms = 2000, idle_ms = 30000, confirm_idle_ms = 8000;
constexpr int visible_rows = 3, row_height = 38, row_step = 42, list_top = 34;
// The durations the web interface offers.
constexpr int sleep_choices[] = {0, 15, 30, 60, 180, 300, 600, 1800, 3600};

enum Text {
	T_MENU, T_NETWORK, T_DISPLAY, T_SYSTEM, T_NO_NETWORK, T_NO_ADDRESS, T_NO_SIGNAL, T_FPS, T_NAME, T_QR, T_NO_LINK,
	T_SCAN, T_BRIGHTNESS, T_SLEEP, T_NEVER, T_SECONDS, T_MINUTES, T_DONE, T_VERSION, T_TEMPERATURE, T_UPTIME,
	T_LANGUAGE, T_RESTART, T_RESTART_DEVICE, T_HOLD, T_HOLD_KNOB, T_RESTARTING, T_RELEASE, T_DAYS, T_HOURS, T_COUNT
};
const char *const texts[LANGUAGES][T_COUNT] = {
	{"Menu", "Network", "Display", "System", "NO NETWORK", "No address", "No HDMI signal", "fps", "Name",
	 "Address as QR code", "no link", "Open it in a browser", "Brightness", "Sleep after", "Never", "s", "min",
	 "Press: done", "Version", "Temperature", "Uptime", "Language", "Restart", "Restart NanoKVM", "hold", "Hold the knob",
	 "Restarting", "Release to cancel", "d", "h"},
	{"Меню", "Сеть", "Экран", "Система", "НЕТ СЕТИ", "Нет адреса", "Нет сигнала HDMI", "кадр/с", "Имя",
	 "Адрес QR-кодом", "нет связи", "Откройте в браузере", "Яркость", "Гаснет через", "Никогда", "с", "мин",
	 "Нажмите: готово", "Версия", "Температура", "Время работы", "Язык", "Перезагрузка", "Перезагрузить NanoKVM", "держать",
	 "Держите ручку", "Перезагрузка", "Отпустите для отмены", "д", "ч"},
};
const char *const language_names[LANGUAGES] = {"English", "Русский"};

struct Section {
	PanelIcon icon;
	Text title;
};
const Section sections[] = {{ICON_NETWORK, T_NETWORK}, {ICON_SCREEN, T_DISPLAY}, {ICON_SYSTEM, T_SYSTEM}};
constexpr int section_count = sizeof(sections) / sizeof(*sections);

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
	enum Kind { INFO, OPEN, CHOICE, DANGER };
	Kind kind;
	int icon; // a PanelIcon, or -1
	char label[64], value[64];
	Screen target; // OPEN, DANGER
	int choice;    // CHOICE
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
		add(Row::DANGER, ICON_RESET, tr(T_RESTART), tr(T_HOLD)).target = REBOOT;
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

void Menu::reset()
{
	if (screen_ == BRIGHTNESS) host_.brightness(settings_.brightness, false);
	screen_ = HOME;
	section_ = focus_ = top_ = 0;
	memset(focus_of_, 0, sizeof(focus_of_));
	down_ = used_ = false;
}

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
}

void Menu::back()
{
	if (screen_ == BRIGHTNESS) host_.brightness(settings_.brightness, false);
	switch (screen_) {
	case HOME: return;
	case SECTIONS: screen_ = HOME; break;
	case NETWORK: case DISPLAY: case SYSTEM: screen_ = SECTIONS; break;
	case ADDRESS_QR: screen_ = NETWORK; break;
	case BRIGHTNESS: case SLEEP: screen_ = DISPLAY; break;
	case LANGUAGE: case REBOOT: screen_ = SYSTEM; break;
	}
	focus_ = focus_of_[screen_];
	top_ = 0;
}

void Menu::press()
{
	switch (screen_) {
	case HOME: open(SECTIONS); return;
	case SECTIONS: {
		static const Screen targets[section_count] = {NETWORK, DISPLAY, SYSTEM};
		open(targets[section_]);
		return;
	}
	case ADDRESS_QR: back(); return;
	case BRIGHTNESS:
		settings_.brightness = edit_;
		host_.brightness(edit_, true);
		back();
		return;
	default: break;
	}
	Row list[max_rows];
	const int count = rows(screen_, list);
	if (focus_ >= count) return;
	const Row &row = list[focus_];
	if (row.kind == Row::OPEN || row.kind == Row::DANGER) {
		if (row.target == ADDRESS_QR && !status_.eth_ip[0] && !status_.wifi_ip[0]) return;
		open(row.target);
	} else if (row.kind == Row::CHOICE) {
		if (screen_ == SLEEP) host_.sleep(settings_.sleep = row.choice);
		else if (screen_ == LANGUAGE) host_.language(settings_.language = row.choice);
		back();
	}
}

void Menu::turn(int steps, uint64_t now)
{
	input_at_ = now;
	if (down_ || !steps) return;
	switch (screen_) {
	case HOME: case ADDRESS_QR: break;
	case SECTIONS: section_ = wrap(section_ + steps, section_count); break;
	case BRIGHTNESS:
		edit_ = clamp(edit_ + 5 * steps, 10, 100);
		host_.brightness(edit_, false);
		break;
	case REBOOT:
		if (!restarting_) back();
		break;
	default: {
		Row list[max_rows];
		focus_ = clamp(focus_ + steps, 0, rows(screen_, list) - 1);
	}
	}
}

void Menu::button(bool down, uint64_t now)
{
	input_at_ = now;
	if (down) {
		down_ = true;
		used_ = false;
		down_at_ = now;
		return;
	}
	// The press that asks for a restart only counts while it is held.
	if (down_ && !used_ && screen_ != REBOOT) press();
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

void Menu::draw_sections(Canvas &canvas) const
{
	char line[96], value[48];
	text(canvas, panel_font_small, 16, 9, tr(T_MENU), muted);
	snprintf(line, sizeof(line), "%d / %d", section_ + 1, section_count);
	text(canvas, panel_font_small, 306, 9, line, muted, RIGHT);
	const auto side = [&](int x, int index) {
		const Section &section = sections[wrap(index, section_count)];
		box(canvas, x, 44, 82, 82, 14, tile);
		icon(canvas, section.icon, ICON_LARGE, x + 29, 60, muted);
		text(canvas, panel_font_small, x + 41, 94, tr(section.title), muted, CENTRE);
	};
	side(14, section_ - 1);
	side(224, section_ + 1);
	const Section &section = sections[section_];
	box(canvas, 108, 31, 104, 108, 14, rgb(0x08140e));
	frame(canvas, 108, 31, 104, 108, 14, 2, accent);
	icon(canvas, section.icon, ICON_HUGE, 144, 52, accent);
	text(canvas, panel_font_title, 160, 98, tr(section.title), white, CENTRE);
	// What the section holds now.
	char buffer[96];
	if (sections[section_].title == T_NETWORK) {
		const bool eth = status_.eth_link && status_.eth_ip[0];
		snprintf(line, sizeof(line), "%s", eth ? status_.eth_ip : status_.wifi_ip[0] ? status_.wifi_ip : tr(T_NO_ADDRESS));
	} else if (sections[section_].title == T_DISPLAY) {
		duration(settings_.sleep, value, sizeof(value));
		snprintf(line, sizeof(line), "%d%% · %s", settings_.brightness, value);
	} else {
		snprintf(line, sizeof(line), "%s", status_.version);
	}
	text(canvas, panel_font_small, 160, 150, fit(panel_font_small, line, 288, buffer, sizeof(buffer)), muted, CENTRE);
}

void Menu::draw_list(Canvas &canvas)
{
	static const Text titles[] = {T_MENU, T_MENU, T_NETWORK, T_QR, T_DISPLAY, T_BRIGHTNESS, T_SLEEP, T_SYSTEM,
				      T_LANGUAGE, T_RESTART};
	header(canvas, tr(titles[screen_]));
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

void Menu::draw_hold(Canvas &canvas, float part) const
{
	ring(canvas, 72, 86, 46, 8, part, danger, track);
	icon(canvas, ICON_RESET, ICON_HUGE, 56, 70, danger);
	text(canvas, panel_font_title, 138, 48, restarting_ ? tr(T_RESTARTING) : tr(T_HOLD_KNOB), white);
	text(canvas, panel_font_text, 138, 74, tr(T_RESTART_DEVICE), danger);
	if (!restarting_) text(canvas, panel_font_small, 138, 112, tr(T_RELEASE), muted);
}

int Menu::draw(Canvas &canvas, const Status &status, uint64_t now)
{
	status_ = status;
	const uint64_t idle = now - input_at_;
	if (!down_ && !restarting_) {
		if (screen_ == REBOOT && idle > confirm_idle_ms) back();
		if (screen_ != HOME && idle > idle_ms) reset();
	}
	float part = restarting_ ? 1 : 0;
	if (down_ && !used_) {
		const uint64_t held = now - down_at_;
		if (screen_ == REBOOT) {
			part = float(held) / reboot_hold_ms;
			if (held >= reboot_hold_ms) {
				used_ = restarting_ = true;
				part = 1;
			}
		} else if (held >= back_hold_ms && screen_ != HOME) {
			used_ = true;
			back();
		}
	}

	clear(canvas, black);
	switch (screen_) {
	case HOME: draw_home(canvas); break;
	case SECTIONS: draw_sections(canvas); break;
	case BRIGHTNESS: draw_brightness(canvas); break;
	case ADDRESS_QR: draw_qr(canvas); break;
	case REBOOT: draw_hold(canvas, part); break;
	default: draw_list(canvas); break;
	}
	// The restart is asked for once its full ring has been drawn.
	if (restarting_ && !restart_sent_) {
		restart_sent_ = true;
		return 0;
	}
	if (restarting_ && restart_sent_ && !restart_done_) {
		restart_done_ = true;
		host_.reboot();
	}
	return down_ && !used_ ? 33 : 1000;
}

} // namespace panel
