#pragma once

// A TESmart KVM switch (4, 8 or 16 ports, the models with a LAN port) told over the network. Six-byte frames on TCP
// port 5000, without any sign-in:
//   AA BB 03 01 <n> EE   select port n, from 1
//   AA BB 03 10 00 EE    which port is active?
//   AA BB 03 11 <n> EE   the answer: port n, from 0
// Each exchange has a connection of its own, so the switch stays free for its maker's program. The switch says
// nothing by itself: it is asked every few seconds, which is how a use of its own buttons is learnt.

#include "kvmswitch/switch.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <span>
#include <string>
#include <thread>

namespace nkos::kvmswitch::tesmart {

inline constexpr int default_port = 5000;
// How often it is asked, and how long a change may take. The checks shorten them.
inline std::chrono::milliseconds poll_interval{4000}, confirm_timeout{5000}, exchange_timeout{1500};

struct Settings {
	std::string address = "192.168.1.10";  // as the switch leaves the factory
	int port = default_port;
	bool operator==(const Settings &) const = default;
};
std::string validate(const Settings &settings);

// The port (from 1) of the last answer in what was received; 0 when there is none.
int parse_answer(std::span<const std::uint8_t> received);

class Device : public Switch {
public:
	Device(Settings settings, int channels, Events events);
	~Device() override;
	std::string start() override;
	void stop() override;
	Result select(int channel, std::string &error) override;
	Status status() const override;
	bool reports() const override { return true; }

private:
	enum class Sent { nothing, unanswered, answered };
	// One connection: writes a frame and, with answer, waits for the port it names.
	Sent exchange(std::uint8_t command, std::uint8_t argument, int *answer, std::string &error);
	int wait(int fd, short events, std::chrono::steady_clock::time_point deadline);
	void run();
	void heard(int channel);
	void lost(const std::string &error);

	const Settings settings_;
	const int channels_;
	const Events events_;
	int wake_ = -1;
	std::mutex exchange_mutex_;  // one connection at a time
	mutable std::mutex mutex_;
	std::condition_variable cv_;
	Status status_;
	std::atomic<bool> stopping_{false};
	std::thread thread_;
};

} // namespace nkos::kvmswitch::tesmart
