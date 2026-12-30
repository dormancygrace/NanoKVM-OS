#pragma once

#include <algorithm>
#include <charconv>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <strings.h>
#include <vector>

namespace nkos::system {

// Serializes changes to sshd settings and its OpenRC service. Take this before
// acquiring an authorized_keys directory lock when both are needed.
inline std::mutex ssh_service_mutex;

// The one port in the output of `sshd -G`; nullopt when there is none or
// several. OpenSSH 10.4 and later print "Port 22", earlier versions "port 22".
inline std::optional<int> single_ssh_port(const std::string &output)
{
	std::istringstream lines(output);
	std::optional<int> port;
	std::vector<int> listen_ports;
	for (std::string line; std::getline(lines, line);) {
		const auto space = line.find(' ');
		if (space == std::string::npos) continue;
		const std::string keyword = line.substr(0, space);
		const bool is_listen = ::strcasecmp(keyword.c_str(), "listenaddress") == 0;
		std::string_view value;
		if (::strcasecmp(keyword.c_str(), "port") == 0) value = std::string_view(line).substr(space + 1);
		else if (is_listen && line.find_last_of(':') != std::string::npos)
			value = std::string_view(line).substr(line.find_last_of(':') + 1);
		else continue;
		int number = 0;
		auto [end, ec] = std::from_chars(value.data(), value.data() + value.size(), number);
		if (ec != std::errc{} || end != value.data() + value.size() || number < 1 || number > 65535)
			return std::nullopt;
		if (is_listen) listen_ports.push_back(number);
		else if (port && *port != number) return std::nullopt;
		else port = number;
	}
	if (!port || std::any_of(listen_ports.begin(), listen_ports.end(), [&](int bound) { return bound != *port; }))
		return std::nullopt;
	return port;
}

} // namespace nkos::system
