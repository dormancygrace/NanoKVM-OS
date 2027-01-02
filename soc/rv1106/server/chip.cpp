#include "chip.hpp"

#include "common/fs.hpp"
#include "video/screen.hpp"

namespace nkos::soc {

std::string board_id()
{
	// Strings that end in a zero byte, the board's own first.
	const auto compatible = fs::read_file("/sys/firmware/devicetree/base/compatible").value_or("");
	if (compatible.starts_with("luckfox,picokvm-lite")) return "picokvm-lite";
	return {};
}

bool standard_root(const std::string &source, const std::string &type)
{
	// The kernel mounts it, without an initramfs, under this name.
	return source == "/dev/root" && type == "f2fs";
}

// The capture's and the encoder's buffers come from the CMA region of the kernel's configuration.
std::optional<video::VideoPool> video_pool() { return video::VideoPool{.dedicated = true}; }

// The TC358743 takes any profile from RAM: none of the receivers with a flash of their own.
std::string hdmi_receiver() { return ""; }

} // namespace nkos::soc
