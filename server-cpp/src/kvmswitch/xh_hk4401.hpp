#pragma once

// An XH-HK4401 on a UART: the port (through the registry of serial ports), the reader of the switch's reports, and
// the one command it has. The device's thread opens the port (again, with a growing pause, after it was lost) and
// reads what the switch says; select() writes a command and, where the variant allows, waits for the switch to
// report that channel.
//
// What is known of the channel is kept apart from what was asked for: confirmed is true only while the switch
// itself has said so since the port was opened and since the last command. A switch that does not report (variant
// 2 told over the UART, any variant that stays silent) leaves a requested channel that is not confirmed.

#include "kvmswitch/switch.hpp"
#include "kvmswitch/xh_hk4401_proto.hpp"
#include "system/serial_ports.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace nkos::kvmswitch::xh_hk4401 {

inline constexpr const char *owner_name = "XH-HK4401 switch";

struct Settings {
	std::string device = "/dev/ttyS2";
	int variant = 3;
	int baud = default_baud;
	int confirm_timeout_ms = 3000;  // a report follows a command within a heartbeat or two
	int channels = default_channels;  // 2, 4 or 8
	bool operator==(const Settings &) const = default;
};
std::string validate(const Settings &settings);

using kvmswitch::Events;
using kvmswitch::Link;
using kvmswitch::link_name;
using kvmswitch::Result;
using kvmswitch::Status;

class Device : public Switch {
public:
	Device(Settings settings, Events events);
	~Device() override;
	Device(const Device &) = delete;
	Device &operator=(const Device &) = delete;

	// Takes the port in the registry and starts the thread; the conflict text when the port is another owner's.
	std::string start() override;
	void stop() override;

	// Asks for channel (1..settings.channels) and waits for the confirmation the variant gives. One at a time. Blocking for up to
	// the confirmation timeout: not from the loop thread.
	Result select(int channel, std::string &error) override;

	Status status() const override;
	bool reports() const override { return reports_periodically(static_cast<Variant>(settings_.variant)); }
	const Settings &settings() const { return settings_; }

private:
	void run();
	bool open_port(std::string &error);
	void close_port();
	void set_link(Link link, const std::string &error = {});
	void report(int channel);

	const Settings settings_;
	const Events events_;
	system::serial_ports::Lease lease_;
	int wake_[2] = {-1, -1};

	std::mutex select_mutex_;  // one command at a time
	mutable std::mutex mutex_;
	std::condition_variable cv_;
	Status status_;
	int fd_ = -1;                    // under mutex_ (written by the thread, used by select)
	int awaited_ = 0;                // the channel a select() waits for
	std::uint64_t awaited_since_ = 0;  // status_.reports when it began to wait
	std::chrono::steady_clock::time_point last_report_{};
	bool initial_ = true;
	std::atomic<bool> stopping_{false};
	std::thread thread_;
};

} // namespace nkos::kvmswitch::xh_hk4401
