#pragma once
// The screensaver of the NanoKVM Pro's mini-display: its settings and the file
// that holds them, /etc/nkos/lcd_saver. The board service (soc/ax630c/display)
// shows it and changes the settings from the display's menu, the server
// (server-cpp/src/system/oled.cpp) from the web interface.
//
// A line a setting: "picture clock", "delay 300", "ping 1.1.1.1", and what each picture has of
// its own, "clock.brightness 30". What is missing or makes no sense has its
// default.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace lcd_saver {

constexpr const char *saver_file = "/etc/nkos/lcd_saver";

enum Picture {
	OFF,
	STATUS,      // the usual status, only darker
	CLOCK,
	CLOCK_STARS, // the clock in front of the stars
	LOGO,        // the project's mark, from edge to edge
	STARS,       // a flight through them
	PICTURES
};
constexpr const char *picture_names[PICTURES] = {"off", "status", "clock", "clock-stars", "logo", "stars"};

enum Option {
	DIM,        // whether the backlight goes down; the status always does
	BRIGHTNESS, // to how many per cent, never above the usual brightness
	// What the clock shows with the time. HDMI is the picture that comes in,
	// HDMI_OUT a monitor on the output; INTERNET, whether Saver::ping answers.
	DATE, ADDRESS, VIEWERS, HDMI, HDMI_OUT, USB, KEYBOARD, MOUSE, ATX, SD, ETHERNET, WIFI, BLUETOOTH, INTERNET,
	SHIFT,      // the clock wanders, a pixel at a time
	AMOUNT, SPEED, // 0 to 2, 1 is usual
	COLOUR,     // the stars are tinted, the mark changes its colour at every edge
	OPTIONS
};

struct OptionInfo {
	const char *name;
	int usual;
	bool flag;
	unsigned pictures; // that have it, a bit each
};
constexpr unsigned clocks = 1u << CLOCK | 1u << CLOCK_STARS, skies = 1u << STARS | 1u << CLOCK_STARS, mark = 1u << LOGO;
constexpr OptionInfo options[OPTIONS] = {
	{"dim", 1, true, clocks | skies | mark},
	{"brightness", 30, false, clocks | skies | mark | 1u << STATUS},
	{"date", 1, true, clocks},
	{"address", 1, true, clocks},
	{"viewers", 1, true, clocks},
	{"hdmi", 0, true, clocks},
	{"hdmiOut", 0, true, clocks},
	{"usb", 0, true, clocks},
	{"keyboard", 0, true, clocks},
	{"mouse", 0, true, clocks},
	{"atx", 0, true, clocks},
	{"sd", 0, true, clocks},
	{"ethernet", 0, true, clocks},
	{"wifi", 0, true, clocks},
	{"bluetooth", 0, true, clocks},
	{"internet", 0, true, clocks},
	{"shift", 0, true, clocks},
	{"amount", 1, false, skies},
	{"speed", 1, false, skies | mark},
	{"colour", 1, true, skies | mark},
};
constexpr const char *usual_ping = "1.1.1.1";
constexpr int delays[] = {30, 60, 180, 300, 600, 1800, 3600}; // seconds
constexpr int levels[] = {70, 50, 30, 20, 10, 5};             // per cent

template <int count> constexpr bool among(const int (&choices)[count], long long value)
{
	for (int choice : choices)
		if (choice == value) return true;
	return false;
}

constexpr bool has(int picture, int option) { return options[option].pictures >> picture & 1; }
constexpr bool valid(int option, long long value)
{
	if (option == BRIGHTNESS) return among(levels, value);
	return value >= 0 && value <= (options[option].flag ? 1 : 2);
}

// An IP address or a host name, safe as an argument of ping.
inline bool valid_ping(const std::string &address)
{
	if (address.empty() || address.size() > 253 || address[0] == '-') return false;
	for (const char c : address)
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == ':' || c == '-')) return false;
	return true;
}

inline int picture_of(const char *name)
{
	for (int i = 0; i < PICTURES; ++i)
		if (!strcmp(name, picture_names[i])) return i;
	return -1;
}

inline int option_of(int picture, const char *name)
{
	for (int i = 0; i < OPTIONS; ++i)
		if (has(picture, i) && !strcmp(name, options[i].name)) return i;
	return -1;
}

struct Saver {
	int picture = OFF;
	int delay = 300; // seconds without the knob or a finger until it starts
	std::string ping = usual_ping; // the address asked for INTERNET
	int value[PICTURES][OPTIONS];

	Saver()
	{
		for (auto &own : value)
			for (int i = 0; i < OPTIONS; ++i) own[i] = options[i].usual;
	}
	// Of the picture that is chosen.
	int operator[](Option option) const { return value[picture][option]; }
	int &operator[](Option option) { return value[picture][option]; }
	// The brightness while it shows, in per cent, for a usual one.
	int brightness(int usual) const
	{
		const int low = value[picture][BRIGHTNESS];
		const bool dims = !has(picture, DIM) || value[picture][DIM];
		return dims && low < usual ? low : usual;
	}
};

inline Saver read_saver(const std::string &text)
{
	Saver saver;
	for (size_t at = 0; at < text.size();) {
		size_t end = text.find('\n', at);
		if (end == std::string::npos) end = text.size();
		const std::string line = text.substr(at, end - at);
		at = end + 1;
		const size_t space = line.find(' '), dot = line.find('.');
		if (space == std::string::npos) continue;
		const std::string name = line.substr(0, space), given = line.substr(space + 1);
		char *rest = nullptr;
		const long number = strtol(given.c_str(), &rest, 10);
		const bool numeric = rest != given.c_str() && !*rest;
		if (name == "picture") {
			const int picture = picture_of(given.c_str());
			if (picture >= 0) saver.picture = picture;
		} else if (name == "delay") {
			if (numeric && among(delays, number)) saver.delay = int(number);
		} else if (name == "ping") {
			if (valid_ping(given)) saver.ping = given;
		} else if (numeric && dot < space) {
			const int picture = picture_of(name.substr(0, dot).c_str());
			const int option = picture < 0 ? -1 : option_of(picture, name.c_str() + dot + 1);
			if (option >= 0 && valid(option, number)) saver.value[picture][option] = int(number);
		}
	}
	return saver;
}

inline std::string write_saver(const Saver &saver)
{
	std::string text = std::string("picture ") + picture_names[saver.picture] + "\ndelay " + std::to_string(saver.delay) + "\nping " + saver.ping + "\n";
	for (int picture = 0; picture < PICTURES; ++picture)
		for (int option = 0; option < OPTIONS; ++option)
			if (has(picture, option))
				text += std::string(picture_names[picture]) + "." + options[option].name + " " +
					std::to_string(saver.value[picture][option]) + "\n";
	return text;
}

} // namespace lcd_saver
