#include "oled_ui.h"
#include "oled_layout.h"
#include <sys/sysinfo.h>
#include <time.h>
#include <algorithm>
#include <atomic>
#include <string>

static uint64_t oled_monotonic_ms();

namespace {

constexpr uint64_t OLED_IP_WINDOW_MS = 10U * 60U * 1000U;
// The addresses last seen and the window's deadline, for the next kvm_system
// of the same boot: a restart (a package upgrade, nanokvm-app restart) is not
// a new address. /run starts empty at boot, so a boot still opens a window.
constexpr char OLED_IP_WINDOW_STATE[] = "/run/kvm_system-oled-ip-window";

struct oled_ip_window_t {
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    char eth_addr[16] = {};
    char wifi_addr[16] = {};
    bool wifi_module = false;
    uint64_t deadline_ms = 0;
    bool restored = false;
    bool settings_stamp_known = false;
    struct stat settings_stamp = {};
};

oled_ip_window_t oled_ip_window;

// Called with the mutex held. One line: eth wifi deadline, "-" for no address.
void restore_ip_window(uint64_t now)
{
    FILE *fp = fopen(OLED_IP_WINDOW_STATE, "r");
    if (fp == NULL) return;
    char eth[16] = {};
    char wifi[16] = {};
    unsigned long long deadline = 0;
    const bool parsed = fscanf(fp, "%15s %15s %llu", eth, wifi, &deadline) == 3;
    fclose(fp);
    if (!parsed) return;
    snprintf(oled_ip_window.eth_addr, sizeof(oled_ip_window.eth_addr), "%s", strcmp(eth, "-") ? eth : "");
    snprintf(oled_ip_window.wifi_addr, sizeof(oled_ip_window.wifi_addr), "%s", strcmp(wifi, "-") ? wifi : "");
    // CLOCK_MONOTONIC runs on across process restarts within a boot.
    if (deadline > now && deadline - now <= OLED_IP_WINDOW_MS) oled_ip_window.deadline_ms = deadline;
}

// Called with the mutex held, only when something changed.
void save_ip_window()
{
    char temporary[sizeof(OLED_IP_WINDOW_STATE) + sizeof(".tmp") - 1];
    snprintf(temporary, sizeof(temporary), "%s.tmp", OLED_IP_WINDOW_STATE);
    FILE *fp = fopen(temporary, "w");
    if (fp == NULL) return;
    const bool written = fprintf(fp, "%s %s %llu\n",
        oled_ip_window.eth_addr[0] ? oled_ip_window.eth_addr : "-",
        oled_ip_window.wifi_addr[0] ? oled_ip_window.wifi_addr : "-",
        (unsigned long long)oled_ip_window.deadline_ms) > 0;
    if (fclose(fp) == 0 && written) rename(temporary, OLED_IP_WINDOW_STATE);
    else unlink(temporary);
}

bool same_settings_stamp(const struct stat& left, const struct stat& right)
{
    return left.st_dev == right.st_dev && left.st_ino == right.st_ino &&
        left.st_size == right.st_size && left.st_mtim.tv_sec == right.st_mtim.tv_sec &&
        left.st_mtim.tv_nsec == right.st_mtim.tv_nsec;
}

// A later settings write is explicit user authority, even when it writes -1
// again. The first observation merely establishes a baseline at boot.
bool oled_settings_changed()
{
    struct stat current = {};
    const bool present = stat("/etc/nkos/oled_sleep", &current) == 0;
    pthread_mutex_lock(&oled_ip_window.mutex);
    const bool changed = oled_ip_window.settings_stamp_known &&
        (!present || !same_settings_stamp(oled_ip_window.settings_stamp, current));
    if (present) oled_ip_window.settings_stamp = current;
    oled_ip_window.settings_stamp_known = true;
    pthread_mutex_unlock(&oled_ip_window.mutex);
    return changed;
}

bool copy_ip_window_snapshot(char *eth_addr, char *wifi_addr, size_t size, bool &wifi_module)
{
    if (eth_addr == NULL || wifi_addr == NULL || size < 16U) return false;
    const uint64_t now = oled_monotonic_ms();
    pthread_mutex_lock(&oled_ip_window.mutex);
    const bool active = oled_ip_window.deadline_ms > now;
    if (active) {
        wifi_module = oled_ip_window.wifi_module;
        memcpy(eth_addr, oled_ip_window.eth_addr, sizeof(oled_ip_window.eth_addr));
        memcpy(wifi_addr, oled_ip_window.wifi_addr, sizeof(oled_ip_window.wifi_addr));
    }
    pthread_mutex_unlock(&oled_ip_window.mutex);
    return active;
}

// Sixteen 4-pixel characters fit in the PCIe panel. A maximal IPv4 address
// therefore omits only the separator, never an address digit.
void format_narrow_line(char *output, size_t size, char prefix, const char *address)
{
    if (strlen(address) >= 15U) snprintf(output, size, "%c%.15s", prefix, address);
    else snprintf(output, size, "%c:%.14s", prefix, address);
}

bool ip_window_rendered = false;

// Centred; the window lasts ten minutes at most. An address is only there
// while its interface has a link (kvm_observe_oled_ip_window), so only the
// reachable ones are shown: Ethernet, then Wi-Fi with a module, whatever the
// panel. The wide panel draws in the 8x16 font: one address alone (the
// Ethernet one of a Cube or a Lite, which have no Wi-Fi), two with E: and W:
// (sixteen characters, 128 pixels, at most). The PCIe panel draws a line in
// the 4-pixel font per address. The frame goes out every pass: OLED_ShowFrame
// writes only what changed, and all of it after a failed transfer or a clear.
void oled_ip_window_status(bool force)
{
    char eth_addr[16] = {};
    char wifi_addr[16] = {};
    bool wifi_module = false;
    if (!copy_ip_window_snapshot(eth_addr, wifi_addr, sizeof(eth_addr), wifi_module)) return;

    const bool narrow = kvm_hw_ver == 2;
    const bool wifi = wifi_module && wifi_addr[0] != 0;
    char lines[2][24] = {};
    unsigned count = 0;
    if (eth_addr[0]) format_narrow_line(lines[count++], sizeof(lines[0]), 'E', eth_addr);
    if (wifi) format_narrow_line(lines[count++], sizeof(lines[0]), 'W', wifi_addr);
    if (count < 2U && !narrow) snprintf(lines[0], sizeof(lines[0]), "%s", eth_addr[0] ? eth_addr : wifi ? wifi_addr : "--");
    if (count == 0) {
        snprintf(lines[0], sizeof(lines[0]), "--");
        count = 1;
    }

    const int width = narrow ? 64 : 128;
    const int font = narrow ? 4 : 16;
    const int line_height = narrow ? 8 : 16;
    const int text_width = int(std::max(strlen(lines[0]), strlen(lines[1]))) * (narrow ? 4 : 8);
    OledLayout layout;
    layout.narrow = narrow;
    for (unsigned i = 0; i < count; ++i) {
        OledItem item;
        item.kind = 't';
        item.font = font;
        item.x = (width - std::min(width, text_width)) / 2;
        item.y = ((narrow ? 32 : 64) - int(count) * line_height) / 2 + int(i) * line_height;
        item.text = lines[i];
        layout.items.push_back(item);
    }
    uint8_t frame[OLED_FRAME_BYTES];
    oled_layout_render(layout, OledValues(), 0, frame);
    OLED_ShowFrame(frame, width, narrow ? 4 : 8, force);
    ip_window_rendered = true;
}

} // namespace

