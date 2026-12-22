#include "panel_main.h"

#include "config.h"
#include "oled_panel.h"
#include "panel_ui.h"

#include <mutex>
#include <condition_variable>
#include <chrono>
#include <sys/sysinfo.h>
#include <time.h>

extern "C" {
#include "qr.h"
}

extern kvm_sys_state_t kvm_sys_state;

namespace {

const char brightness_file[] = "/etc/kvm/lcd_brightness";
const char language_file[] = "/etc/kvm/lcd_language";
const char sleep_file[] = "/etc/kvm/oled_sleep";

// The knob's events, from the input thread to the display thread.
struct Event {
	int steps;   // a turn, or 0 for the button
	bool down;
	uint64_t at;
};
std::mutex lock;
std::condition_variable woken;
Event events[32];
int event_count;
bool wake_asked;

panel::Menu *menu;
panel::Canvas canvas;

uint64_t now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return uint64_t(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000;
}

bool read_line(const char *path, char *out, size_t size)
{
	out[0] = 0;
	FILE *fp = fopen(path, "r");
	if (!fp) return false;
	const bool read = fgets(out, size, fp) != nullptr;
	fclose(fp);
	out[strcspn(out, "\r\n")] = 0;
	return read;
}

int read_number(const char *path, int fallback)
{
	char text[16];
	return read_line(path, text, sizeof(text)) && text[0] ? atoi(text) : fallback;
}

// Settings survive a power cut whole or not at all.
void save_number(const char *path, int value)
{
	char temporary[64];
	snprintf(temporary, sizeof(temporary), "%s.tmp", path);
	FILE *fp = fopen(temporary, "w");
	if (!fp) return;
	const bool written = fprintf(fp, "%d\n", value) > 0;
	if (fclose(fp) == 0 && written) rename(temporary, path);
	else unlink(temporary);
}

panel::Settings settings(void)
{
	panel::Settings s = {};
	s.brightness = read_number(brightness_file, panel_brightness_now());
	const int sleep = read_number(sleep_file, 0);
	s.sleep = sleep >= OLED_SLEEP_DELAY_MIN ? sleep : 0;
	s.language = read_number(language_file, panel::ENGLISH);
	return s;
}

void host_brightness(int percent, bool save)
{
	panel_brightness(percent);
	if (save) save_number(brightness_file, percent);
}

void host_sleep(int seconds) { save_number(sleep_file, seconds); }
void host_language(int language) { save_number(language_file, language); }

void host_reboot(void)
{
	sync();
	if (system("reboot") != 0) fprintf(stderr, "panel: reboot failed\n");
}

int host_qr(const char *text, uint8_t *modules)
{
	// Version 3, 29 modules a side, holds an https address with room to spare.
	const int side = 29;
	int error = QR_ERR_NONE;
	QRCode *qr = qrInit(3, QR_EM_8BIT, 1, 4, &error);
	if (!qr) return 0;
	const bool made = qrAddData(qr, (const qr_byte_t *)text, strlen(text)) && qrFinalize(qr);
	if (made)
		for (int row = 0; row < side; ++row)
			for (int column = 0; column < side; ++column)
				modules[row * side + column] = qrIsBlacke(qr, row, column) ? 1 : 0;
	qrDestroy(qr);
	return made ? side : 0;
}

void address(char *out, size_t size, const uint8_t *from)
{
	snprintf(out, size, "%.15s", reinterpret_cast<const char *>(from));
}

void status(panel::Status *s)
{
	*s = panel::Status();
	if (gethostname(s->hostname, sizeof(s->hostname) - 1) != 0) snprintf(s->hostname, sizeof(s->hostname), "NanoKVM");
	s->eth_link = kvm_sys_state.eth_state >= 1;
	s->wifi_module = kvm_sys_state.wifi_state >= 0;
	s->wifi_link = kvm_sys_state.wifi_state == 1;
	if (s->eth_link) address(s->eth_ip, sizeof(s->eth_ip), kvm_sys_state.eth_addr);
	if (s->wifi_link) address(s->wifi_ip, sizeof(s->wifi_ip), kvm_sys_state.wifi_addr);
	read_line("/sys/class/net/eth0/address", s->mac, sizeof(s->mac));
	s->hdmi = kvm_sys_state.hdmi_state == 1;
	s->usb = kvm_sys_state.usb_state == 1;
	s->atx = kvm_sys_state.atx == 1;
	s->viewers = kvm_sys_state.viewers;
	s->width = kvm_sys_state.hdmi_width;
	s->height = kvm_sys_state.hdmi_height;
	s->fps = kvm_sys_state.now_fps;
	s->codec = kvm_sys_state.type == KVM_TYPE_MJPG ? "MJPEG" : kvm_sys_state.type == KVM_TYPE_H264 ? "H.264"
		: kvm_sys_state.type == KVM_TYPE_H265 ? "H.265" : nullptr;
	if (!read_line("/kvmapp/version", s->version, sizeof(s->version))) snprintf(s->version, sizeof(s->version), "--");
	const int millidegrees = read_number("/sys/class/thermal/thermal_zone0/temp", -1);
	s->temperature = millidegrees < 0 ? -1 : millidegrees / 1000;
	struct sysinfo info = {};
	s->uptime_minutes = sysinfo(&info) == 0 ? info.uptime / 60 : 0;
	const time_t now = time(nullptr);
	struct tm local = {};
	localtime_r(&now, &local);
	strftime(s->clock, sizeof(s->clock), "%H:%M", &local);
}

void push(const Event &event)
{
	std::lock_guard<std::mutex> guard(lock);
	if (event_count < int(sizeof(events) / sizeof(*events))) events[event_count++] = event;
	woken.notify_one();
}

} // namespace

