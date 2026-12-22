#pragma once

// What carries the HID reports to the computer. The writers of input/hid.cpp deal in logical reports (the keyboard's
// 8 bytes, the relative mouse's 5, the absolute pointer's 7, a Consumer usage, the System Control bits); a backend
// puts them on a physical transport. The USB gadget (/dev/hidg0..2) is the built-in one and the default; an
// external HID controller on a wire of its own (the CH9329 on a UART) is a Backend.
//
// A backend is told nothing of lanes, reservations or releases: those stay with the writers, which call write() for
// one report at a time and learn what became of it.

#include <cstdint>
#include <span>
#include <string>

namespace nkos::input::hid {

// The logical report streams.
enum class Stream { keyboard, relative, absolute, consumer, system };

// What became of one report.
enum class Delivery {
	acknowledged,  // the transport took it (an external controller: it answered that it did). Not a proof that
	               // the computer's operating system has acted on it.
	not_sent,      // nothing left the server: the transport is not connected, is recovering, or is stopping
	not_read,      // the gadget: the computer did not take the report in time; nothing of it was sent
	rejected,      // the controller answered that it did not carry the report out
	uncertain,     // sent, and no answer came: the computer may or may not have got it
	unsupported,   // the transport cannot express this report (a button, a key, a wheel it does not have)
	disabled,      // the stream is off
};
// Nothing of the report reached the computer.
constexpr bool nothing_sent(Delivery d)
{
	return d == Delivery::not_sent || d == Delivery::not_read || d == Delivery::rejected || d == Delivery::unsupported ||
	       d == Delivery::disabled;
}

// What a transport can carry now.
struct BackendCapabilities {
	bool keyboard = false, relative = false, absolute = false;
	int keyboard_max_usage = 0;       // the largest key usage the keyboard's key array takes
	std::uint8_t buttons = 0;         // the mouse buttons, as the bits of a report's first byte
	bool wheel = false, pan = false;  // vertical and horizontal scrolling
	bool consumer = false, system = false;  // the media keys; power, sleep, wake up
	bool leds = false;                // the computer's keyboard LEDs are read back
};

class Backend {
public:
	virtual ~Backend() = default;
	// A short name for the API and the logs: "ch9329".
	virtual const char *name() const = 0;

	// A transport that takes one report at a time (one UART) orders the two writers here: a writer takes its turn
	// before it asks whether its reservation still holds and keeps it across the write, so what it asked is still
	// true when the bytes go out. Turns alternate between the keyboard's writer and the mouse's when both wait:
	// neither starves the other. Every lock() is followed by an unlock() on the same thread.
	virtual void lock(bool keyboard_writer) = 0;
	virtual void unlock() = 0;

	// One report of a stream, inside a turn; blocks for at most the transport's timeouts, never on the loop
	// thread. error says why it was not acknowledged.
	virtual Delivery write(Stream stream, std::span<const std::uint8_t> report, std::string &error) = 0;

	virtual BackendCapabilities capabilities() const = 0;
	// Whether the Consumer usage has a key on this transport (for a transport with a fixed set of media keys).
	virtual bool consumer_usage(std::uint16_t usage) const = 0;
};

} // namespace nkos::input::hid
