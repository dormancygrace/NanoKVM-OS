#include "panel_main.h"

#include "config.h"
#include "oled_panel.h"
#include "panel_ui.h"

#include <mutex>
#include <condition_variable>
#include <chrono>
#include <string>
#include <thread>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>

extern "C" {
#include "qr.h"
}

extern kvm_sys_state_t kvm_sys_state;

namespace {

const char brightness_file[] = "/etc/nkos/lcd_brightness";
const char language_file[] = "/etc/nkos/lcd_language";
const char sleep_file[] = "/etc/nkos/oled_sleep";
// The server answers here for the computer's buttons and the KVM switch
// (server-cpp/src/system/panel.hpp describes the requests).
const char server_socket[] = "/run/nanokvm/panel.sock";

// The knob's and the finger's events, from the input thread to the display
// thread.
struct Event {
	enum Kind { TURN, BUTTON, TOUCH } kind;
	int steps;   // TURN
	bool down;   // BUTTON, TOUCH
	int x, y;    // TOUCH, on the face
	uint64_t at;
};
std::mutex lock;
std::condition_variable woken;
Event events[32];
int event_count;
// An event was dropped: what is queued may lack a release, so none of it is
// acted on.
bool events_lost;
// The input thread lost its place and forgot what was held: what is queued
// came after that.
bool input_lost;
// Between panel_batch(true) and (false) events gather here and join the queue
// together: no frame sees a turn without the press that came with it.
Event staged[32];
int staged_count;
bool staging, staged_lost;
bool (*button_held)(void);
bool wake_asked;

// The brightness while none is saved, as the system started with: later the
// backlight may be the screensaver's, also when this service starts again.
const char started_file[] = "/run/nanokvm/lcd_brightness";
int unsaved_brightness = 100;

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
void save_text(const char *path, const char *text)
{
	char temporary[64];
	snprintf(temporary, sizeof(temporary), "%s.tmp", path);
	FILE *fp = fopen(temporary, "w");
	if (!fp) return;
	const bool written = fputs(text, fp) >= 0;
	if (fclose(fp) == 0 && written) rename(temporary, path);
	else unlink(temporary);
}

void save_number(const char *path, int value)
{
	char line[16];
	snprintf(line, sizeof(line), "%d\n", value);
	save_text(path, line);
}

std::string read_all(const char *path)
{
	std::string text;
	FILE *fp = fopen(path, "r");
	if (!fp) return text;
	char part[1024];
	for (size_t length; text.size() < 8192 && (length = fread(part, 1, sizeof(part), fp)) > 0;) text.append(part, length);
	fclose(fp);
	return text;
}

panel::Settings settings(void)
{
	panel::Settings s = {};
	s.brightness = read_number(brightness_file, unsaved_brightness);
	const int sleep = read_number(sleep_file, 0);
	s.sleep = sleep >= OLED_SLEEP_DELAY_MIN ? sleep : 0;
	s.language = read_number(language_file, panel::ENGLISH);
	s.saver = lcd_saver::read_saver(read_all(lcd_saver::saver_file));
	return s;
}

void host_brightness(int percent, bool save)
{
	panel_brightness(percent);
	if (save) save_number(brightness_file, percent);
}

void host_sleep(int seconds) { save_number(sleep_file, seconds); }
void host_language(int language) { save_number(language_file, language); }

void host_saver(const lcd_saver::Saver &saver) { save_text(lcd_saver::saver_file, lcd_saver::write_saver(saver).c_str()); }

bool host_reboot(void)
{
	sync();
	if (system("reboot") == 0) return true;
	fprintf(stderr, "panel: reboot failed\n");
	return false;
}

// A release may be unread on the device or waiting in the queue.
bool host_knob_held(void)
{
	// In this order: what the input thread reads after it answered is newer.
	if (!button_held || !button_held()) return false;
	std::lock_guard<std::mutex> guard(lock);
	return !event_count && !events_lost && !input_lost;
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

// The server's answer to one request, empty when it gave none in time.
std::string ask(const std::string &request, int seconds)
{
	std::string reply;
	const int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
	if (fd < 0) return reply;
	sockaddr_un addr = {};
	addr.sun_family = AF_UNIX;
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", server_socket);
	const timeval limit = {seconds, 0};
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
	setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof(limit));
	char text[1024];
	if (connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0 &&
	    send(fd, request.data(), request.size(), MSG_NOSIGNAL) == ssize_t(request.size())) {
		const ssize_t length = recv(fd, text, sizeof(text), 0);
		if (length > 0) reply.assign(text, size_t(length));
	}
	close(fd);
	return reply;
}

panel::Reply reply_of(const std::string &reply, int *wait_seconds)
{
	if (reply == "ok") return panel::REPLY_OK;
	if (reply == "wrong") return panel::REPLY_WRONG_CODE;
	if (reply.compare(0, 7, "locked ") == 0) {
		if (wait_seconds) *wait_seconds = atoi(reply.c_str() + 7);
		return panel::REPLY_LOCKED;
	}
	if (!reply.empty()) fprintf(stderr, "panel: the server answered: %s\n", reply.c_str());
	return panel::REPLY_FAILED;
}

// Asked for again at the next frame.
bool computer_stale = true;

panel::Reply host_unlock(const char *code, int *wait_seconds)
{
	return reply_of(ask(std::string("unlock ") + code, 5), wait_seconds);
}

panel::Reply host_press(panel::Button button, const char *code)
{
	const char *name = button == panel::BUTTON_RESET ? "reset" : button == panel::BUTTON_POWER_LONG ? "power-long" : "power";
	computer_stale = true;
	return reply_of(ask(std::string("press ") + name + " " + code, 12), nullptr);
}

panel::Reply host_channel(int channel)
{
	computer_stale = true;
	return reply_of(ask("channel " + std::to_string(channel), 30), nullptr);
}

// What the server says of the computer; nothing of it while it does not answer.
void computer(panel::Computer *out)
{
	static panel::Computer known = {};
	static uint64_t asked_at = 0;
	const uint64_t now = now_ms();
	if (computer_stale || now - asked_at >= 1000) {
		computer_stale = false;
		asked_at = now;
		known = panel::Computer();
		known.power_led = -1;
		const std::string reply = ask("status", 1);
		int power = 0, code = 0, used = 0;
		if (sscanf(reply.c_str(), "ok %d %d %d %d %d\n%n", &power, &code, &known.power_led, &known.channels, &known.channel,
			   &used) >= 5 && used > 0) {
			known.power = power;
			known.code_set = code;
			if (known.channels < 0 || known.channels > panel::max_channels) known.channels = 0;
			size_t at = size_t(used);
			for (int i = 0; i < known.channels && at < reply.size(); ++i) {
				const size_t end = reply.find('\n', at);
				const std::string line = reply.substr(at, end == std::string::npos ? end : end - at);
				known.channel_on[i] = line[0] == '1';
				if (line.size() > 2) snprintf(known.channel_name[i], sizeof(known.channel_name[i]), "%s", line.c_str() + 2);
				if (end == std::string::npos) break;
				at = end + 1;
			}
		} else {
			known.channels = known.channel = 0;
		}
	}
	*out = known;
}

void address(char *out, size_t size, const uint8_t *from)
{
	snprintf(out, size, "%.15s", reinterpret_cast<const char *>(from));
}

bool is_link(const char *path)
{
	struct stat st;
	return lstat(path, &st) == 0 && S_ISLNK(st.st_mode);
}

// A card in the slot. The system itself runs from the eMMC or from the card,
// and whichever it is comes first: the kind tells them apart.
bool sd_card(void)
{
	char kind[8];
	for (const char *path : {"/sys/block/mmcblk0/device/type", "/sys/block/mmcblk1/device/type"})
		if (read_line(path, kind, sizeof(kind)) && !strcmp(kind, "SD")) return true;
	return false;
}

// Whether an address answers a ping, asked on a thread of its own and only
// while the screensaver shows it: every frame's status says so again, and none
// is drawn while the display is off. Never destroyed, for the thread's sake.
struct Internet {
	std::mutex lock;
	std::condition_variable changed;
	std::string address; // empty: nobody wants to know
	unsigned asked = 0;  // counts the times it was asked for anew
	uint64_t wanted_at = 0;
	bool started = false, answers = false;
	bool wanted() const { return !address.empty() && now_ms() - wanted_at < 5000; }
};
Internet &internet = *new Internet;

bool ping(const std::string &address)
{
	const char *const arguments[] = {"ping", "-c", "2", "-W", "2", address.c_str(), nullptr};
	posix_spawn_file_actions_t quiet;
	posix_spawn_file_actions_init(&quiet);
	posix_spawn_file_actions_addopen(&quiet, 1, "/dev/null", O_WRONLY, 0);
	posix_spawn_file_actions_adddup2(&quiet, 1, 2);
	pid_t child;
	int result = -1;
	if (posix_spawn(&child, "/bin/ping", &quiet, nullptr, const_cast<char *const *>(arguments), environ) == 0)
		while (waitpid(child, &result, 0) < 0 && errno == EINTR) {}
	posix_spawn_file_actions_destroy(&quiet);
	return result == 0;
}

void watch_internet(void)
{
	std::unique_lock<std::mutex> guard(internet.lock);
	for (;;) {
		internet.changed.wait(guard, [] { return internet.wanted(); });
		const std::string address = internet.address;
		const unsigned asked = internet.asked;
		guard.unlock();
		const bool answers = ping(address);
		guard.lock();
		if (internet.asked != asked) continue;
		internet.answers = answers;
		internet.changed.wait_for(guard, std::chrono::seconds(answers ? 30 : 10), [&] { return internet.asked != asked; });
	}
}

// The last answer of the address; "" when it is not wanted any more.
bool internet_answers(const std::string &address)
{
	std::lock_guard<std::mutex> guard(internet.lock);
	const bool resumed = !internet.wanted();
	internet.wanted_at = now_ms();
	if (address != internet.address || (resumed && !address.empty())) {
		internet.address = address;
		internet.answers = false;
		++internet.asked;
		if (!internet.started && !address.empty()) {
			internet.started = true;
			std::thread(watch_internet).detach();
		}
		internet.changed.notify_one();
	}
	return internet.answers;
}

// The C library reads /etc/localtime once: it reads it again when TZ is
// another one, here the other name of the same file. The first call puts TZ in
// the environment, later ones only turn its pointer: other threads start
// programs meanwhile.
void follow_zone(void)
{
	static char names[2][20] = {"TZ=/etc/localtime", "TZ=/etc/./localtime"};
	static unsigned turn;
	static struct stat known;
	struct stat now = {};
	stat("/etc/localtime", &now);
	if (turn && now.st_ino == known.st_ino && now.st_mtim.tv_sec == known.st_mtim.tv_sec &&
	    now.st_mtim.tv_nsec == known.st_mtim.tv_nsec) return;
	known = now;
	putenv(names[turn++ & 1]);
	tzset();
}

void status(panel::Status *s, const lcd_saver::Saver &saver)
{
	*s = panel::Status();
	if (gethostname(s->hostname, sizeof(s->hostname) - 1) != 0) snprintf(s->hostname, sizeof(s->hostname), "NanoKVM");
	s->eth_link = kvm_sys_state.eth_state >= 1;
	s->wifi_module = kvm_sys_state.wifi_state >= 0;
	s->wifi_link = kvm_sys_state.wifi_state == 1;
	s->bluetooth = access("/sys/class/bluetooth/hci0", F_OK) == 0;
	if (s->eth_link) address(s->eth_ip, sizeof(s->eth_ip), kvm_sys_state.eth_addr);
	if (s->wifi_link) address(s->wifi_ip, sizeof(s->wifi_ip), kvm_sys_state.wifi_addr);
	read_line("/sys/class/net/eth0/address", s->mac, sizeof(s->mac));
	s->hdmi = kvm_sys_state.hdmi_state == 1;
	char receiver[16];
	s->capture_paused = read_line("/proc/lt6911_info/power", receiver, sizeof(receiver)) && strcmp(receiver, "off") == 0;
	if (s->capture_paused)
		s->hdmi = read_line("/proc/lt6911_info/hdmi_rx_status", receiver, sizeof(receiver)) && strcmp(receiver, "access") == 0;
	s->usb = kvm_sys_state.usb_state == 1;
	s->keyboard = s->usb && is_link("/sys/kernel/config/usb_gadget/g0/configs/c.1/hid.GS0");
	s->mouse = s->usb && (is_link("/sys/kernel/config/usb_gadget/g0/configs/c.1/hid.GS1") ||
			      is_link("/sys/kernel/config/usb_gadget/g0/configs/c.1/hid.GS2"));
	s->atx = kvm_sys_state.atx == 1;
	s->hdmi_out = read_line("/proc/lt6911_info/hdmi_tx_status", receiver, sizeof(receiver)) && strcmp(receiver, "access") == 0;
	s->sd = sd_card();
	s->internet = internet_answers(menu->saver_shown() && saver[lcd_saver::INTERNET] ? saver.ping : "");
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
	follow_zone();
	const time_t now = time(nullptr);
	struct tm local = {};
	localtime_r(&now, &local);
	strftime(s->clock, sizeof(s->clock), "%H:%M", &local);
	s->weekday = local.tm_wday;
	s->day = local.tm_mday;
	s->month = local.tm_mon;
	computer(&s->computer);
}

// Adds an event to a list as long as the queue; false when it has no room.
// Of a finger that moves, where it landed and where it is now are kept.
bool add(Event *list, int *count, const Event &event)
{
	const auto moved = [&](int back) {
		return *count >= back && list[*count - back].kind == Event::TOUCH && list[*count - back].down;
	};
	if (event.kind == Event::TOUCH && event.down && moved(1) && moved(2)) list[*count - 1] = event;
	else if (*count < int(sizeof(events) / sizeof(*events))) list[(*count)++] = event;
	else return false;
	return true;
}

void push(const Event &event)
{
	std::lock_guard<std::mutex> guard(lock);
	if (staging) {
		// With its batch, or not at all.
		if (!add(staged, &staged_count, event)) staged_lost = true;
		return;
	}
	if (!add(events, &event_count, event)) events_lost = true;
	woken.notify_one();
}

// What panel_frame() last read of the device, and when: frames follow one
// another closely while something moves.
panel::Status known_status;
uint64_t status_at, frame_at;
bool in_motion; // the last frame asked for the next at once
bool paced;     // it was drawn for a pass of the panel

} // namespace

