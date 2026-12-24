#include "chip.hpp"

#include "system/hardware.hpp"
#include "video/screen.hpp"

namespace nkos::soc {

system::Hardware detect_hardware() { return {}; }
std::string device_model() { return "Virtual"; }
std::string port_power() { return "none"; }
bool standard_root(const std::string &, const std::string &) { return false; }
std::optional<video::VideoPool> video_pool() { return video::VideoPool{.dedicated = true}; }
std::string monitor_board() { return ""; }
std::string hdmi_receiver() { return ""; }

} // namespace nkos::soc