static uint64_t oled_monotonic_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return uint64_t(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000;
}


extern kvm_sys_state_t kvm_sys_state;
extern kvm_oled_state_t kvm_oled_state;
void OLED_Display_Off(void);
void OLED_Display_Wake(void);

bool OLED_IPWindowActive(void)
{
    const uint64_t now = oled_monotonic_ms();
    pthread_mutex_lock(&oled_ip_window.mutex);
    const bool active = oled_ip_window.deadline_ms > now;
    pthread_mutex_unlock(&oled_ip_window.mutex);
    return active;
}

void oled_ip_window_observe(const char *eth_addr, const char *wifi_addr)
{
    const bool settings_changed = oled_settings_changed();
    const bool persistently_disabled = OLED_IsDisabled();
    const uint64_t now = oled_monotonic_ms();
    pthread_mutex_lock(&oled_ip_window.mutex);
    if (!oled_ip_window.restored) {
        oled_ip_window.restored = true;
        restore_ip_window(now);
    }

    const char *next_eth = eth_addr == NULL ? "" : eth_addr;
    const char *next_wifi = wifi_addr == NULL ? "" : wifi_addr;
    // Module detection runs on this worker. A live address can arrive before its next probe.
    oled_ip_window.wifi_module = kvm_sys_state.wifi_state >= 0 || next_wifi[0] != 0;
    const bool eth_changed = strcmp(next_eth, oled_ip_window.eth_addr) != 0;
    const bool wifi_changed = strcmp(next_wifi, oled_ip_window.wifi_addr) != 0;
    const bool eth_event = next_eth[0] != 0 && eth_changed;
    const bool wifi_event = next_wifi[0] != 0 && wifi_changed;
    const uint64_t previous_deadline = oled_ip_window.deadline_ms;
    snprintf(oled_ip_window.eth_addr, sizeof(oled_ip_window.eth_addr), "%s", next_eth);
    snprintf(oled_ip_window.wifi_addr, sizeof(oled_ip_window.wifi_addr), "%s", next_wifi);

    if (settings_changed || !persistently_disabled) {
        oled_ip_window.deadline_ms = 0;
    } else if ((eth_event || wifi_event) && oled_ip_window.deadline_ms <= now) {
        // Do not extend an existing window. This bounds active time under
        // DHCP renewals, address churn, or repeated carrier flaps.
        oled_ip_window.deadline_ms = now + OLED_IP_WINDOW_MS;
    }
    if (eth_changed || wifi_changed || oled_ip_window.deadline_ms != previous_deadline) save_ip_window();
    pthread_mutex_unlock(&oled_ip_window.mutex);
}

