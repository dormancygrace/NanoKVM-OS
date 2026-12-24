#include "chip.hpp"

#include "video/screen.hpp"

namespace nkos::soc {

std::string board_id() { return "virtual"; }
bool standard_root(const std::string &, const std::string &) { return false; }
std::optional<video::VideoPool> video_pool() { return video::VideoPool{.dedicated = true}; }
std::string hdmi_receiver() { return ""; }

} // namespace nkos::soc