void panel_start(bool (*held)(void))
{
	button_held = held;
	follow_zone();
	unsaved_brightness = read_number(started_file, 0);
	if (unsaved_brightness < 1) save_number(started_file, unsaved_brightness = panel_brightness_now());
	static const panel::Host host = {host_brightness, host_sleep, host_language, host_saver, host_reboot, host_knob_held,
					 host_qr, host_unlock, host_press, host_channel};
	const panel::Settings saved = settings();
	panel_brightness(saved.brightness);
	static panel::Menu the_menu(host, saved);
	menu = &the_menu;
}

void panel_knob(int steps, uint64_t at) { push({Event::TURN, steps, false, 0, 0, at}); }
void panel_button(bool down, uint64_t at) { push({Event::BUTTON, 0, down, 0, 0, at}); }

void panel_touch(bool down, int x, int y, uint64_t at)
{
	// The controller's coordinates are the framebuffer's: face pixel (x, y)
	// is its row 319 - x, column y (oled_panel.cpp).
	push({Event::TOUCH, 0, down, panel::face_width - 1 - y, x, at});
}

void panel_batch(bool open)
{
	std::lock_guard<std::mutex> guard(lock);
	if (open) {
		staging = true;
		staged_count = 0;
		staged_lost = false;
		return;
	}
	staging = false;
	for (int i = 0; i < staged_count && !staged_lost; ++i) staged_lost = !add(events, &event_count, staged[i]);
	if (staged_lost) events_lost = true;
	staged_count = 0;
	woken.notify_one();
}

