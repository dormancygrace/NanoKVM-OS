// The computer's report (usb/host_sensors_core.cpp): it comes from the managed computer, which is not trusted, over
// a public address of the USB network. What is kept of it reaches the overview, Redfish and the MCP tools, so every
// text is bounded and printable, every number is in range, and a part that is not what it claims rejects the report.
#include "check.hpp"
#include "usb/host_sensors_core.hpp"

#include <string>

using namespace nkos::usb;

namespace {

const std::string head = R"({"v":1,"host":"srv-b","os":"Debian 13","agent":"nanokvm-sensors/1.1.0 linux","interval":5)";

bool parses(const std::string &text, sensors::Report &r, std::string &error) { return sensors::parse(text, r, error); }

void test_system()
{
	sensors::Report r;
	std::string error;
	// An older agent sends no description: the report is the readings alone.
	const std::string plain = head + R"(,"sensors":[{"hw":"cpu","type":"cpu","name":"Core","kind":"temperature","value":51.5}]})";
	CHECK(parses(plain, r, error), error);
	CHECK(r.system.empty());
	CHECK(sensors::report_json(r).find("\"system\"") == std::string::npos);

	const std::string full = head + R"(,"system":{"vendor":"Supermicro","model":"X13SAE-F","serial":" S1 ","bios":"3.1, 03/12/2026",)"
	                                R"("cpu":"Xeon E-2488","arch":"x86_64","cores":8,"threads":16,"memory":67108864000,"uptime":3567600,)"
	                                R"("addresses":["192.168.10.31","fd00::31"],"later":"a part this server does not know"},"sensors":[]})";
	CHECK(parses(full, r, error), error);
	CHECK(r.system.vendor == "Supermicro" && r.system.model == "X13SAE-F" && r.system.serial == "S1");
	CHECK(r.system.cores == 8 && r.system.threads == 16 && r.system.memory == 67108864000 && r.system.uptime == 3567600);
	CHECK(r.system.addresses.size() == 2);
	std::string json = sensors::report_json(r);
	const std::string kept = R"("system":{"vendor":"Supermicro","model":"X13SAE-F","serial":"S1","bios":"3.1, 03/12/2026",)"
	                         R"("cpu":"Xeon E-2488","arch":"x86_64","cores":8,"threads":16,"memory":67108864000,"uptime":3567600,)"
	                         R"("addresses":["192.168.10.31","fd00::31"]})";
	CHECK(json.find(kept) != std::string::npos, json);
	// What is written is a report again.
	sensors::Report again;
	CHECK(parses(json, again, error), error);
	CHECK(sensors::report_json(again) == json);

	// A description that is not what it claims rejects the whole report.
	const char *bad[] = {
		R"("system":{"model":"a\u0007bell"})",
		R"("system":{"serial":")" "0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456" R"("})",
		R"("system":{"cores":-1})",
		R"("system":{"threads":70000})",
		R"("system":{"memory":-5})",
		R"("system":{"uptime":99999999999})",
		R"("system":{"addresses":["not an address"]})",
		R"("system":{"addresses":["10.0.0.1\u0000extra"]})",
		R"("system":{"addresses":["<script>"]})",
		R"("system":{"addresses":["10.0.0.1","10.0.0.2","10.0.0.3","10.0.0.4","10.0.0.5","10.0.0.6","10.0.0.7","10.0.0.8","10.0.0.9",)"
		R"("10.0.0.10","10.0.0.11","10.0.0.12","10.0.0.13","10.0.0.14","10.0.0.15","10.0.0.16","10.0.0.17"]})",
		R"("system":{"cores":"eight"})",
		R"("system":"a text")",
	};
	for (const char *part : bad) {
		error.clear();
		const std::string text = head + "," + part + ",\"sensors\":[]}";
		CHECK(!parses(text, r, error), part);
		CHECK(!error.empty(), part);
	}
}

void test_view()
{
	sensors::View v;
	std::string error;
	const std::string old = R"({"overrides":{"cpu\tCPU\ttemperature\tCore":false}})";
	CHECK(sensors::parse_view(old, v, error), error);
	CHECK(v.pinned.empty());
	const std::string written = R"({"overrides":{"cpu\tCPU\ttemperature\tCore":false},"pinned":[]})";
	CHECK(sensors::view_json(v) == written, sensors::view_json(v));
	const std::string chosen = R"({"overrides":{},"pinned":["cpu\tCPU\ttemperature\tCore","other\tsrv\tload\tProcessor load"]})";
	CHECK(sensors::parse_view(chosen, v, error), error);
	CHECK(v.pinned.size() == 2 && v.pinned[1] == "other\tsrv\tload\tProcessor load");
	sensors::View again;
	CHECK(sensors::parse_view(sensors::view_json(v), again, error), error);
	CHECK(again.pinned == v.pinned);
	const std::string wrong = R"({"pinned":["not a key"]})";
	CHECK(!sensors::parse_view(wrong, v, error));
	std::string many = R"({"pinned":[)";
	for (std::size_t i = 0; i <= sensors::max_pinned; i++) many += std::string(i ? "," : "") + R"("a\tb\tc\t)" + std::to_string(i) + "\"";
	CHECK(!sensors::parse_view(many + "]}", v, error));
}

} // namespace

int main()
{
	test_system();
	test_view();
	return finish("host_sensors_test");
}
