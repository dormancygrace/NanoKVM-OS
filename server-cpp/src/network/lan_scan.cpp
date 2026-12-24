// The computers on the local network, for the Wake-on-LAN list: an ARP question to every address of an interface's
// IPv4 network, then their names from NetBIOS (Windows, Samba), mDNS (Linux, macOS) and the network's own DNS server
// (the names a router gave out with its addresses).

#include "network/internal.hpp"

#include "common/log.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <map>
#include <mutex>
#include <net/if_arp.h>
#include <netinet/if_ether.h>
#include <netinet/in.h>
#include <netpacket/packet.h>
#include <poll.h>
#include <set>
#include <sys/socket.h>
#include <unistd.h>

namespace nkos::network {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

// A larger network is asked only around the own address: its addresses would take minutes.
constexpr int widest_scan = 22;
constexpr std::size_t max_addresses = 8;  // of one computer: a router may answer for many
constexpr auto pace = 2ms;                // between two questions, so that a slow link or switch keeps them
constexpr std::uint16_t dns_type_ptr = 12;

struct Socket {
	int fd;
	explicit Socket(int f) : fd(f) {}
	~Socket()
	{
		if (fd >= 0) ::close(fd);
	}
	Socket(const Socket &) = delete;
};

std::uint32_t v4_of(const IP16 &ip)
{
	return static_cast<std::uint32_t>(ip[12]) << 24 | static_cast<std::uint32_t>(ip[13]) << 16 | static_cast<std::uint32_t>(ip[14]) << 8 | ip[15];
}

std::string v4_text(std::uint32_t ip)
{
	return addr4(static_cast<std::uint8_t>(ip >> 24), static_cast<std::uint8_t>(ip >> 16), static_cast<std::uint8_t>(ip >> 8),
	             static_cast<std::uint8_t>(ip)).str();
}

std::string mac_text(const unsigned char *mac)
{
	char text[18];
	std::snprintf(text, sizeof text, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
	return text;
}

// Hands every packet of fd to take until deadline.
template <typename Take>
void receive(int fd, Clock::time_point deadline, Take take)
{
	char buffer[1500];
	for (;;) {
		auto left = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()).count();
		if (left <= 0) return;
		pollfd p{fd, POLLIN, 0};
		int n = ::poll(&p, 1, static_cast<int>(left));
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) return;
		sockaddr_in from{};
		socklen_t length = sizeof from;
		auto got = ::recvfrom(fd, buffer, sizeof buffer, MSG_DONTWAIT, reinterpret_cast<sockaddr *>(&from), &length);
		if (got < 0 && errno != EAGAIN && errno != EINTR && errno != ECONNREFUSED) return;
		if (got > 0) take(std::string_view(buffer, static_cast<std::size_t>(got)), ntohl(from.sin_addr.s_addr), ntohs(from.sin_port));
	}
}

// Who has the targets: address to MAC. nullopt with error when the socket cannot be used.
std::optional<std::map<std::uint32_t, std::string>> ask_arp(const Interface &iface, std::uint32_t own, const std::vector<std::uint32_t> &targets,
                                                            std::string &error)
{
	Socket s(::socket(AF_PACKET, SOCK_DGRAM | SOCK_CLOEXEC, htons(ETH_P_ARP)));
	sockaddr_ll address{};
	address.sll_family = AF_PACKET;
	address.sll_protocol = htons(ETH_P_ARP);
	address.sll_ifindex = iface.index;
	if (s.fd < 0 || ::bind(s.fd, reinterpret_cast<sockaddr *>(&address), sizeof address) != 0) {
		log::error("network scan on {}: {}", iface.name, std::strerror(errno));
		error = "cannot scan the network";
		return std::nullopt;
	}
	address.sll_halen = ETH_ALEN;
	std::memset(address.sll_addr, 0xff, ETH_ALEN);

	std::set<std::uint32_t> wanted(targets.begin(), targets.end());
	std::map<std::uint32_t, std::string> found;
	auto take = [&](std::string_view packet, std::uint32_t, std::uint16_t) {
		ether_arp arp;
		if (packet.size() < sizeof arp) return;
		std::memcpy(&arp, packet.data(), sizeof arp);
		if (arp.arp_hrd != htons(ARPHRD_ETHER) || arp.arp_pro != htons(ETHERTYPE_IP) || arp.arp_hln != ETH_ALEN || arp.arp_pln != 4) return;
		std::uint32_t sender;
		std::memcpy(&sender, arp.arp_spa, 4);
		sender = ntohl(sender);
		static const unsigned char none[ETH_ALEN] = {};
		if (!wanted.contains(sender) || (arp.arp_sha[0] & 1) || std::memcmp(arp.arp_sha, none, ETH_ALEN) == 0) return;
		found[sender] = mac_text(arp.arp_sha);
	};
	ether_arp ask{};
	ask.arp_hrd = htons(ARPHRD_ETHER);
	ask.arp_pro = htons(ETHERTYPE_IP);
	ask.arp_hln = ETH_ALEN;
	ask.arp_pln = 4;
	ask.arp_op = htons(ARPOP_REQUEST);
	std::memcpy(ask.arp_sha, iface.hwaddr.data(), ETH_ALEN);
	std::uint32_t sender = htonl(own);
	std::memcpy(ask.arp_spa, &sender, 4);
	// A second round for what was lost, and for computers that save power and answer late.
	for (auto wait : {400ms, 800ms}) {
		for (auto target : targets) {
			if (found.contains(target)) continue;
			std::uint32_t t = htonl(target);
			std::memcpy(ask.arp_tpa, &t, 4);
			(void)::sendto(s.fd, &ask, sizeof ask, 0, reinterpret_cast<sockaddr *>(&address), sizeof address);
			receive(s.fd, Clock::now() + pace, take);
		}
		receive(s.fd, Clock::now() + wait, take);
	}
	return found;
}

