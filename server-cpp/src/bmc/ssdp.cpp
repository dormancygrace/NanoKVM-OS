#include "bmc/ssdp.hpp"

#include "common/log.hpp"
#include "network/util.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <charconv>
#include <cstring>
#include <net/if.h>
#include <netinet/in.h>
#include <poll.h>
#include <random>
#include <set>
#include <strings.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <unistd.h>

namespace nkos::bmc::ssdp {

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::uint16_t ssdp_port = 1900;
constexpr std::uint32_t group = 0xEFFFFFFA;  // 239.255.255.250
constexpr const char *redfish_urn = "urn:dmtf-org:service:redfish-rest:1";
constexpr int max_age = 1800;  // seconds, the least DSP0266 allows
constexpr auto longest_spread = std::chrono::seconds(5);
constexpr auto networks_interval = std::chrono::seconds(15);
// Forged searches must not fill the memory or make this device send without end.
constexpr std::size_t max_queued = 32;

std::string_view trim(std::string_view s)
{
	const auto space = " \t\r";
	const auto from = s.find_first_not_of(space);
	return from == s.npos ? std::string_view{} : s.substr(from, s.find_last_not_of(space) - from + 1);
}

bool same(std::string_view a, std::string_view b) { return a.size() == b.size() && ::strncasecmp(a.data(), b.data(), a.size()) == 0; }

// This device's address on the network that sender is on, when the packet came in through that network.
std::string local_address(int index, in_addr sender)
{
	for (const auto &i : network::interfaces()) {
		if (i.index != index || i.name == "usb0") continue;
		for (const auto &a : i.addrs) {
			if (!a.v4 || a.prefix_len <= 0) continue;
			std::uint32_t own = 0;
			std::memcpy(&own, a.ip.data() + 12, 4);
			const std::uint32_t mask = htonl(~std::uint32_t{0} << (32 - a.prefix_len));
			if ((own & mask) != (sender.s_addr & mask)) continue;
			char text[INET_ADDRSTRLEN] = {};
			return ::inet_ntop(AF_INET, &own, text, sizeof text);
		}
	}
	return {};
}

} // namespace

std::optional<Answer> answer(std::string_view request, const Service &service, const std::string &address)
{
	auto line = [&request] {
		const auto end = request.find('\n');
		const auto l = trim(request.substr(0, end));
		request = end == request.npos ? std::string_view{} : request.substr(end + 1);
		return l;
	};
	if (line() != "M-SEARCH * HTTP/1.1") return std::nullopt;
	std::string_view man, target;
	int wait = 0;
	while (!request.empty()) {
		const auto header = line();
		if (header.empty()) break;
		const auto colon = header.find(':');
		if (colon == header.npos) continue;
		const auto name = trim(header.substr(0, colon)), value = trim(header.substr(colon + 1));
		if (same(name, "MAN")) man = value;
		else if (same(name, "ST")) target = value;
		else if (same(name, "MX")) std::from_chars(value.data(), value.data() + value.size(), wait);
	}
	if (man != "\"ssdp:discover\"") return std::nullopt;
	// The minor version follows the major one when it is not zero.
	const auto dot = service.version.find('.');
	const std::string minor = service.version.substr(dot + 1, service.version.find('.', dot + 1) - dot - 1);
	const std::string urn = std::string(redfish_urn) + ":" + minor, device = "uuid:" + service.uuid;
	std::vector<std::string> targets;
	if (same(target, "ssdp:all")) targets = {"upnp:rootdevice", urn};
	else if (same(target, "upnp:rootdevice")) targets = {"upnp:rootdevice"};
	else if (same(target, redfish_urn) || same(target, urn)) targets = {urn};
	else return std::nullopt;
	const bool usual = service.port == (service.scheme == "https" ? 443 : 80);
	const std::string root = service.scheme + "://" + address + (usual ? "" : ":" + std::to_string(service.port)) + "/redfish/v1/";
	Answer out;
	out.spread = std::clamp(std::chrono::seconds(wait), std::chrono::seconds(0), longest_spread);
	for (const auto &t : targets)
		out.packets.push_back("HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=" + std::to_string(max_age) + "\r\nEXT:\r\nST: " + t +
		                      "\r\nUSN: " + device + "::" + t + "\r\nAL: " + root + "\r\nLOCATION: " + root + "\r\nCONTENT-LENGTH: 0\r\n\r\n");
	return out;
}

