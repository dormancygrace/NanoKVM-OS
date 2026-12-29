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
	// 1680x1050: within every receiver's pixel clock and the default video memory.
	const auto [width, height] = size(1050);
	CHECK(valid_profile(1050) && width == 1680 && height == 1050);
	CHECK(pool_need(1050).empty());
	const std::vector<int> wsxga{60, 50, 30};
	for (const auto &hw : {pro, pro_d, Hardware{"pcie", "ux"}, Hardware{"beta", "d"}})
		CHECK(monitor_rates(hw, 1050) == wsxga);
	CHECK(monitor_rates(cube, 1050) == std::vector<int>{60});
	CHECK(wider_rates_for(Hardware{"pro", "c"}, 1050).empty());
	CHECK(profile_path_at(pro, "/edid", 1050, 30, available) == "/edid/NanoKVM-monitor-1680x1050-30.bin");
	CHECK(profile_path_at(cube, "/edid", 1050, 30, available) == "/edid/NanoKVM-monitor-1680x1050-60.bin");
	return finish("edid_profiles");
}
