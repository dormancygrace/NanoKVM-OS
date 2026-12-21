#include <cstdio>

#include "check.hpp"
#include "network/internal.hpp"

using namespace nkos::network;

int main()
{
	const std::string scan = R"(BSS 02:00:00:00:00:01(on wlan0)
	freq: 2412.0
	signal: -68.00 dBm
	capability: ESS Privacy
	SSID: first
	BSS Load:
	WPA: * Version: 1
		 * Authentication suites: PSK
	RSN: * Version: 1
		 * Authentication suites: PSK
BSS 02:00:00:00:00:02 (on wlan0) -- associated
	freq: 5180
	signal: -76.00 dBm
	capability: ESS Privacy
	BSS Load:
	SSID: second
	RSN: * Version: 1
		BSS Color: 17
		 * Authentication suites: PSK SAE
BSS 02:00:00:00:00:03(on wlan0)
	freq: 2437
	SSID: third
	capability: ESS Privacy
	BSS Load:
	RSN: * Version: 1
		 * Authentication suites: IEEE 802.1X
BSS 02:00:00:00:00:04(on wlan0)
	freq: 2462
	SSID: fourth
	BSS Load:
)";
	auto all = parse_scan(scan, "all");
	CHECK(all.size() == 4);
	if (all.size() == 4) {
		CHECK(all[0].ssid == "first" && all[0].security == "wpa-wpa2");
		CHECK(all[0].bssid == "02:00:00:00:00:01" && all[0].signal == -68);
		CHECK(all[1].ssid == "second" && all[1].security == "wpa2-wpa3");
		CHECK(all[1].bssid == "02:00:00:00:00:02" && all[1].band == "5");
		CHECK(all[2].security == "unsupported");
		CHECK(all[3].security == "open");
	}
	CHECK(parse_scan(scan, "2.4").size() == 3);
	CHECK(parse_scan(scan, "5").size() == 1);

	std::string crowded;
	for (unsigned i = 0; i < 128; ++i) {
		char address[18];
		std::snprintf(address, sizeof(address), "02:00:00:00:00:%02x", i);
		crowded += std::string("BSS ") + address +
			"(on wlan0)\n\tfreq: 2412\n\tBSS Load:\n\tSSID: net" + std::to_string(i) + "\n";
	}
	CHECK(parse_scan(crowded, "all").size() == 128);
	crowded += "BSS 02:00:00:00:01:00(on wlan0)\n\tfreq: 2412\n\tsignal: -45 dBm\n\tSSID: net0\n";
	auto deduplicated = parse_scan(crowded, "all");
	CHECK(deduplicated.size() == 128);
	CHECK(!deduplicated.empty() && deduplicated.front().bssid == "02:00:00:00:01:00");
	return finish("wifi_scan");
}
