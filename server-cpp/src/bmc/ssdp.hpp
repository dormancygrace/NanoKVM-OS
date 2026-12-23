#pragma once

// Finding the Redfish service without knowing its address (DSP0266, "Discovery"): answers to SSDP searches (UPnP's
// M-SEARCH on UDP 1900) that carry the address of the service root. IPv4, on every network but the USB one, whose
// other end is the managed computer. Searches are answered, nothing is sent unasked. The other way, DNS-SD's
// _redfish._tcp, is Avahi's (network/discovery.cpp).

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace nkos::bmc::ssdp {

struct Service {
	std::string uuid;     // of the service root
	std::string version;  // RedfishVersion
	std::string scheme;   // "https"
	int port = 443;
};

// The answers to a search that reached this device at address, and the longest time they may wait; nullopt when the
// packet is no search or looks for something else.
struct Answer {
	std::vector<std::string> packets;
	std::chrono::seconds spread{0};
};
std::optional<Answer> answer(std::string_view request, const Service &service, const std::string &address);

// Answers while it exists, on a thread of its own.
class Responder {
public:
	explicit Responder(Service service);
	~Responder();
	Responder(const Responder &) = delete;
	Responder &operator=(const Responder &) = delete;

private:
	void run();
	Service service_;
	int fd_ = -1, wake_ = -1;
	std::thread thread_;
};

} // namespace nkos::bmc::ssdp