void qrcode_to_oled(QRCode *qr)
{
	char *p_oled_data;
	uint8_t begin_x = 2;
	uint8_t begin_y = 2;
	p_oled_data = (char *)malloc( 132 * sizeof(char));
	if(p_oled_data != NULL){
		// fill
		for(int i = 0; i < 132; i++){
			p_oled_data[i] = 0xFF;
		}
		// i | ; j -
		for(int i = 0; i < 29; i++){
			for(int j = 0; j < 29; j++){
				if(qrIsBlacke(qr, i, j)){
					// 敲黑点
					uint16_t data_index = ((i+begin_y)/8)*33+(j+begin_x);
					uint8_t mask = ~(0x01 << ((i+begin_y)%8));
					p_oled_data[data_index] &= mask;
				}
			}
		}
		OLED_Fill();
		OLED_ShowIMG(29, 0, p_oled_data, 33, 4);
		free(p_oled_data);
	}
}

int qrencode(char *string)
{
	// test: qrencode("WIFI:T:WPA2;S:NanoKVM;P:12345678;;");
	int errcode = QR_ERR_NONE;
	QRCode* p = qrInit(3, QR_EM_8BIT, 1, 4, &errcode);
	if (p == NULL) {
		printf("error\n");
		return -1;
	}
	if (!qrAddData(p, (const qr_byte_t*)string, strlen(string))) {
		printf("add data error\n");
		qrDestroy(p);
		return -1;
	}
	if (!qrFinalize(p)) {
		printf("finalize error\n");
		qrDestroy(p);
		return -1;
	}

	qrcode_to_oled(p);
	if(string[0] == 'W'){
		OLED_ShowStringTurn(3, 1, "WiFi", 8);
		OLED_ShowStringTurn(3, 2, "AP:", 8);
	} else if(string[0] == 'h'){
		if(string[7] == '1'){
			OLED_ShowStringTurn(3, 1, "Web:", 8);
		} else if(string[8] == 'w'){
			OLED_ShowStringTurn(3, 1, "WiKi", 8);
		}
	}
	qrDestroy(p);
	return 0;
}

// The main page's layout: the first usable of the one the web editor is
// previewing (written again while the preview runs, so a closed editor stops
// it), the saved one and the panel's built-in layout. The choice is made
// again when either file changes or the preview expires.
namespace {

const char OLED_LAYOUT_FILE[] = "/etc/nkos/oled_layout";
const char OLED_PREVIEW_FILE[] = "/run/nanokvm/oled_preview";
constexpr time_t OLED_PREVIEW_SECONDS = 15;

struct oled_layout_file_t {
    bool present = false;
    struct stat stamp = {};
};

struct oled_layout_cache_t {
    bool loaded = false;
    bool preview_fresh = false;
    oled_layout_file_t preview, saved;
    int chosen = -2;
    OledLayout layout;
};

oled_layout_cache_t oled_layout_cache;

// Whether the file changed since last seen (appeared, went, or another stamp).
bool layout_file_changed(const char *path, oled_layout_file_t *file)
{
    struct stat stamp = {};
    const bool present = stat(path, &stamp) == 0;
    const bool changed = present != file->present || (present && !same_settings_stamp(stamp, file->stamp));
    file->present = present;
    file->stamp = stamp;
    return changed;
}

bool read_layout_file(const char *path, std::string *text)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL) return false;
    char buffer[4096];
    size_t n;
    text->clear();
    while ((n = fread(buffer, 1, sizeof(buffer), fp)) > 0 && text->size() <= 65536) text->append(buffer, n);
    const bool ok = !ferror(fp) && text->size() <= 65536;
    fclose(fp);
    return ok;
}

