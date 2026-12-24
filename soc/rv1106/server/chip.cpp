#include "chip.hpp"

#include "common/fs.hpp"
#include "video/screen.hpp"

namespace nkos::soc {

// The board file the boot loader gave to the kernel.
std::string board_id()
{
	const auto compatible = fs::read_file("/proc/device-tree/compatible").value_or("");
	return compatible.contains("luckfox,picokvm-lite") ? "picokvm-lite" : "";
}

// Standby has not met this board: the root stays on the card.
bool standard_root(const std::string &, const std::string &) { return false; }

// The capture and the encoder allocate from the kernel's CMA, sized for the receiver's largest input.
std::optional<video::VideoPool> video_pool() { return video::VideoPool{.dedicated = true}; }

// The TC358743 has one profile, in RAM (rootfs/nanokvm_update_edid.c); the profile sets are for the LT6911 family.
std::string hdmi_receiver() { return ""; }

} // namespace nkos::soc