void panel_cancel(void)
{
	std::lock_guard<std::mutex> guard(lock);
	input_lost = true;
	// What the queue and the batch held came before the loss.
	event_count = staged_count = 0;
	events_lost = staged_lost = false;
	woken.notify_one();
}

int panel_frame(void)
{
	if (!menu) return 1000;
	// Before the events are taken: reading the status can take its time (the
	// server is asked), and what the knob does meanwhile belongs to this frame.
	const uint64_t now = now_ms();
	// While something moves it waits: it could cost the motion a frame.
	const bool moves = in_motion || menu->saver_shown();
	if (!status_at || computer_stale || now - status_at >= (moves ? 1000 : 250)) {
		status_at = now;
		const panel::Settings saved = settings();
		menu->settings(saved);
		status(&known_status, saved.saver);
	}
	const uint64_t pass = panel_aim();
	Event pending[sizeof(events) / sizeof(*events)];
	int count;
	bool lost, forgotten;
	uint64_t taken;
	{
		std::lock_guard<std::mutex> guard(lock);
		count = event_count;
		memcpy(pending, events, sizeof(*events) * count);
		event_count = 0;
		lost = events_lost;
		forgotten = input_lost;
		events_lost = input_lost = false;
		// The frame's time, taken with the events: a hold is measured up to
		// it, not up to when the frame gets drawn.
		taken = now_ms();
	}
	// A press without its release must not become a hold: the next press
	// starts afresh.
	if (forgotten) menu->cancel();
	if (lost) {
		// Nothing that was queued counts. A finger may still be down.
		count = 0;
		menu->cancel(true);
	}
	for (int i = 0; i < count; ++i) {
		const Event &event = pending[i];
		if (event.kind == Event::TURN) menu->turn(event.steps, event.at);
		else if (event.kind == Event::BUTTON) menu->button(event.down, event.at);
		else menu->touch(event.down, event.x, event.y, event.at);
	}
	frame_at = taken;
	paced = pass != 0;
	// What moves is drawn where it will be when the panel shows it.
	const int next = menu->draw(canvas, known_status, taken, paced ? pass : taken * 1000);
	panel_show(canvas.pixels);
	in_motion = next == panel::frame_ms;
	if (!in_motion) return next;
	// The next one follows at once: panel_aim() finds its time. Without the
	// panel's passes the pause counts from this frame's start.
	if (paced) return 0;
	const uint64_t since = now_ms() - taken;
	return since < uint64_t(next) ? next - int(since) : 0;
}

void panel_addresses(const char *eth, const char *wifi)
{
	using namespace panel;
	// In full light, whatever showed before.
	if (menu) menu->rouse();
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
	{
		std::unique_lock<std::mutex> guard(lock);
		woken.wait_for(guard, std::chrono::milliseconds(ms), [] { return event_count > 0 || events_lost || input_lost || wake_asked; });
		wake_asked = false;
	}
	// A finger reports faster than the panel takes frames.
	if (paced) return;
	const uint64_t since = now_ms() - frame_at;
	if (since < 10) std::this_thread::sleep_for(std::chrono::milliseconds(10 - since));
}

void panel_wake(void)
{
	std::lock_guard<std::mutex> guard(lock);
	wake_asked = true;
	woken.notify_one();
}

void panel_asleep(void)
{
	bool forgotten;
	{
		std::lock_guard<std::mutex> guard(lock);
		event_count = 0;
		forgotten = input_lost;
		events_lost = input_lost = false;
	}
	if (!menu) return;
	if (forgotten) menu->cancel();
	menu->rouse();
	menu->reset();
	// The backlight comes on before the next frame: not over an old picture.
	panel::clear(canvas, 0);
	panel_show(canvas.pixels);
}
