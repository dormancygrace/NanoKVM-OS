// The manager's own side in Redfish: its network interfaces and services, and the serial port of Serial over LAN.
#include "bmc/redfish_parts.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cstring>
#include <net/if.h>
#include <sstream>
#include <unistd.h>

namespace nkos::bmc::redfish {

namespace {

std::string host_name()
{
	char name[256] = {};
	return ::gethostname(name, sizeof name - 1) == 0 ? name : "";
}

// The interfaces to show: a network port, or a VLAN with an address; not the USB network, which leads to the managed
// computer.
bool shown(const network::Interface &i)
{
	if (i.hwaddr.empty() || (i.flags & IFF_LOOPBACK) || i.name == "usb0") return false;
	return !i.addrs.empty() || ::access(("/sys/class/net/" + i.name + "/device").c_str(), F_OK) == 0;
}

std::string mac_address(const std::string &raw)
{
	const std::string hex = network::hex_encode(raw);
	std::string out;
	for (std::size_t k = 0; k < hex.size(); k += 2) out += (k ? ":" : "") + hex.substr(k, 2);
	return out;
}

// The default gateway of an interface from the kernel's IPv4 routes, "" without one.
std::string gateway(const std::string &interface)
{
	std::istringstream routes(network::read_file("/proc/net/route").value_or(""));
	std::string line;
	while (std::getline(routes, line)) {
		std::istringstream fields(line);
		std::string name, destination, via;
		if (!(fields >> name >> destination >> via) || name != interface || destination != "00000000") continue;
		in_addr a{};
		a.s_addr = static_cast<in_addr_t>(std::strtoul(via.c_str(), nullptr, 16));  // the raw word, as the kernel prints it
		char text[INET_ADDRSTRLEN] = {};
		if (a.s_addr) return ::inet_ntop(AF_INET, &a, text, sizeof text);
	}
	return {};
}

Json ethernet(const network::Interface &i)
{
	const bool up = i.flags & IFF_UP, link = i.flags & IFF_RUNNING;
	Json v4 = Json::array(), v6 = Json::array();
	const std::string via = gateway(i.name);
	for (const auto &a : i.addrs) {
		const std::string text = a.str(), address = text.substr(0, text.find('/'));
		if (a.v4) {
			Json entry = Json::object({{"Address", address}, {"SubnetMask", a.mask_str()}});
			if (!via.empty()) entry["Gateway"] = via;
			v4.items.push_back(std::move(entry));
		} else {
			v6.items.push_back(Json::object({{"Address", address}, {"PrefixLength", a.prefix_len}}));
		}
	}
	Json out = Json::object({
		{"@odata.id", ethernet_path + "/" + i.name},
		{"@odata.type", "#EthernetInterface.v1_9_0.EthernetInterface"},
		{"Id", i.name},
		{"Name", "Network interface " + i.name},
		{"InterfaceEnabled", up},
		{"LinkStatus", link ? "LinkUp" : "LinkDown"},
		{"MACAddress", mac_address(i.hwaddr)},
		{"HostName", host_name()},
		{"IPv4Addresses", v4},
		{"IPv6Addresses", v6},
		{"Status", Json::object({{"State", up ? "Enabled" : "Disabled"}, {"Health", "OK"}})},
	});
	// Wi-Fi and an unplugged port have no speed.
	if (auto speed = network::atoi(network::trim_space(network::read_file("/sys/class/net/" + i.name + "/speed").value_or("")));
	    speed && *speed > 0)
		out["SpeedMbps"] = static_cast<std::int64_t>(*speed);
	return out;
}

} // namespace

bool Handler::manager_route(const Request &r, Response &w, const std::string &at)
{
	const Config &c = info_.settings;
	if (at == ethernet_path) {
		get(r, w, [&] {
			std::vector<std::string> members;
			for (const auto &i : interfaces())
				if (shown(i)) members.push_back(ethernet_path + "/" + i.name);
			return collection(ethernet_path, "#EthernetInterfaceCollection.EthernetInterfaceCollection", "Network interfaces", members)
			    .str();
		});
	} else if (at.starts_with(ethernet_path + "/")) {
		const auto all = interfaces();
		const auto found = std::ranges::find_if(all, [&](const auto &i) { return shown(i) && ethernet_path + "/" + i.name == at; });
		if (found == all.end()) return false;
		get(r, w, [&] { return ethernet(*found).str(); });
	} else if (at == protocol_path) {
		get(r, w, [&] {
			auto protocol = [](bool on, long long port) {
				return Json::object({{"ProtocolEnabled", on}, {"Port", static_cast<std::int64_t>(port)}});
			};
			return Json::object({{"@odata.id", protocol_path},
			                     {"@odata.type", "#ManagerNetworkProtocol.v1_9_0.ManagerNetworkProtocol"},
			                     {"Id", "NetworkProtocol"},
			                     {"Name", "Network services"},
			                     {"HostName", host_name()},
			                     {"HTTP", protocol(true, info_.http_port)},  // with TLS it only redirects
			                     {"HTTPS", protocol(info_.tls, info_.https_port)},
			                     {"IPMI", protocol(c.ipmi, c.ipmi_port)},
			                     {"SSDP", protocol(c.discovery, 1900)},
			                     {"Status", Json::object({{"State", "Enabled"}, {"Health", "OK"}})}})
			    .str();
		});
	} else if (at == serial_path) {
		get(r, w, [] {
			return collection(serial_path, "#SerialInterfaceCollection.SerialInterfaceCollection", "Serial interfaces", {serial_path + "/1"})
			    .str();
		});
	} else if (at == serial_path + "/1") {
		get(r, w, [&] {
			return Json::object({{"@odata.id", at},
			                     {"@odata.type", "#SerialInterface.v1_1_8.SerialInterface"},
			                     {"Id", "1"},
			                     {"Name", c.sol_port},
			                     {"Description", "The port of the host's serial console for IPMI Serial over LAN"},
			                     {"InterfaceEnabled", c.ipmi && c.sol},
			                     {"BitRate", std::to_string(c.sol_baud)},
			                     {"DataBits", "8"},
			                     {"Parity", "None"},
			                     {"StopBits", "1"},
			                     {"FlowControl", "None"}})
			    .str();
		});
	} else {
		return false;
	}
	return true;
}

} // namespace nkos::bmc::redfish