void panel_start(void)
{
	static const panel::Host host = {host_brightness, host_sleep, host_language, host_reboot, host_qr};
	const panel::Settings saved = settings();
	if (access(brightness_file, F_OK) == 0) panel_brightness(saved.brightness);
	static panel::Menu the_menu(host, saved);
	menu = &the_menu;
}

void panel_knob(int steps) { push({steps, false, now_ms()}); }
void panel_button(bool down) { push({0, down, now_ms()}); }

int panel_frame(void)
{
	if (!menu) return 1000;
	Event pending[sizeof(events) / sizeof(*events)];
	int count;
	{
		std::lock_guard<std::mutex> guard(lock);
		count = event_count;
		memcpy(pending, events, sizeof(*events) * count);
		event_count = 0;
	}
	menu->settings(settings());
	for (int i = 0; i < count; ++i) {
		if (pending[i].steps) menu->turn(pending[i].steps, pending[i].at);
		else menu->button(pending[i].down, pending[i].at);
	}
	panel::Status s;
	status(&s);
	const int next = menu->draw(canvas, s, now_ms());
	panel_show(canvas.pixels);
	return next;
}

void panel_addresses(const char *eth, const char *wifi)
{
	using namespace panel;
	clear(canvas, 0);
	const bool both = eth[0] && wifi[0];
	const Colour label = rgb(0xa5a2a5), white = 0xffff;
	if (!eth[0] && !wifi[0]) {
		text(canvas, panel_font_title, face_width / 2, 76, "--", white, CENTRE);
	} else if (!both) {
		const char *one = eth[0] ? eth : wifi;
		text(canvas, panel_font_small, face_width / 2, 46, eth[0] ? "ETHERNET" : "WI-FI", label, CENTRE);
		text(canvas, text_width(panel_font_value, one) <= 300 ? panel_font_value : panel_font_title, face_width / 2, 62, one,
		     white, CENTRE);
	} else {
		text(canvas, panel_font_small, face_width / 2, 30, "ETHERNET", label, CENTRE);
		text(canvas, panel_font_title, face_width / 2, 46, eth, white, CENTRE);
		text(canvas, panel_font_small, face_width / 2, 92, "WI-FI", label, CENTRE);
		text(canvas, panel_font_title, face_width / 2, 108, wifi, white, CENTRE);
	}
	panel_show(canvas.pixels);
}

void panel_wait(int ms)
{
	std::unique_lock<std::mutex> guard(lock);
	woken.wait_for(guard, std::chrono::milliseconds(ms), [] { return event_count > 0 || wake_asked; });
	wake_asked = false;
}

void panel_wake(void)
{
	std::lock_guard<std::mutex> guard(lock);
	wake_asked = true;
	woken.notify_one();
}

void panel_asleep(void)
{
	std::lock_guard<std::mutex> guard(lock);
	event_count = 0;
	if (menu) menu->reset();
}