const OledLayout &current_layout()
{
    oled_layout_cache_t &cache = oled_layout_cache;
    const bool preview_changed = layout_file_changed(OLED_PREVIEW_FILE, &cache.preview);
    const bool saved_changed = layout_file_changed(OLED_LAYOUT_FILE, &cache.saved);
    const bool preview_fresh = cache.preview.present && time(NULL) - cache.preview.stamp.st_mtime <= OLED_PREVIEW_SECONDS;
    if (cache.loaded && !preview_changed && !saved_changed && preview_fresh == cache.preview_fresh)
        return cache.layout;
    cache.loaded = true;
    cache.preview_fresh = preview_fresh;
    static const char *const paths[] = {OLED_PREVIEW_FILE, OLED_LAYOUT_FILE};
    std::string texts[2];
    const char *candidates[2] = {};
    if (preview_fresh && read_layout_file(OLED_PREVIEW_FILE, &texts[0])) candidates[0] = texts[0].c_str();
    if (cache.saved.present && read_layout_file(OLED_LAYOUT_FILE, &texts[1])) candidates[1] = texts[1].c_str();
    std::vector<std::pair<int, std::string>> errors;
    const int chosen = oled_layout_pick(candidates, 2, kvm_hw_ver == 2, &cache.layout, &errors);
    for (const auto &error : errors)
        fprintf(stderr, "OLED: %s not used: %s\n", paths[error.first], error.second.c_str());
    if (chosen != cache.chosen) fprintf(stderr, "OLED: layout %s\n", chosen < 0 ? "built in" : paths[chosen]);
    cache.chosen = chosen;
    return cache.layout;
}

std::string state_address(const uint8_t *address)
{
    const size_t length = strnlen((const char *)address, 16);
    return length ? std::string((const char *)address, length) : std::string("--");
}

void layout_values(OledValues *values)
{
    values->eth = kvm_sys_state.eth_state >= 1;
    values->wifi = kvm_sys_state.wifi_state == 1;
    values->hdmi = kvm_sys_state.hdmi_state == 1;
    values->hid = kvm_sys_state.usb_state == 1;
    values->stream = kvm_sys_state.now_fps > 0;
    values->wifi_module = kvm_sys_state.wifi_state >= 0;
    values->atx = kvm_sys_state.atx == 1;
    values->viewers = kvm_sys_state.viewers;
    values->eth_ip = state_address(kvm_sys_state.eth_addr);
    values->wifi_ip = state_address(kvm_sys_state.wifi_addr);
    values->ip = values->eth && kvm_sys_state.eth_addr[0] ? values->eth_ip
        : values->wifi && kvm_sys_state.wifi_addr[0] ? values->wifi_ip : "--";
    values->codec = kvm_sys_state.type == KVM_TYPE_MJPG ? "MJPG" : kvm_sys_state.type == KVM_TYPE_H264 ? "H264"
        : kvm_sys_state.type == KVM_TYPE_H265 ? "H265" : "VID";
    values->width = std::max<int>(kvm_sys_state.hdmi_width, 0);
    values->height = std::max<int>(kvm_sys_state.hdmi_height, 0);
    values->fps = std::max<int>(kvm_sys_state.now_fps, 0);
    char text[72] = {};
    values->hostname = gethostname(text, sizeof(text) - 1) == 0 ? text : "--";
    struct sysinfo info = {};
    const long minutes = sysinfo(&info) == 0 ? info.uptime / 60 : 0;
    if (minutes >= 24 * 60) snprintf(text, sizeof(text), "%ldd%02ldh", minutes / 1440, minutes / 60 % 24);
    else if (minutes >= 60) snprintf(text, sizeof(text), "%ldh%02ldm", minutes / 60, minutes % 60);
    else snprintf(text, sizeof(text), "%ldm", minutes);
    values->uptime = text;
    const time_t now = time(NULL);
    struct tm local = {};
    localtime_r(&now, &local);
    strftime(text, sizeof(text), "%H:%M", &local);
    values->time = text;
    strftime(text, sizeof(text), "%Y-%m-%d", &local);
    values->date = text;
}

} // namespace

