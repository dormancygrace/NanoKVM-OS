#include "check.hpp"
#include "video/edid_profiles.hpp"

using namespace nkos::video::edid;

int main()
{
	const Hardware pro{"pro", "ux"};
	CHECK(pro.profile_supported());
	CHECK(pro.high_refresh());
	CHECK(!pro.power_cycle());
	CHECK(!pro.checked_once());
	const Hardware pro_d{"pro", "d"};
	CHECK(pro_d.profile_supported());
	CHECK(pro_d.high_refresh());
	CHECK(!pro_d.power_cycle());
	CHECK(!pro_d.checked_once());
	for (auto chip : {"", "c", "ue"}) {
		Hardware unknown{"pro", chip};
		CHECK(!unknown.profile_supported());
	}
	auto available = [](const std::string &) { return true; };
	auto missing = [](const std::string &) { return false; };
	CHECK(profile_path_at(pro, "/edid", 2160, 60, available) == "/edid/NanoKVM-monitor-2160-30.bin");
	CHECK(profile_path_at(pro, "/edid", 1440, 50, available) == "/edid/NanoKVM-monitor-1440-50.bin");
	CHECK(profile_path_at(pro, "/edid", 2160, 30, missing) == "/edid/NanoKVM-monitor-2160.bin");
	for (auto height : {0, 1080}) {
		CHECK(profile_path_at(pro, "/edid", height, 120, available) == "/edid/NanoKVM-monitor-1080-120.bin");
		CHECK(profile_path_at(pro_d, "/edid", height, 120, available) == "/edid/NanoKVM-monitor-1080-120.bin");
	}
	for (auto height : {0, 720, 1080, 1440, 2160, 3440}) {
		CHECK(monitor_rates(pro_d, height) == monitor_rates(pro, height));
		for (int fps : {30, 50, 60, 90, 120})
			CHECK(profile_path_at(pro_d, "/edid", height, fps, available) ==
			      profile_path_at(pro, "/edid", height, fps, available));
	}
	for (auto chip : {"ux", "d"})
		CHECK(profile_path_at(Hardware{"pcie", chip}, "/edid", 1080, 120, available) ==
		      "/edid/NanoKVM-monitor-1080-90.bin");
	const Hardware cube{"alpha", "c"};
	CHECK(cube.power_cycle());
	CHECK(!cube.high_refresh());
	CHECK(profile_path_at(cube, "/edid", 1080, 60, available) == cube_profile_path("/edid", 1080));
	CHECK(pool_need(1050).empty());
	CHECK(profile_path_at(pro, "/edid", 1050, 30, available) == "/edid/NanoKVM-monitor-1680x1050-30.bin");
	CHECK(profile_path_at(cube, "/edid", 1050, 30, available) == "/edid/NanoKVM-monitor-1680x1050-60.bin");
	// Every portrait profile turns a landscape one; the ids of the 16:10 and 21:9 ones are their widths.
	for (auto &[id, p] : portraits) {
		bool turned = p.size.aspect == std::string("16:9") && resolution_map.at(p.size.width) == p.size.height;
		for (auto &[key, s] : wider) turned |= s.width == p.size.height && s.height == p.size.width && s.aspect == std::string(p.size.aspect);
		CHECK(turned);
		CHECK(id == (p.size.aspect == std::string("16:9") ? p.size.height : p.size.width));
	}
	CHECK(portrait_profile_path_at(pro, "/edid", 1200, 60) == "/edid/NanoKVM-portrait-1200x1920-60.bin");
	CHECK(portrait_profile_path_at(cube, "/edid", 1440, 30) == "/edid/NanoKVM-portrait-1440x3440-40.bin");
	CHECK(pool_need(1200, 1920) == "qhd" && pool_need(1600, 2560) == "uhd" && pool_need(1440, 3440) == "uhd");
	// The Pro takes at most 2160 lines.
	CHECK(board_takes(pro, 1200, 1920) && !board_takes(pro, 1440, 2560) && !board_takes(pro, 1050, 1680));
	CHECK(wider_rates_for(pro, 2880).empty() && !wider_rates_for({"beta", "ux"}, 2880).empty());
	return finish("edid_profiles");
}
