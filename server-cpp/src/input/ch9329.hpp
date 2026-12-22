#pragma once

// A CH9329 on a UART as a HID backend: the transport under the protocol of input/ch9329_proto.hpp.
//
// One command is on the wire at a time: it is sent to the chip's address and its answer awaited before the next
// goes out. The protocol has no transaction numbers, so an answer is only ever taken for the command that is
// waiting, and after a command whose answer did not come in time nothing is sent until the line is known to be
// clean again: the link waits out the answer's time, discards what arrived, and exchanges a GET_INFO (whose answer
// no report command's late answer can be mistaken for). Only then are reports taken again. A late answer therefore
// never confirms a later command. A report whose answer was lost is not sent again by the link: it may have been
// carried out.
//
// The link runs a thread of its own that opens the port (again, with a growing pause, after it was lost), brings
// the chip to a known state before reports are taken (all keys and buttons up), repeats the recovery above without
// waiting for input, and reads the chip's state (the computer's USB connection and keyboard LEDs) while the wire is
// idle. The writers of input/hid.cpp call write() from their own threads; the loop thread never waits on the port.
//
// The chip's stored configuration is read, never written: nothing here sends a command that changes it.

#include "input/ch9329_proto.hpp"
#include "input/hid_backend.hpp"
#include "system/serial_ports.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace nkos::input::ch9329 {

struct Settings {
	std::string device = "/dev/ttyS1";
	int baud = 9600;                // the chip's factory rate
	std::uint8_t address = 0;       // the chip's factory address; 0xFF (no answers) is refused
	int response_timeout_ms = 500;  // the protocol document's time for an answer
	int keyboard_max_usage = documented_max_usage;
	bool operator==(const Settings &) const = default;
};
// "" when the settings can be used, else what is wrong with them.
std::string validate(const Settings &settings);
// The rates the chip's datasheet lists.
inline constexpr int bauds[] = {1200, 2400, 4800, 9600, 14400, 19200, 38400, 57600, 115200};
inline constexpr const char *owner_name = "CH9329 HID backend";

enum class State {
	stopped,
	connecting,  // the port is being opened, or the chip has not answered yet
	ready,
	recovering,  // an answer was lost: the line is being cleared
	offline,     // the port or the chip is gone: tried again with a pause
};
const char *state_name(State state);

struct LinkStatus {
	State state = State::stopped;
	std::string last_error;
	bool info_known = false;
	Info info;
	bool config_known = false;
	Config config;
	std::uint64_t acknowledged = 0, rejected = 0, uncertain = 0, not_sent = 0, stray_frames = 0, reconnects = 0;
	std::uint32_t last_round_trip_us = 0;
	std::uint64_t info_samples = 0;  // how many times the chip has said its state: one more is a fresh answer
};

// Called on the link's thread (or a writer's): keep them short and do not call back into the link.
struct Events {
	// The computer's keyboard LEDs as the chip reports them; known is false when the chip cannot be asked or the
	// computer is not connected.
	std::function<void(bool known, const Info &info)> leds;
	// What the computer holds down is no longer what the writers believe: the chip was connected (again) and
	// brought to all-released, or the computer's USB connection came or went. Reports queued before this are stale.
	std::function<void()> reset;
	// The state or the capabilities changed.
	std::function<void()> changed;
};

class Link final : public hid::Backend {
public:
	Link(Settings settings, Events events);
	~Link() override;
	Link(const Link &) = delete;
	Link &operator=(const Link &) = delete;

	// Takes the port in the registry of serial ports and starts the link's thread; the conflict text when the port
	// is another owner's (nothing is started then).
	std::string start();
	// Ends the thread and gives the port back; a command on the wire is abandoned. Not inside a turn.
	void stop();

	const char *name() const override { return "ch9329"; }
	void lock(bool keyboard_writer) override;
	void unlock() override;
	hid::Delivery write(hid::Stream stream, std::span<const std::uint8_t> report, std::string &error) override;
	hid::BackendCapabilities capabilities() const override;
	bool consumer_usage(std::uint16_t usage) const override { return consumer_supported(usage); }

	const Settings &settings() const { return settings_; }
	LinkStatus status() const;
	// Waits until the link is ready (true) or timeout passed.
	bool wait_ready(std::chrono::milliseconds timeout);
	// Asks the chip for its state now instead of at the next idle poll (after the computer was switched).
	void poll_now();

private:
	enum Who { keyboard = 0, mouse = 1, service = 2 };
	void take(Who who);
	bool take_if_idle();
	void give();

	void run();
	bool open_port(std::string &error);
	void close_port();
	bool connect(std::string &error);
	bool resync(std::string &error);
	bool neutral(std::string &error);
	void poll_info();
	void apply_info(const Info &info);
	void set_state(State state, const std::string &error = {});
	void lost_answer();
	void port_lost(const std::string &error);
	bool sleep(std::chrono::milliseconds duration);

	hid::Delivery transact(std::uint8_t command, std::span<const std::uint8_t> data, Frame &reply, std::string &error);
	void drain_input();

	const Settings settings_;
	const Events events_;
	system::serial_ports::Lease lease_;

	// The turn.
	std::mutex turn_mutex_;
	std::condition_variable turn_cv_;
	bool busy_ = false;
	int waiting_[3] = {0, 0, 0};
	int last_ = mouse;

	// The port: touched only inside a turn.
	int fd_ = -1;
	int wake_[2] = {-1, -1};  // written by stop(): ends a wait on the port
	Parser parser_;
	std::chrono::steady_clock::time_point last_io_{};
	std::chrono::steady_clock::time_point quiet_until_{};
	bool absolute_known_ = false;
	std::uint16_t absolute_x_ = 0, absolute_y_ = 0;

	mutable std::mutex state_mutex_;
	std::condition_variable state_cv_;
	LinkStatus status_;
	bool mouse_ = false, media_ = false;  // what the chip took at the last connect
	bool poll_asked_ = false;
	std::atomic<State> state_{State::stopped};
	std::atomic<bool> stopping_{false};
	std::thread thread_;
};

} // namespace nkos::input::ch9329
