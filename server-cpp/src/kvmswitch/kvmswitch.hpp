#pragma once

// The KVM switch in front of the NanoKVM (an XH-HK4401 on a UART, a TESmart on the network, one that is told by
// keys or by its button), and the switch of computers done so that no input meant for one computer reaches another.
//
// A switch asked for here goes through these steps, in order:
//   1. no new HID report is taken (hid::block_input);
//   2. the AI operation that is sending input is cancelled;
//   3. the manual sessions lose their reservations;
//   4. a barrier discards what is queued;
//   5. every key and button is released on the computer that is being left, and
//   6. that release is waited for: when it cannot be written the switch is not made (unless forced), since the
//      keys would stay down on a computer that can no longer be reached;
//   7. the switch is told the channel, and
//   8. its report of that channel is waited for where the protocol variant gives one;
//   9. the USB of the new computer is waited for (the HID transport says when it is there), up to a time limit;
//  10. everything is released on the new computer too, so input starts from nothing held;
//  11. what the writers knew of the old computer (its pointer, its LEDs, what was owed to it) is forgotten;
//  12. reports are taken again, when the computer is known: by the switch's report after the command, or, with a
//      switch that gives none, by a person confirming what the screen shows (confirm). Until then the input stays
//      stopped: a USB that is there proves nothing, it may be the old computer's.
// The releases of steps 5 and 10 are not reports: they do not need a reservation, so revoking them all does not
// stop them.
//
// A change made at the switch itself (its buttons) is learnt only after it happened: the old computer can no
// longer be released. From step 1 on the same is done without steps 5 to 8 (also when it happens in the middle of a
// switch asked for here: the switch then ends on the channel the buttons chose, and says so), and what was held on the old computer
// stays held there until its own keyboard driver or a later visit lifts it. docs/KVM-SWITCHES.md says more.

#include "http/router.hpp"
#include "kvmswitch/button.hpp"
#include "kvmswitch/hotkey.hpp"
#include "kvmswitch/switch.hpp"
#include "kvmswitch/tesmart.hpp"
#include "kvmswitch/xh_hk4401.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace nkos::kvmswitch {

inline std::string config_file = "/etc/nkos/kvm-switch.json";

// How the switch is told a channel.
enum class Kind { xh_hk4401, tesmart, hotkey, button };
const char *kind_name(Kind kind);
std::optional<Kind> kind_named(const std::string &name);

template <typename T>
constexpr std::array<T, max_channels> each_channel(T value)
{
	std::array<T, max_channels> all{};
	all.fill(value);
	return all;
}

struct Config {
	bool enabled = false;
	Kind kind = Kind::xh_hk4401;
	xh_hk4401::Settings device;  // its number of channels is the switch's, of whatever kind
	tesmart::Settings network;
	hotkey::Settings keys;
	button::Settings button;
	// A switch that cannot say it followed (keys, a button) is taken to have: no person is asked which computer is
	// on the screen. Input can then go to the wrong computer when the switch did not follow.
	bool trusted = false;
	std::array<std::string, max_channels> names;  // "" for "Channel n"
	// A channel with no computer on it is turned off: it is not offered and cannot be switched to.
	std::array<bool, max_channels> channel_enabled = each_channel(true);
	// The colour of each channel's mark, "#rrggbb"; "" for the colour that goes with its number.
	std::array<std::string, max_channels> colors;
	int settle_min_ms = 500;       // no computer has its USB back sooner
	int settle_timeout_ms = 6000;  // how long the new computer's USB is waited for
	bool operator==(const Config &) const = default;
};
Config load(std::string *error = nullptr);
std::string validate(const Config &config);

// What the switch of computers needs from the rest of the server; the checks set their own.
struct Hooks {
	// The manual sessions (the pages' input) lose their reservations and what they believed held.
	std::function<void()> revoke_input;
	// Whether the computer's USB is there on the HID transport: nullopt when that cannot be told. Unset: the
	// CH9329 is asked when it is the transport, else the gadget's controller state is read.
	std::function<std::optional<bool>()> usb_ready;
	// Whether the capture sees a picture: only shown, nothing waits for it.
	std::function<std::optional<bool>()> video_signal;
	// The switch's own buttons changed the channel (from previous, 0 when that was not known): for the journal.
	std::function<void(int channel, int previous, const std::string &name)> changed_at_switch;
	// Presses one of the board's ATX outputs ("power", "reset") for that long, and why one cannot be used for a
	// switch ("" when it can): unset where the board has none.
	button::Press press_output;
	std::function<std::string(const std::string &output)> output_refused;
	// The status changed (its JSON): for the pages.
	std::function<void(const std::string &)> status_changed;
};
inline Hooks hooks;
// The gadget controller's state file ("configured" when a computer has enumerated it); "" to find it under
// /sys/class/udc.
inline std::string udc_state_file;

void start();
void stop();
Config current();
// Changes and saves the setting, all or nothing (as input/hid_setup). Blocking.
std::string apply(const Config &next);

struct Outcome {
	bool switched = false;    // the command was written
	bool confirmed = false;   // the switch reported the channel
	bool usb_ready = false;   // the new computer's USB came up in time
	std::string warning;      // what did not go as it should although the switch was made
	// The switch cannot say that it followed: the input stays stopped until confirm() says which computer is there.
	bool needs_confirmation = false;
};
// Switches to channel (1..the number the switch has, and turned on): "" when the switch was made (see outcome for how sure that is), else why not.
// force: go on although the keys held on the current computer could not be released. Blocking for seconds: not
// from the loop thread.
std::string select(int channel, bool force = false, Outcome *outcome = nullptr);

// A person says that channel is the computer on the screen, when the switch could not: the input is given to it.
// "" when done, else why not (also when there was nothing to confirm). Blocking for seconds.
// id: the name of the hold the person was asked about (pendingId of the status): a confirmation of an earlier one
// is refused, since the switch was told something else since. 0 when nothing was asked: with a switch that never
// says where it is, a person can say so at any time (its own button was used).
std::string confirm(int channel, std::uint64_t id);

std::string status_json();
// The channel the switch is on, as it reports it or was last told; 0 when that is not known.
int channel_now();
// Whether the switch in use is pressed through this ATX output: it is not the computer's button then.
bool uses_output(const std::string &output);
// GET /api/kvm-switch, POST /api/kvm-switch/select (signed-in accounts); POST /api/kvm-switch/settings
// (administrators).
void add_routes(http::Router &router);

} // namespace nkos::kvmswitch
