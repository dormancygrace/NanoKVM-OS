#include "system/live_status.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "bmc/config.hpp"
#include "input/hid.hpp"
#include "input/media_keys.hpp"
#include "system/atx.hpp"
#include "system/failsafe.hpp"
#include "system/gpio.hpp"
#include "system/hardware.hpp"
#include "usb/agent.hpp"
#include "usb/composition.hpp"
#include "video/hdmi.hpp"
#include "video/audio.hpp"
#include "common/arch.hpp"

#include <format>
#include <sys/stat.h>

namespace nkos::system {

namespace {

// The optional USB speaker function exists (subscribing never changes the composition).
bool audio_enabled()
{
	struct stat st{};
	return ::lstat("/sys/kernel/config/usb_gadget/g0/configs/c.1/uac1.audio0", &st) == 0 && S_ISLNK(st.st_mode);
}

} // namespace

// The states the remote desktop page watches, in one poll instead of five; each field has the payload of its own
// endpoint. The USB composition is included for administrators only, like GET /api/vm/device/virtual.
void add_live_status_route(http::Router &router)
{
	router.add("GET", "/api/vm/live-status", auth::guarded([](http::Request &req, http::Response &res) {
		bool admin = req.auth && req.auth->role == "admin";
		bool atx_on = atx::enabled(), leds_on = atx::leds_enabled();
		std::string gpio = "null";
		const char *power_on = "null";
		if (leds_on) {
			if (auto leds = gpio::current_leds()) {
				gpio = std::format(R"({{"pwr":{},"hdd":{}}})", leds->power, leds->hdd);
				// The raw pin also reads low on a disconnected header.
				if (!hardware().gpio_power_led.empty() && bmc::power_led_connected(bmc::config_path))
					power_on = leds->power ? "true" : "false";
			}
		}
		auto f = input::hid::input_functions();
		// backend and horizontalWheel: what the menus leave out while a CH9329 carries the input.
		auto caps = input::hid::capabilities();
		std::string input_json = std::format(R"({{"absolute":{},"available":{},"keyboard":{},"relative":{},"backend":"{}","horizontalWheel":{}}})",
		                                f.absolute, f.keyboard || f.relative || f.absolute, f.keyboard, f.relative, caps.backend, caps.pan);
		// hdmiCard: the receiver's capture card exists, so the setting is offered; hdmi: it can be listened to;
		// hdmiSignal: the source sends audio.
		bool hdmi_card = std::string_view(alpine_arch) == "aarch64" && video::audio::hdmi_present();
		bool hdmi_on = hdmi_card && video::audio::hdmi_allowed();
		std::string audio = std::format(R"({{"audio":{},"hdmi":{},"hdmiCard":{},"hdmiSignal":{},"bitrate":192000,"complexity":3}})",
		                                audio_enabled(), hdmi_on, hdmi_card, hdmi_on && video::audio::hdmi_source_rate().has_value());
		std::string data = std::format(R"({{"recovery":{},"hdmi":{},"gpio":{},"input":{},"hostOs":{},"audio":{},"usb":{},"atx":{},"atxLeds":{},"powerOn":{},"agent":{}}})",
		                               failsafe::status_json(), video::hdmi::state_json(), gpio, input_json,
		                               api::quote(input::media::host_os_name(input::media::host_os())), audio,
		                               admin ? usb::state_json() : "null", atx_on, leds_on, power_on, usb::agent::status_json());
		api::send(res, 0, "success", data);
	}, auth::viewer_guard()));
}

} // namespace nkos::system
