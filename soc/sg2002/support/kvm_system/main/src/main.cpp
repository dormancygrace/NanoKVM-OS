#include "config.h"

kvm_sys_state_t kvm_sys_state;
kvm_oled_state_t kvm_oled_state;

#ifdef NKOS_PANEL_FB
#include <algorithm>
#include <sys/ioctl.h>
static bool panel_button_held(void);
#endif

void* thread_oled_handle(void *)
{
	oled_publish_default_layout();
#ifndef NKOS_PANEL_FB
	OLED_Init();
	OLED_ColorTurn(0);		//0正常显示 1 反色显示
	// The PCIe panel needs A0/C0; the roaming renderer no longer calls
	// kvm_init_pcie_ui(), which previously selected this orientation.
	if (kvm_hw_ver == 2) OLED_Revolve();
	else OLED_DisplayTurn(0);	//0正常显示 1 屏幕翻转显示
	OLED_Clear();
#endif
	// Keep the boot screen until the server is up.
	kvm_oled_splash();
#ifdef NKOS_PANEL_FB
	OLED_Display_On();  // Also restore the backlight after a service restart.
	panel_start(panel_button_held);
#endif

    while(kvm_sys_state.oled_thread_running)
    {
		oled_auto_sleep();
#ifdef NKOS_PANEL_FB
		// The status, the knob's menu or the addresses, in colour; the knob
		// ends the wait for the next frame.
		panel_wait(OLED_IsDisabled() && !OLED_IPWindowActive() ? OLED_DELAY : kvm_panel_disp());
		continue;
#endif
        if (OLED_IsDisabled() && !OLED_IPWindowActive()) { kvms::sleep_ms(OLED_DELAY); continue; }
		// printf("[kvmd]thread_oled_handle - while\n");
		uint8_t page_changed = (kvm_oled_state.page == kvm_sys_state.page)? 0:1;
		uint8_t subpage_changed = (kvm_oled_state.sub_page == kvm_sys_state.sub_page)? 0:1;
		// printf("subpage_changed = %d", subpage_changed);
		// printf("kvm_oled_state.sub_page = %d", kvm_oled_state.sub_page);
		// printf("kvm_sys_state.sub_page = %d\n", kvm_sys_state.sub_page);
		kvm_oled_state.page = kvm_sys_state.page;
		kvm_oled_state.sub_page = kvm_sys_state.sub_page;


		{
			// One screen update, sent in as few I2C transfers as possible.
			OledBatch batch;
			switch(kvm_oled_state.page){
				case 0 : // main page
					kvm_main_ui_disp(page_changed, subpage_changed);
					break;
				case 1 : // wifi config page
					kvm_wifi_config_ui_disp(page_changed, subpage_changed);
					break;
				default:
					OLED_Clear();
			}
		}
		kvms::sleep_ms(OLED_DELAY);
    }
	OLED_Clear();
	kvm_sys_state.oled_thread_running = -1;
	return nullptr;
}