std::string reverse_name(std::uint32_t ip)
{
	std::string name;
	for (int shift = 0; shift < 32; shift += 8) name += std::to_string(ip >> shift & 0xff) + ".";
	return name + "in-addr.arpa.";
}

// The first name server when it is in the scanned network: an outside one would only learn the addresses.
std::optional<std::uint32_t> local_name_server(std::uint32_t own, int bits)
{
	auto text = read_file(paths.etc_resolv);
	if (!text) return std::nullopt;
	std::uint32_t mask = bits == 0 ? 0 : ~std::uint32_t{0} << (32 - bits);
	for (const auto &line : split(*text, "\n")) {
		auto f = fields(line);
		if (f.size() < 2 || f[0] != "nameserver") continue;
		auto ip = parse_ip(f[1]);
		if (!ip || !ip_is_v4(*ip)) continue;
		if ((v4_of(*ip) & mask) == (own & mask)) return v4_of(*ip);
	}
	return std::nullopt;
}

// The names of the computers found, the network's DNS first: it is the one its owner sees elsewhere.
std::map<std::uint32_t, std::string> ask_names(const Interface &iface, std::uint32_t own, int bits, const std::vector<std::uint32_t> &hosts)
{
	std::map<std::uint32_t, std::string> dns, mdns, netbios;
	Socket s(::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0));
	sockaddr_in local{};
	local.sin_family = AF_INET;
	local.sin_addr.s_addr = htonl(own);
	ip_mreqn multicast{};
	multicast.imr_ifindex = iface.index;
	if (s.fd < 0 || ::bind(s.fd, reinterpret_cast<sockaddr *>(&local), sizeof local) != 0) return {};
	bool can_multicast = ::setsockopt(s.fd, IPPROTO_IP, IP_MULTICAST_IF, &multicast, sizeof multicast) == 0;

	std::map<std::string, std::uint32_t> reversed;
	for (auto host : hosts) reversed[reverse_name(host)] = host;
	auto server = local_name_server(own, bits);
	auto take = [&](std::string_view packet, std::uint32_t from, std::uint16_t port) {
		if (port == 137) {
			if (auto name = netbios_status_name(packet)) netbios[from] = *name;
			return;
		}
		if (port != 53 && port != 5353) return;
		if (port == 53 && from != server) return;
		auto answer = dns_ptr_answer(packet);
		if (!answer) return;
		auto host = reversed.find(answer->first);
		if (host == reversed.end()) return;
		if (auto name = lan_host_name(answer->second); !name.empty()) (port == 53 ? dns : mdns)[host->second] = name;
	};
	auto send = [&](std::uint32_t to, std::uint16_t port, const std::string &message) {
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_port = htons(port);
		address.sin_addr.s_addr = htonl(to);
		(void)::sendto(s.fd, message.data(), message.size(), 0, reinterpret_cast<sockaddr *>(&address), sizeof address);
	};
	std::uint16_t id = 1;
	for (auto host : hosts) {
		send(host, 137, netbios_status_query(id));
		std::string question = discovery_query(reverse_name(host), dns_type_ptr);
		if (can_multicast) send(0xe00000fb, 5353, question);
		if (server) {
			// The same question for a common server: an id, recursion, and the class without the mDNS bit.
			question[0] = static_cast<char>(id >> 8);
			question[1] = static_cast<char>(id & 0xff);
			question[2] = 1;
			question[question.size() - 2] = 0;
			send(*server, 53, question);
		}
		id++;
		receive(s.fd, Clock::now() + pace, take);
	}
	receive(s.fd, Clock::now() + 1200ms, take);
	dns.merge(mdns);
	dns.merge(netbios);
	return dns;
}

} // namespace