// The server reads the panel and the built-in layout here, for the editor.
void oled_publish_default_layout(void)
{
    const char path[] = "/run/nanokvm/oled_default", temporary[] = "/run/nanokvm/oled_default.tmp";
    mkdir("/run/nanokvm", 0755);
    FILE *fp = fopen(temporary, "w");
    if (fp == NULL) return;
    const bool written = fputs(oled_layout_default(kvm_hw_ver == 2), fp) >= 0;
    if (fclose(fp) == 0 && written) rename(temporary, path);
    else unlink(temporary);
}

namespace {

// Drawn every pass; only the bytes that differ from the last frame go out.
// Once a minute, with the burn-in move, all of it goes out again, in case
// the display lost its RAM.
void oled_layout_status(bool force)
{
    static uint64_t moved = 0;
    static unsigned step = 0;
    const uint64_t now = oled_monotonic_ms();
    if (!moved || now - moved >= 60000U) {
        moved = now;
        ++step;
        force = true;
    }
    const OledLayout &layout = current_layout();
    OledValues values;
    layout_values(&values);
    values.page = int(now / 1000U / unsigned(layout.page_seconds) % unsigned(layout.pages));
    uint8_t frame[OLED_FRAME_BYTES];
    oled_layout_render(layout, values, step, frame);
    OLED_ShowFrame(frame, layout.narrow ? 64 : 128, layout.narrow ? 4 : 8, force);
}

} // namespace

#ifdef NKOS_PANEL_FB
// The mini-display's frame: the addresses while a switched-off display shows
// a new one, else the status or the knob's menu. Returns in how many ms the
// next frame is due.
int kvm_panel_disp(void)
{
    char eth_addr[16] = {};
    char wifi_addr[16] = {};
    bool wifi_module = false;
    if (copy_ip_window_snapshot(eth_addr, wifi_addr, sizeof(eth_addr), wifi_module)) {
        panel_addresses(eth_addr, wifi_module ? wifi_addr : "");
        return OLED_DELAY;
    }
    if (kvm_oled_state.oled_sleep_state || OLED_IsDisabled()) return OLED_DELAY;
    return panel_frame();
}
#endif

void kvm_main_ui_disp(uint8_t first_disp, uint8_t subpage_changed)
{
    if (OLED_IPWindowActive()) {
        oled_ip_window_status(first_disp || subpage_changed || !ip_window_rendered);
        return;
    }
    const bool force = first_disp || subpage_changed || ip_window_rendered;
    ip_window_rendered = false;
    if (kvm_oled_state.oled_sleep_state || OLED_IsDisabled()) return;
    oled_layout_status(force);
}

void show_text_wifi_config(char *ap_ssid)
{
	OLED_Clear();
	OLED_ShowString(0, 0, "SSID:", 8);
	OLED_ShowString_AlignRight(63, 1, "NanoKVM", 8);
	OLED_ShowString(0, 2, "PASS:", 8);
	OLED_ShowString_AlignRight(63, 3, ap_ssid, 8);
}

void show_wifi_config_ip(void)
{
	OLED_Clear();
	get_ip_addr(WiFi_IP);
	OLED_ShowString(1, 0, "Config URL", 8);
	OLED_ShowString_AlignRight(63, 1, "----------------", 4);
	// OLED_ShowString_AlignRight(63, 2, (char*)kvm_sys_state.wifi_addr, 4);
	static char wifi_addr_with_path[30];
	static char wifi_addr_with_key[30];
	sprintf(wifi_addr_with_path, "%s/#/", kvm_sys_state.wifi_addr);
	sprintf(wifi_addr_with_key, "WIFI?P=%s", kvm_sys_state.wifi_ap_pass);
	OLED_ShowString_AlignRight(63, 2, wifi_addr_with_path, 4);
	OLED_ShowString_AlignRight(63, 3, wifi_addr_with_key, 4);
}

void show_wifi_config_QR(void)
{
	static char cmd[70];
	OLED_Clear();
	get_ip_addr(WiFi_IP);
	sprintf(cmd, "http://%s/#/WIFI?P=%s", kvm_sys_state.wifi_addr, kvm_sys_state.wifi_ap_pass);
	qrencode(cmd);
}

