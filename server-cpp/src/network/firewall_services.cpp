#include "network/firewall_services.hpp"

#include "bmc/config.hpp"
#include "common/process.hpp"
#include "config/config.hpp"
#include "http/server.hpp"
#include "network/util.hpp"
#include "system/computer_log.hpp"

#include <charconv>
#include <set>
#include <sstream>
#include <unistd.h>

namespace nkos::network {
namespace {

bool listen_port(std::string_view text, int &port)
{
	auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), port);
	return error == std::errc{} && end == text.data() + text.size() && port > 0 && port <= 65535;
}

struct Ports {
	const config::Config &web = config::get();
	const config::Port staged = http::staged_web_ports();
	int rtsp = 0, vnc = 0, ipmi = 0;
	const system::computer_log::Access computer_log = system::computer_log::access();
};

// The port of a service's settings file ({"enabled","port"}); 0 when it is off.
int service_port(const char *file, int default_port)
{
	auto saved = read_file(file);
	if (!saved) return 0;
	auto object = parse_json_whole(*saved);
	bool enabled = false;
	int port = default_port;
	if (object && object->kind == JValue::Kind::object)
		for (const auto &[name, val] : object->members) {
			if (name == "enabled" && val.kind == JValue::Kind::boolean) enabled = val.flag;
			if (name == "port" && val.kind == JValue::Kind::number && !listen_port(val.text, port)) port = default_port;
		}
	return enabled ? port : 0;
}

Ports app_ports()
{
	Ports ports;
	ports.rtsp = service_port("/etc/nkos/rtsp.json", 8554);
	ports.vnc = service_port("/etc/nkos/vnc.json", 5900);
	std::string error;
	auto bmc = nkos::bmc::load(nkos::bmc::config_path, error);
	if (error.empty() && bmc.ipmi) ports.ipmi = static_cast<int>(bmc.ipmi_port);
	return ports;
}

std::string identify(std::string_view owners, const std::string &protocol, int port, const Ports &ports)
{
	for (size_t pos = 0; (pos = owners.find(",pid=", pos)) != std::string_view::npos;) {
		pos += 5;
		int pid = 0;
		auto [end, error] = std::from_chars(owners.data() + pos, owners.data() + owners.size(), pid);
		if (error != std::errc{} || pid <= 0 || end == owners.data() + owners.size() || *end != ',') continue;
		if (pid == ::getpid()) {
			if (protocol == "tcp" && (port == ports.web.port.http || port == ports.staged.http)) return "http";
			if (protocol == "tcp" && ((ports.web.proto == "https" && port == ports.web.port.https) ||
			                          port == ports.staged.https)) return "https";
			if (protocol == "tcp" && port == ports.rtsp) return "rtsp";
			if (protocol == "tcp" && port == ports.vnc) return "vnc";
			if (protocol == "udp" && port == ports.ipmi) return "ipmi";
			if (protocol == "udp" && port == ports.computer_log.port) return "computer-log";
			if (protocol == "udp" && port == 1900) return "ssdp";
			continue;
		}
		auto exe = eval_symlinks("/proc/" + std::to_string(pid) + "/exe");
		if (!exe) continue;
		if (protocol == "tcp" && *exe == "/usr/sbin/sshd") return "ssh";
		if (protocol == "udp" && port == 5353 && *exe == "/usr/sbin/avahi-daemon") return "mdns";
		if (protocol == "udp" && *exe == "/usr/sbin/snmpd") return "snmp";
		if (protocol == "tcp" && *exe == "/usr/sbin/openvpn") return "openvpn";
	}
	return {};
}

} // namespace

std::optional<std::vector<FirewallListener>> firewall_listeners()
{
	auto ports = app_ports();
	std::set<FirewallListener> found;
	for (int family : {4, 6}) {
		auto snapshot = process::run({"ss", family == 4 ? "-4" : "-6", "-H", "-elnptu"},
		                             {.timeout = std::chrono::seconds(1)});
		if (!snapshot.ok()) return std::nullopt;
		std::istringstream input(snapshot.output);
		for (std::string line; std::getline(input, line);) {
			std::istringstream fields(line);
			std::string proto, state, rx, tx, local, remote, host, port_text;
			int port = 0;
			if (!(fields >> proto >> state >> rx >> tx >> local >> remote) ||
			    (proto != "tcp" && proto != "udp") || !split_host_port(local, host, port_text) ||
			    !listen_port(port_text, port)) continue;

			std::string destination;
			if (host != "*") {
				auto addr = parse_addr(host);
				if (!addr || addr->unmap().loopback() || !addr->zone.empty()) continue;
				if (!addr->unspecified()) destination = addr->unmap().str();
			}
			std::string owners;
			std::getline(fields, owners);
			auto service = identify(owners, proto, port, ports);
			if (service.empty()) continue;
			std::vector<std::string> sources;
			if (service == "computer-log") {
				sources = ports.computer_log.senders;
				if (ports.computer_log.usb) sources.emplace_back("usb0");
				if (sources.empty()) continue;  // nobody is heard
			}
			const int bind_family = destination.find(':') != std::string::npos ? 6 : destination.empty() ? family : 4;
			found.insert({service, proto, destination, port, bind_family, sources});
			// ss does not say it of UDP, as the kernels have no CONFIG_INET_UDP_DIAG: then it takes both, as the server's do.
			if (family == 6 && destination.empty() && line.find(" v6only:1") == std::string::npos)
				found.insert({service, proto, "", port, 4, sources});
		}
	}
	return std::vector<FirewallListener>(found.begin(), found.end());
}

} // namespace nkos::network