Responder::Responder(Service service) : service_(std::move(service))
{
	fd_ = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	const int on = 1, off = 0;
	sockaddr_in any{};
	any.sin_family = AF_INET;
	any.sin_port = htons(ssdp_port);
	// Another program of the device may listen for searches too: each gets a copy.
	if (fd_ < 0 || ::setsockopt(fd_, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on) != 0 ||
	    ::setsockopt(fd_, IPPROTO_IP, IP_PKTINFO, &on, sizeof on) != 0 ||
	    ::setsockopt(fd_, IPPROTO_IP, IP_MULTICAST_ALL, &off, sizeof off) != 0 ||
	    ::bind(fd_, reinterpret_cast<sockaddr *>(&any), sizeof any) != 0) {
		log::warn("Redfish: SSDP searches are not answered: {}", network::errno_text(errno));
		return;
	}
	wake_ = ::eventfd(0, EFD_CLOEXEC);
	thread_ = std::thread([this] { run(); });
}

Responder::~Responder()
{
	const std::uint64_t one = 1;
	if (wake_ >= 0 && ::write(wake_, &one, sizeof one) < 0) {}
	if (thread_.joinable()) thread_.join();
	if (wake_ >= 0) ::close(wake_);
	if (fd_ >= 0) ::close(fd_);
}

void Responder::run()
{
	struct Queued {
		Clock::time_point at;
		sockaddr_in to;
		std::string packet;
	};
	std::vector<Queued> queue;
	std::set<int> joined;
	Clock::time_point look{};
	std::minstd_rand random(std::random_device{}());
	for (;;) {
		const auto now = Clock::now();
		if (now >= look) {
			// The networks come and go with cables, Wi-Fi and settings; the kernel ends a membership with its interface.
			look = now + networks_interval;
			std::set<int> present;
			for (const auto &i : network::interfaces()) {
				if (!(i.flags & IFF_UP) || !(i.flags & IFF_MULTICAST) || (i.flags & IFF_LOOPBACK) || i.name == "usb0") continue;
				ip_mreqn m{};
				m.imr_multiaddr.s_addr = htonl(group);
				m.imr_ifindex = i.index;
				if (joined.contains(i.index) || ::setsockopt(fd_, IPPROTO_IP, IP_ADD_MEMBERSHIP, &m, sizeof m) == 0 || errno == EADDRINUSE)
					present.insert(i.index);
			}
			joined = std::move(present);
		}
		auto next = look;
		std::erase_if(queue, [&](const Queued &q) {
			if (q.at > now) {
				next = std::min(next, q.at);
				return false;
			}
			(void)::sendto(fd_, q.packet.data(), q.packet.size(), MSG_NOSIGNAL, reinterpret_cast<const sockaddr *>(&q.to), sizeof q.to);
			return true;
		});
		pollfd fds[2] = {{fd_, POLLIN, 0}, {wake_, POLLIN, 0}};
		const auto wait = std::chrono::ceil<std::chrono::milliseconds>(next - now).count();
		if (::poll(fds, 2, static_cast<int>(wait)) < 0 && errno != EINTR) return;
		if (fds[1].revents) return;
		if (!(fds[0].revents & POLLIN)) continue;
		char buffer[2048];
		alignas(cmsghdr) char control[256];
		sockaddr_in from{};
		iovec iov{buffer, sizeof buffer};
		msghdr msg{};
		msg.msg_name = &from;
		msg.msg_namelen = sizeof from;
		msg.msg_iov = &iov;
		msg.msg_iovlen = 1;
		msg.msg_control = control;
		msg.msg_controllen = sizeof control;
		const ssize_t n = ::recvmsg(fd_, &msg, 0);
		if (n <= 0 || queue.size() >= max_queued) continue;
		int index = 0;
		for (cmsghdr *c = CMSG_FIRSTHDR(&msg); c; c = CMSG_NXTHDR(&msg, c))
			if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_PKTINFO)
				index = reinterpret_cast<in_pktinfo *>(CMSG_DATA(c))->ipi_ifindex;
		// Only neighbours: a forged sender elsewhere would get answers it never asked for.
		const std::string address = local_address(index, from.sin_addr);
		if (address.empty()) continue;
		auto found = answer({buffer, static_cast<std::size_t>(n)}, service_, address);
		if (!found) continue;
		std::uniform_int_distribution<long> spread(0, std::chrono::milliseconds(found->spread).count());
		const auto received = Clock::now();  // now is from before the wait
		for (auto &packet : found->packets) queue.push_back({received + std::chrono::milliseconds(spread(random)), from, std::move(packet)});
	}
}

} // namespace nkos::bmc::ssdp