void show_wifi_starting(void)
{
	OLED_Clear();
	OLED_ShowString(0, 1, "WiFi AP is", 8);
	OLED_ShowString(0, 2, "Starting..", 8);
}

void show_wifi_connecting(void)
{
	OLED_Clear();
	OLED_ShowString(0, 1, "WiFi", 8);
	OLED_ShowString(0, 2, "Connect...", 8);
}

void kvm_wifi_config_ui_disp(uint8_t first_disp, uint8_t subpage_changed)
{
	static char cmd[70];
	// printf("[kvmd]kvm_wifi_config_ui_disp %d | %d\n", first_disp, subpage_changed);
	if(first_disp) kvm_start_wifi_config_process(); // 略有不妥,就这样吧
	if(first_disp || subpage_changed){
		switch(kvm_oled_state.sub_page){
			case 0: // wifi ap is starting
				show_wifi_starting();
				break;
			case 1: // QRcode
				sprintf(cmd, "WIFI:T:WPA2;S:NanoKVM;P:%s;;", kvm_sys_state.wifi_ap_pass);
				qrencode(cmd);
				break;
			case 2: // Textcode
				show_text_wifi_config(kvm_sys_state.wifi_ap_pass);
				break;
			case 3: // open IP with QR Code
				show_wifi_config_QR();
				break;
			case 4: // open IP
				show_wifi_config_ip();
				break;
			case 5: // Connecting...
				show_wifi_connecting();
				break;
		}
	}
	// switch(show_which_page())
}

// Input threads ask for a wake here; the OLED thread takes the request and
// restarts the sleep time itself, so the timestamp has one writer and is
// never later than the time it is compared with.
static std::atomic<bool> wake_requested{false};

void oled_auto_sleep_time_update(void)
{
	wake_requested.store(true, std::memory_order_relaxed);
}

static void oled_set_sleep_state(uint8_t sleeping)
{
	if(kvm_oled_state.oled_sleep_state == sleeping){
		return;
	}

	if(sleeping){
		OLED_Clear();
		OLED_Display_Off();
#ifdef NKOS_PANEL_FB
		panel_asleep();
#endif
	} else {
		OLED_Display_On();
	}
	kvm_oled_state.oled_sleep_state = sleeping;
}

void oled_auto_sleep(void)
{
    static int previous = -2;
    int duration = 0;
    FILE *fp = fopen("/etc/nkos/oled_sleep", "r");
    if (fp) {
        char text[16] = {};
        if (fgets(text, sizeof(text), fp)) duration = atoi(text);
        fclose(fp);
    }
    if (wake_requested.exchange(false, std::memory_order_relaxed) || duration != previous) {
        previous = duration;
        kvm_oled_state.oled_sleep_start = oled_monotonic_ms();
    }
    const bool ip_window_active = OLED_IPWindowActive();
    bool sleeping = duration == -1 && !ip_window_active;
    if (!sleeping && kvm_sys_state.page == 0 && duration >= OLED_SLEEP_DELAY_MIN) {
        sleeping = oled_monotonic_ms() - kvm_oled_state.oled_sleep_start >= uint64_t(duration) * 1000;
    }
    oled_set_sleep_state(sleeping);
    if (kvm_sys_state.page == 0) kvm_sys_state.sub_page = sleeping ? 1 : 0;
}

void kvm_oled_splash(void)
{
    if (access("/run/nanokvm/atx", F_OK) == 0) return;  // a restart, not a boot
#ifndef NKOS_PANEL_FB
    const bool narrow = kvm_hw_ver == 2;
    OledLayout layout;
    oled_layout_parse(oled_layout_splash(narrow), &layout, nullptr);
    uint8_t frame[OLED_FRAME_BYTES];
    oled_layout_render(layout, OledValues(), 0, frame);
    OLED_ShowFrame(frame, narrow ? 64 : 128, narrow ? 4 : 8, true);
    OLED_Display_Wake();
#endif
    const uint64_t until = oled_monotonic_ms() + 120000U;
    while (kvm_sys_state.oled_thread_running && access("/run/nanokvm/atx", F_OK) != 0 && oled_monotonic_ms() < until)
        kvms::sleep_ms(250);
    if (OLED_IsDisabled() && !OLED_IPWindowActive()) OLED_Display_Off();
}
