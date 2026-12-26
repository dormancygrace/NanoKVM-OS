#pragma once

// What every kind of KVM switch in front of the NanoKVM looks like to the switch of computers (kvmswitch.cpp): it
// is told a channel, and it says what became of that. Kinds: XH-HK4401 on a UART (xh_hk4401), a TESmart over the
// network (tesmart), one that listens for keys on its keyboard port (hotkey), one whose button is pressed through
// the board's ATX outputs (button). docs/KVM-SWITCHES.md

#include <cstdint>
#include <functional>
#include <string>

namespace nkos::kvmswitch {

// The most channels a switch of any kind has here.
inline constexpr int max_channels = 16;

enum class Link {
	stopped,
	offline,   // the switch cannot be reached (its port cannot be opened, its address does not answer)
	silent,    // it can be told a channel, and it has said nothing (yet, or for too long)
	online,    // it says which channel it is on
	ready,     // it can be told a channel, and this kind never says anything
};
const char *link_name(Link link);

struct Status {
	Link link = Link::stopped;
	std::string last_error;
	int channel = 0;         // the last channel the switch reported since it was reached; 0: none
	bool confirmed = false;  // channel is what the switch says now (nothing was asked since)
	int requested = 0;       // the channel last asked for and not confirmed since; 0: none
	std::uint64_t reports = 0;
};

enum class Result {
	confirmed,    // the switch reported the channel after the command
	taken,        // the command was given; this kind gives no report, and the setting says to take it as followed
	unconfirmed,  // the command was given; there is no report to confirm it
	no_report,    // the command was given (or part of it) and it is not known what the switch made of it
	not_sent,     // the switch was told nothing
};

struct Events {
	// The switch reports a channel that nobody asked for here: its own buttons were used (or it switched by itself).
	// Also its first report after it was reached, with initial true. On the switch's thread.
	std::function<void(int channel, bool initial)> changed_by_switch;
	// Every report of a channel when no command waits for one, on the switch's thread: keep it short. 0: it is on a
	// port that the setting does not have.
	std::function<void(int channel)> report;
	// The status changed.
	std::function<void()> status;
};

class Switch {
public:
	virtual ~Switch() = default;
	// "" or why the switch cannot be used at all (a port that is another function's).
	virtual std::string start() = 0;
	virtual void stop() = 0;
	// Tells the switch channel (from 1) and waits for what confirms it. One at a time. Blocking for seconds.
	virtual Result select(int channel, std::string &error) = 0;
	virtual Status status() const = 0;
	// Whether it says by itself which channel it is on after a command.
	virtual bool reports() const = 0;
	// Whether it can say which channel it is on at all; when not, a person can say it at any time.
	virtual bool blind() const { return false; }
	// Which channel is connected, found out some other way (a person, or a command that is taken as followed).
	virtual void connected(int) {}
};

} // namespace nkos::kvmswitch
