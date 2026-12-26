// The parts of the network scan that need no network: which addresses are asked, and the names in NetBIOS and DNS
// answers.

#include "check.hpp"
#include "network/internal.hpp"

using namespace nkos::network;

namespace {

std::string netbios_answer(const std::vector<std::tuple<std::string, char, bool>> &names)
{
	std::string m("\0\1\x84\0\0\0\0\1\0\0\0\0", 12);
	m += ' ' + std::string("CK") + std::string(30, 'A') + '\0';
	m += std::string("\0\x21\0\1\0\0\0\0\0\0", 10);
	m += static_cast<char>(names.size());
	for (auto [name, suffix, group] : names) {
		name.resize(15, ' ');
		m += name + suffix + (group ? '\x84' : '\x04') + '\0';
	}
	return m;
}

// An mDNS answer that names services from..to with port and address each.
std::string services_answer(int from, int to)
{
	auto u16 = [](int v) { return std::string{static_cast<char>(v >> 8), static_cast<char>(v)}; };
	std::string m = u16(0) + u16(0x8400) + u16(0) + u16(3 * (to - from)) + u16(0) + u16(0);
	auto record = [&](int type, const std::string &data) { m += u16(type) + u16(1) + u16(0) + u16(60) + u16(static_cast<int>(data.size())) + data; };
	const std::string domain("\x08" "_nanokvm" "\x04" "_tcp" "\x05" "local" "\0", 21);
	for (int i = from; i < to; i++) {
		const std::string label = "kvm" + std::to_string(1000 + i), name = static_cast<char>(label.size()) + label;
		const std::string host = name + std::string("\x05" "local" "\0", 7);
		m += domain, record(12, name + domain);
		m += name + domain, record(33, u16(0) + u16(0) + u16(443) + host);
		m += host, record(1, std::string{10, 0, static_cast<char>(i >> 8), static_cast<char>(i)});
	}
	return m;
}

} // namespace

int main()
{
	constexpr std::uint32_t own = 192u << 24 | 168 << 16 | 1 << 8 | 20;
	std::string network;
	auto targets = scan_targets(own, 24, network);
	CHECK(network == "192.168.1.0/24" && targets.size() == 253 && targets.front() == own - 19 && targets.back() == own + 234, "a /24");
	CHECK(scan_targets(own, 22, network).size() == 1021 && network == "192.168.0.0/22", "a /22");
	CHECK(scan_targets(own, 16, network).size() == 253 && network == "192.168.1.0/24", "a large network: around the own address");
	CHECK(scan_targets(own, 30, network).size() == 2 && scan_targets(own, 31, network).empty() && scan_targets(own, 32, network).empty(), "point to point");

	auto query = netbios_status_query(0x1234);
	CHECK(query.size() == 50 && query.substr(0, 2) == "\x12\x34" && query[12] == ' ' && query.substr(46) == std::string("\0\x21\0\1", 4), "NetBIOS question");
	auto answer = netbios_answer({{"WORKGROUP", 0, true}, {"DESK-7", 0x20, false}, {"DESK-7", 0, false}});
	CHECK(netbios_status_name(answer) == "DESK-7", "the computer's name, not its group");
	CHECK(!netbios_status_name(netbios_answer({{"WORKGROUP", 0, true}})), "only a group");
	for (std::size_t n = 0; n < answer.size(); n++) (void)netbios_status_name(std::string_view(answer).substr(0, n));
	CHECK(!netbios_status_name(std::string_view(answer).substr(0, 70)), "a cut answer");
	CHECK(!netbios_status_name(query), "a question is no answer");

	// 20.1.168.192.in-addr.arpa. PTR nas.lan., the owner as a pointer to the question.
	std::string dns("\0\1\x81\x80\0\1\0\1\0\0\0\0", 12);
	dns += std::string("\x02" "20" "\x01" "1" "\x03" "168" "\x03" "192" "\x07" "in-ADDR" "\x04" "arpa" "\0\0\x0c\0\1", 31);
	dns += std::string("\xc0\x0c\0\x0c\0\1\0\0\0\x3c\0\x09" "\x03" "nas" "\x03" "lan" "\0", 21);
	auto ptr = dns_ptr_answer(dns);
	CHECK(ptr && ptr->first == "20.1.168.192.in-addr.arpa." && ptr->second == "nas.lan.", "a DNS answer");
	for (std::size_t n = 0; n < dns.size(); n++) CHECK(!dns_ptr_answer(std::string_view(dns).substr(0, n)), "cut at " + std::to_string(n));
	CHECK(!dns_ptr_answer(discovery_query("20.1.168.192.in-addr.arpa.", 12)), "a question");
	CHECK(lan_host_name("nas.lan.") == "nas" && lan_host_name("printer") == "printer", "the host's own name");
	CHECK(lan_host_name("a b.lan.").empty() && lan_host_name("\xd0\xb0.").empty() && lan_host_name(".").empty(), "no host name");

	CHECK(lan_scan_json({"192.168.1.0/24", {{"02:00:00:00:00:01", {"192.168.1.5"}, "nas"}}}) ==
	      R"({"network":"192.168.1.0/24","hosts":[{"mac":"02:00:00:00:00:01","addresses":["192.168.1.5"],"name":"nas"}]})", "JSON");

	// The search for other NanoKVMs keeps what a real network has and no more.
	DiscoveryAnswers few, many, asked;
	few.add(services_answer(0, 40));
	auto peers = few.peers();
	CHECK(peers.size() == 40 && peers[39].name == "kvm1039" && peers[39].addresses == std::vector<std::string>{"10.0.0.39"} && peers[39].port == 443, "40 peers");
	CHECK(few.missing().size() == 40, "only the texts are left to ask");
	for (int i = 0; i < 3000; i += 30) many.add(services_answer(i, i + 30));
	CHECK(many.peers().size() == 256 && many.targets.size() == 256 && many.addresses.size() == 256, "too many");
	for (int i = 0; i < 3000; i++) asked.instances.insert("a" + std::to_string(i) + "._nanokvm._tcp.local.");
	CHECK(asked.missing().size() == 128, "too many questions");
	return finish("lan_scan");
}
