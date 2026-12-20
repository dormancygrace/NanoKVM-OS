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
	for (auto chip : {"", "c", "d", "ue"}) {
		Hardware unknown{"pro", chip};
		CHECK(!unknown.profile_supported());
	}
	auto available = [](const std::string &) { return true; };
	auto missing = [](const std::string &) { return false; };
	CHECK(profile_path_at(pro, "/edid", 2160, 60, available) == "/edid/NanoKVM-monitor-2160-30.bin");
	CHECK(profile_path_at(pro, "/edid", 1440, 50, available) == "/edid/NanoKVM-monitor-1440-50.bin");
	CHECK(profile_path_at(pro, "/edid", 2160, 30, missing) == "/edid/NanoKVM-monitor-2160.bin");
	const Hardware cube{"alpha", "c"};
	CHECK(cube.power_cycle());
	CHECK(!cube.high_refresh());
	CHECK(profile_path_at(cube, "/edid", 1080, 60, available) == cube_profile_path("/edid", 1080));
	return finish("edid_profiles");
}