#ifndef NKOS_PANEL_FB
// The button: its two views, the Wi-Fi setup and the factory reset.
void* thread_key_handle(void *)
{
	uint64_t press_time = 0;
	bool key_pressed = false;
	uint32_t press_cycle;
	int fd = open ("/dev/input/event0", O_RDONLY);
	if (fd == -1) {
		kvm_sys_state.key_thread_running = 0;
	}
	struct input_event event;

    while(kvm_sys_state.key_thread_running)
    {
        if (read(fd, &event, sizeof(event)) != sizeof(event)) break;
		if (event.type == EV_KEY) {
			if (event.value == 1){
				// printf ("[kvmk]按键按下\n");
				press_time = kvms::ticks_ms();
                key_pressed = true;
			} else if (event.value == 0){
                if (!key_pressed) continue;
                key_pressed = false;
				oled_auto_sleep_time_update();
				// printf ("[kvmk]按键抬起\n");
				press_cycle = kvms::ticks_ms() - press_time;
				if(press_cycle >= KEY_LONGLONG_PRESS){
					kvm_factory_reset();
				} else if (press_cycle >= KEY_LONG_PRESS && press_cycle < KEY_LONGLONG_PRESS){
					// long
					// printf ("[kvmk]按键长按\n");
					// printf("[kvmk]wifi_state = %d\n", kvm_sys_state.wifi_state);
					// The access point by the button: only on the PCIe
					// board, the one with Wi-Fi (not a Cube or a Lite).
					if(!kvm_board_pcie || kvm_sys_state.wifi_state == -2){
						kvm_sys_state.page = 0;
						kvm_sys_state.sub_page = 0;
						continue;
					}
					switch(kvm_sys_state.page){
						case 0:	// main page
							kvm_sys_state.page = 1;
							kvm_sys_state.sub_page = 0;
							break;
						case 1:	// wifi coonfig page
							system("/usr/libexec/nanokvm/wifi restart");
							kvm_sys_state.page = 0;
							kvm_sys_state.sub_page = 0;
							kvm_sys_state.wifi_config_process = -1;
							break;
					}
				} else {
					// short
					// printf ("[kvmk]按键短按\n");
					// printf ("[kvmk]wifi_config_process = %d\n", kvm_sys_state.wifi_config_process);
					// printf ("[kvmk]page = %d\n", kvm_sys_state.page);
					// printf ("[kvmk]sub_page = %d\n", kvm_sys_state.sub_page);
					switch(kvm_sys_state.page){
						case 0:	// main page
							if(kvm_sys_state.sub_page == 0) kvm_sys_state.sub_page = 1;
							else kvm_sys_state.sub_page = 0;
							break;
						case 1:	// wifi coonfig page
							switch(kvm_sys_state.wifi_config_process){
								case 1:	// QR1<->TEXT2
									if(kvm_sys_state.sub_page == 1) kvm_sys_state.sub_page = 2;
									else kvm_sys_state.sub_page = 1;
									// printf("[kvmk]sub_page = %d\n", kvm_sys_state.sub_page);
									break;
								case 2:
									if(kvm_sys_state.sub_page == 1) kvm_sys_state.sub_page = 2;
									else if(kvm_sys_state.sub_page == 2) kvm_sys_state.sub_page = 3;
									else if(kvm_sys_state.sub_page == 3) kvm_sys_state.sub_page = 4;
									else kvm_sys_state.sub_page = 1;
									break;
							}
							break;
					}
				}
			}
		}
		kvms::sleep_ms(KEY_DELAY);
    }
	kvm_sys_state.key_thread_running = 0;
    if (fd >= 0) close(fd);
    return nullptr;
}
#else
// The knob and a finger on the panel drive the display's menu (panel_ui.cpp)
// and wake the display: the turn, press or touch that wakes it does nothing
// else. The host receives no events.
// REL_X counts of the knob for one detent, as measured on the Desk: the two
// arrive 20 to 100 ms apart.
#define KNOB_COUNTS_PER_DETENT 2
static int open_input(const char *name)
{
	const size_t length = strlen(name);
	for (int i = 0; i < 16; ++i) {
		char path[64], text[64] = {};
		snprintf(path, sizeof(path), "/sys/class/input/event%d/device/name", i);
		FILE *fp = fopen(path, "r");
		if (!fp) continue;
		const bool found = fgets(text, sizeof(text), fp) && strncmp(text, name, length) == 0 &&
			(text[length] == '\n' || text[length] == '\0');
		fclose(fp);
		if (found) {
			snprintf(path, sizeof(path), "/dev/input/event%d", i);
			return open(path, O_RDONLY | O_CLOEXEC);
		}
	}
	return -1;
}