std::vector<std::uint32_t> scan_targets(std::uint32_t ip, int bits, std::string &network)
{
	if (bits < 1 || bits > 30) return {};
	if (bits < widest_scan) bits = 24;
	std::uint32_t mask = ~std::uint32_t{0} << (32 - bits), first = ip & mask, last = first | ~mask;
	network = v4_text(first) + "/" + std::to_string(bits);
	std::vector<std::uint32_t> targets;
	for (std::uint32_t a = first + 1; a < last; a++)
		if (a != ip) targets.push_back(a);
	return targets;
}

std::string netbios_status_query(std::uint16_t id)
{
	std::string q(12, '\0');
	q[0] = static_cast<char>(id >> 8);
	q[1] = static_cast<char>(id & 0xff);
	q[5] = 1;                              // one question
	q += ' ';                              // 32 characters: "*" and 15 zero bytes, a letter for each half byte
	q += "CK" + std::string(30, 'A');
	q += '\0';
	q += std::string("\0\x21\0\x01", 4);  // NBSTAT, IN
	return q;
}

std::optional<std::string> netbios_status_name(std::string_view msg)
{
	// The header, the asked name (34 bytes), type, class, ttl and length, then the count and the names.
	constexpr std::size_t count_at = 12 + 34 + 10;
	if (msg.size() <= count_at || !(msg[2] & 0x80) || msg[12] != 0x20 || msg[12 + 34] != 0 || msg[12 + 35] != 0x21) return std::nullopt;
	auto count = static_cast<unsigned char>(msg[count_at]);
	for (std::size_t i = 0; i < count; i++) {
		auto entry = msg.substr(std::min(msg.size(), count_at + 1 + i * 18), 18);
		if (entry.size() < 18) break;
		// The workstation service's own name, not its group.
		if (entry[15] != 0 || (entry[16] & 0x80)) continue;
		if (auto name = lan_host_name(trim_space(std::string(entry.substr(0, 15)))); !name.empty()) return name;
	}
	return std::nullopt;
}

std::string lan_host_name(std::string_view dns_name)
{
	std::string name(dns_name.substr(0, dns_name.find('.')));
	bool usable = !name.empty() && name.size() <= 63 && std::ranges::all_of(name, [](unsigned char c) { return c > 0x20 && c < 0x7f; });
	return usable ? name : "";
}

std::optional<LanScan> scan_lan(const std::string &name, std::string &error)
{
	static std::mutex one;
	std::unique_lock lock(one, std::try_to_lock);
	if (!lock) return error = "a scan is running", std::nullopt;
	auto iface = interface_by_name(name);
	std::optional<IfAddr> own;
	if (iface && iface->hwaddr.size() == ETH_ALEN)
		for (const auto &a : iface->addrs)
			if (!own && a.v4 && a.prefix_len <= 30) own = a;
	if (!own) return error = "the interface has no IPv4 address", std::nullopt;
	std::uint32_t ip = v4_of(own->ip);
	LanScan scan;
	auto targets = scan_targets(ip, own->prefix_len, scan.network);
	auto found = ask_arp(*iface, ip, targets, error);
	if (!found) return std::nullopt;
	std::vector<std::uint32_t> hosts;
	for (const auto &[address, mac] : *found) hosts.push_back(address);
	auto names = ask_names(*iface, ip, own->prefix_len, hosts);
	std::map<std::string, std::size_t> by_mac;
	for (const auto &[address, mac] : *found) {
		auto [it, added] = by_mac.emplace(mac, scan.hosts.size());
		if (added) scan.hosts.push_back({mac, {}, ""});
		auto &host = scan.hosts[it->second];
		if (host.addresses.size() < max_addresses) host.addresses.push_back(v4_text(address));
		if (auto n = names.find(address); host.name.empty() && n != names.end()) host.name = n->second;
	}
	log::debug("network scan of {} on {}: {} computers", scan.network, name, scan.hosts.size());
	return scan;
}

std::string lan_scan_json(const LanScan &scan)
{
	std::string out = "{\"network\":" + quote(scan.network) + ",\"hosts\":[";
	for (std::size_t i = 0; i < scan.hosts.size(); i++) {
		const auto &h = scan.hosts[i];
		out += (i ? "," : "") + std::string("{\"mac\":") + quote(h.mac) + ",\"addresses\":" + json_strings(h.addresses, false) +
		       ",\"name\":" + quote(h.name) + "}";
	}
	return out + "]}";
}

} // namespace nkos::network
