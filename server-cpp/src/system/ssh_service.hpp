#pragma once

#include <algorithm>
#include <charconv>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::system {

// Serializes changes to sshd settings and its OpenRC service. Take this before
// acquiring an authorized_keys directory lock when both are needed.
inline std::mutex ssh_service_mutex;

// The output of `sshd -G` with every keyword in lowercase and its value as it
// is: OpenSSH 10.4 and later print "Port 22", earlier versions "port 22".
inline std::string lowercase_keywords(std::string output)
{
	bool keyword = true;
	for (char &c : output) {
		if (c == '\n') keyword = true;
		else if (c == ' ') keyword = false;
		else if (keyword && c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
	}
	return output;
}

// The one port in the output of `sshd -G`; nullopt when there is none, several
// or an invalid one.
inline std::optional<int> single_ssh_port(const std::string &output)
{
	std::istringstream lines(lowercase_keywords(output));
	std::optional<int> port;
	std::vector<int> listen_ports;
	for (std::string line; std::getline(lines, line);) {
		std::string_view value;
		if (line.starts_with("port ")) value = std::string_view(line).substr(5);
		else if (line.starts_with("listenaddress ") && line.find_last_of(':') != std::string::npos)
			value = std::string_view(line).substr(line.find_last_of(':') + 1);
		else continue;
		int number = 0;
		auto [end, ec] = std::from_chars(value.data(), value.data() + value.size(), number);
		if (ec != std::errc{} || end != value.data() + value.size() || number < 1 || number > 65535)
			return std::nullopt;
		if (line.starts_with("listenaddress ")) listen_ports.push_back(number);
		else if (port && *port != number) return std::nullopt;
		else port = number;
	}
	if (!port || std::any_of(listen_ports.begin(), listen_ports.end(), [&](int bound) { return bound != *port; }))
		return std::nullopt;
	return port;
}

// Whether the output of `sshd -G` lets root sign in with a key and nobody with
// anything else.
inline bool only_keys_sign_in(const std::string &output)
{
	const std::string lines = "\n" + lowercase_keywords(output) + "\n";
	auto has = [&](std::string_view line) { return lines.find(line) != std::string::npos; };
	return has("\nauthenticationmethods publickey\n") && has("\npasswordauthentication no\n") &&
	       has("\nkbdinteractiveauthentication no\n") && has("\npubkeyauthentication yes\n") &&
	       has("\nauthorizedkeysfile .ssh/authorized_keys\n") &&
	       (has("\npermitrootlogin yes\n") || has("\npermitrootlogin without-password\n") ||
	        has("\npermitrootlogin prohibit-password\n"));
}

} // namespace nkos::system