// When an input event happened, in microseconds of the menu's clock
// (CLOCK_MONOTONIC), or 0 when that cannot be told. A device that took
// EVIOCSCLOCKID stamps its events on that clock; another stamps on the wall
// clock, `wall_ahead` of it, which holds as long as nobody set the clock
// meanwhile.
static int64_t clock_us(clockid_t clock)
{
	struct timespec ts;
	clock_gettime(clock, &ts);
	return (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}
static int64_t event_us(const struct input_event &e, bool monotonic, int64_t wall_ahead, int64_t now)
{
	int64_t at = (int64_t)e.input_event_sec * 1000000 + (int64_t)e.input_event_usec;
	if (!monotonic) at -= wall_ahead;
	// Not from the future, and not older than the thread can be late.
	return at > 0 && at <= now && now - at < 5000000 ? at : 0;
}

// The input devices' state that the display thread asks about: held by the
// input thread from before it reads until all it read is passed on.
static pthread_mutex_t button_lock = PTHREAD_MUTEX_INITIALIZER;
static int button_fd = -1;
static int inputs_pending;	// events read and not passed on yet

// Asked before a hold of the button counts: it is down and nothing it did is
// still on its way. A release read late would otherwise let the hold complete.
static bool panel_button_held(void)
{
	bool held = false;
	pthread_mutex_lock(&button_lock);
	struct pollfd unread = {button_fd, POLLIN, 0};
	unsigned char keys[KEY_MAX / 8 + 1] = {};
	if (button_fd >= 0 && !inputs_pending && poll(&unread, 1, 0) == 0 &&
	    ioctl(button_fd, EVIOCGKEY(sizeof(keys)), keys) >= 0)
		held = keys[KEY_ENTER / 8] >> (KEY_ENTER % 8) & 1;
	pthread_mutex_unlock(&button_lock);
	return held;
}

void* thread_key_handle(void *)
{
	enum { BUTTON, KNOB, TOUCH, COUNT };
	const char *names[] = {"gpio_keys", "rotary-encoder", "Hynitron CST8xxT"};
	struct pollfd inputs[COUNT];
	for (auto &input : inputs) input = {-1, POLLIN, 0};
	uint64_t retry_at[COUNT] = {};
	bool monotonic[COUNT] = {};
	int knob_counts = 0;
	uint64_t knob_at = 0;
	bool button_passed = false;
	int touch_x = 0, touch_y = 0;
	bool touching = false, touch_passed = false, touch_changed = false;
	// What was read and is not passed on yet. The devices are read one after
	// another, but the menu gets their events in the order they happened.
	struct Timed {
		int64_t us;
		int input;
		struct input_event e;
	};
	static Timed pending[128];
	int pending_count = 0;
	// An input that goes away, or loses events, may never report a release:
	// what the menu was told is held is let go without acting, and nothing
	// that was read before counts.
	const auto lost = [&]() {
		button_passed = touching = touch_passed = touch_changed = false;
		knob_counts = 0;
		pending_count = 0;
		panel_cancel();
	};
	const auto shut = [&](int i) {
		if (inputs[i].fd >= 0) close(inputs[i].fd);
		inputs[i].fd = -1;
		if (i == BUTTON) button_fd = -1;
	};
	while (kvm_sys_state.key_thread_running) {
		const bool knob = access("/etc/nkos/lcd_knob_disabled", F_OK) != 0;
		const bool wanted[] = {knob, knob, access("/etc/nkos/lcd_touch", F_OK) == 0};
		const uint64_t now = kvms::ticks_ms();
		pthread_mutex_lock(&button_lock);
		for (int i = 0; i < COUNT; ++i) {
			if (!wanted[i]) {
				if (inputs[i].fd >= 0) {
					shut(i);
					lost();
				}
				retry_at[i] = 0;
			} else if (inputs[i].fd < 0 && now >= retry_at[i]) {
				// A device may appear late or return after a disconnect.
				inputs[i].fd = open_input(names[i]);
				retry_at[i] = now + 1000;
				// The menu measures holds on its own clock.
				int clock = CLOCK_MONOTONIC;
				monotonic[i] = inputs[i].fd >= 0 && ioctl(inputs[i].fd, EVIOCSCLOCKID, &clock) == 0;
				if (i == BUTTON) button_fd = inputs[i].fd;
			}
		}
		inputs_pending = pending_count;
		pthread_mutex_unlock(&button_lock);
		// poll() looks at every device after this moment: what happened up to
		// it is either read in this round or was read before. What happens
		// later may be read from one device while an older event of another
		// is still unread, so it waits for the next round.
		int64_t known = clock_us(CLOCK_MONOTONIC);
		const int64_t wall_ahead = clock_us(CLOCK_REALTIME) - known;
		const int ready = poll(inputs, COUNT, pending_count ? 0 : 1000);
		if (ready < 0 || (ready == 0 && !pending_count)) continue;
		pthread_mutex_lock(&button_lock);
		bool broken = false;
		const int first = pending_count;
		for (int i = 0; i < COUNT; ++i) {
			if (inputs[i].fd < 0) continue;
			if (inputs[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
				shut(i);
				broken = true;
				continue;
			}
			if (!(inputs[i].revents & POLLIN)) continue;
			// A switch can change while poll waits for a sleeping panel.
			if (i == TOUCH ? access("/etc/nkos/lcd_touch", F_OK) != 0
			               : access("/etc/nkos/lcd_knob_disabled", F_OK) == 0)
				continue;
			struct input_event events[32];
			const ssize_t bytes = read(inputs[i].fd, events, sizeof(events));
			if (bytes < (ssize_t)sizeof(*events)) {
				shut(i);
				broken = true;
				continue;
			}
			const int count = bytes / (ssize_t)sizeof(*events);
			for (int n = 0; n < count; ++n) {
				const auto &e = events[n];
				// The kernel dropped events: a release may be among them.
				const bool dropped = e.type == EV_SYN && e.code == SYN_DROPPED;
				// A key's repeats and the ends of reports say nothing here.
				const bool meant = (i == KNOB && e.type == EV_REL && e.code == REL_X && e.value) ||
					(i == BUTTON && e.type == EV_KEY && e.code == KEY_ENTER && e.value <= 1) ||
					(i == TOUCH && e.type == EV_KEY && e.code == BTN_TOUCH && e.value <= 1) ||
					(i == TOUCH && e.type == EV_ABS && (e.code == ABS_X || e.code == ABS_Y)) ||
					(i == TOUCH && e.type == EV_SYN && e.code == SYN_REPORT);
				if (dropped || (meant && pending_count == int(sizeof(pending) / sizeof(*pending)))) broken = true;
				else if (meant) pending[pending_count++] = {0, i, e};
			}
			// More of it may be unread: this device is known only up to here.
			if (count == int(sizeof(events) / sizeof(*events))) {
				const int64_t last = event_us(events[count - 1], monotonic[i], wall_ahead, clock_us(CLOCK_MONOTONIC));
				if (last < known) known = last;
			}
		}
		const int64_t read_at = clock_us(CLOCK_MONOTONIC);
		for (int n = first; n < pending_count; ++n) {
			// An event without its time cannot be put in its place.
			pending[n].us = event_us(pending[n].e, monotonic[pending[n].input], wall_ahead, read_at);
			if (!pending[n].us) broken = true;
		}
		// Something is missing or has no place in time: nothing read counts.
		if (broken) lost();
		std::stable_sort(pending, pending + pending_count, [](const Timed &a, const Timed &b) { return a.us < b.us; });
		const bool awake = !kvm_oled_state.oled_sleep_state && !OLED_IsDisabled();
		int passed = 0;
		// The display takes the round as a whole.
		panel_batch(true);
		for (; passed < pending_count && pending[passed].us <= known; ++passed) {
			const int i = pending[passed].input;
			const auto &e = pending[passed].e;
			const uint64_t at = uint64_t(pending[passed].us / 1000);
			bool used = false;
			if (i == KNOB) {
				used = true;
				// Counts left over from an earlier turn do not add up.
				if (at - knob_at > 500) knob_counts = 0;
				knob_at = at;
				knob_counts += e.value;
				const int steps = knob_counts / KNOB_COUNTS_PER_DETENT;
				knob_counts -= steps * KNOB_COUNTS_PER_DETENT;
				if (awake && steps) panel_knob(steps, at);
			} else if (i == BUTTON && e.value == 1) {
				// Only a press seen awake is the menu's, with its release.
				button_passed = awake;
				if (awake) panel_button(true, at);
				used = awake;
			} else if (i == BUTTON) {
				if (button_passed) panel_button(false, at);
				button_passed = false;
				used = true;
			} else if (e.type == EV_KEY) {
				// Only a touch that lands on a lit display is the menu's, to its end.
				touching = e.value;
				if (touching) touch_passed = awake;
				touch_changed = true;
				used = touching;
			} else if (e.type == EV_ABS) {
				(e.code == ABS_X ? touch_x : touch_y) = e.value;
				touch_changed = true;
			} else if (touch_changed) {
				touch_changed = false;
				if (touch_passed) {
					panel_touch(touching, touch_x, touch_y, at);
					used = true;
				}
				if (!touching) touch_passed = false;
			}
			if (used) {
				oled_auto_sleep_time_update();
				panel_wake();
			}
		}
		panel_batch(false);
		pending_count -= passed;
		memmove(pending, pending + passed, sizeof(*pending) * pending_count);
		inputs_pending = pending_count;
		pthread_mutex_unlock(&button_lock);
	}
	for (auto &input : inputs)
		if (input.fd >= 0) close(input.fd);
	kvm_sys_state.key_thread_running = 0;
	return nullptr;
}
#endif

// The Ethernet, USB, HDMI and stream state is only drawn on the OLED's main
// page. It is not polled (nor the gateway pinged) while nothing shows it: no
// panel, the display asleep or switched off (oled_sleep), or the IP window
// in its place. On waking, the next pass (STATE_DELAY) refreshes it; the HDMI
// flag and the gateway ping follow at their own, slower intervals.
static bool oled_shows_state(void)
{
	return kvm_sys_state.oled_thread_running == 1 && !kvm_oled_state.oled_sleep_state &&
		!OLED_IPWindowActive();
}

void* thread_sys_handle(void *)
{
	get_ping_allow_state();
    while(kvm_sys_state.sys_thread_running)
    {
		// Observe direct IPv4 assignments on every page. The existing state
		// updates are intentionally limited to the main page, but an address
		// acquired while viewing the Wi-Fi page must still open its time window.
		if (OLED_state) kvm_observe_oled_ip_window();
		// net
		if(kvm_sys_state.page == 0){
			// The Wi-Fi state is also the server's (/run/nanokvm/wifi_state,
			// /var/lib/nanokvm/device/wifi_exist): always kept up to date.
			kvm_update_wifi_state();
			if (oled_shows_state()) {
				kvm_update_eth_state();
				// sys_state
				kvm_update_usb_state();
				kvm_update_hdmi_state();
				kvm_update_stream_fps();
				kvm_update_server_state();
				kvm_update_hdmi_res();
				kvm_update_stream_type();
				kvm_update_stream_qlty();
			}
#ifndef NKOS_PANEL_FB
			kvm_wifi_web_config_process();
#endif

		} else if(kvm_sys_state.page == 1){
			kvm_wifi_config_process();
		}

		kvms::sleep_ms(STATE_DELAY);
    }
	kvm_sys_state.sys_thread_running = 0;
	return nullptr;
}

int main(int argc, char* argv[])
{
#ifdef NANOKVM_OS
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        puts("NanoKVM OS kvm_system / GCC " __VERSION__);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--self-test")) {
        const uint64_t start = kvms::ticks_ms();
        kvms::sleep_ms(20);
        const uint64_t elapsed = kvms::ticks_ms() - start;
        if (elapsed < 15) return 1;
        const auto addresses = kvms::ip_address();
        const auto wlan = addresses.find("wlan0");
        const std::string expected = wlan == addresses.end() ? "" : wlan->second;
        if (get_ip_addr(WiFi_IP) != static_cast<int>(!expected.empty()) ||
            strcmp(reinterpret_cast<char *>(kvm_sys_state.wifi_addr), expected.c_str())) return 1;
        puts("PASS kvm_system: timer, IPv4 lookup/copy; no board control");
        return 0;
    }

#endif
    // Catch SIGINT signal(e.g. Ctrl + C), and set exit flag to true.
    signal(SIGINT, [](int){ 
	kvm_sys_state.oled_thread_running = 0;
	kvm_sys_state.key_thread_running = 0;
	kvm_sys_state.sys_thread_running = 0;
	// Only async-signal-safe calls here.
	static const char msg[] = "[kvms]Prepare to exit\n";
	ssize_t written = write(STDOUT_FILENO, msg, sizeof(msg) - 1);
	(void)written;
	});	

	pthread_t sys_state_thread;
	pthread_t display_thread;
	bool display_thread_started = false;
	pthread_t key_thread;

	system("sync");

	OLED_state = oled_exist();
	if(OLED_state){
		printf("oled exist\r\n");
		system("touch /var/lib/nanokvm/device/oled_exist");
	} else {
		printf("oled not exist\r\n");
		unlink("/var/lib/nanokvm/device/oled_exist");
	}

	if(kvm_sys_state.sys_thread_running == 0){
		kvm_sys_state.sys_thread_running = 1;
		if (0 != pthread_create(&sys_state_thread, NULL, thread_sys_handle, NULL)) {
			kvm_sys_state.sys_thread_running = 0;
			printf("[kvms]create thread failed!\r\n");
		}
	}
	if(OLED_state == 1 && kvm_sys_state.oled_thread_running == 0){
		kvm_sys_state.oled_thread_running = 1;
		if (0 != pthread_create(&display_thread, NULL, thread_oled_handle, NULL)) {
			kvm_sys_state.oled_thread_running = 0;
			printf("[kvms]create thread failed!\r\n");
		} else {
			display_thread_started = true;
		}
	}
	if(kvm_sys_state.key_thread_running == 0){
		kvm_sys_state.key_thread_running = 1;
		if (0 != pthread_create(&key_thread, NULL, thread_key_handle, NULL)) {
			kvm_sys_state.key_thread_running = 0;
			printf("[kvms]create thread failed!\r\n");
		}
	}

	// while(!app::need_exit()){
	while(kvm_sys_state.sys_thread_running){
		kvms::sleep_ms(1000);
	}
	kvm_sys_state.sys_thread_running = 0;
	kvm_sys_state.oled_thread_running = 0;
	kvm_sys_state.key_thread_running = 0;
	// No OLED (or a failed pthread_create) means there is no display to join.
	if (display_thread_started) pthread_join(display_thread, nullptr);
}

