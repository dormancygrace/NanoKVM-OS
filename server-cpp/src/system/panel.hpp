#pragma once
// The NanoKVM Pro's mini-display asks the server for what its menu cannot do alone (kvm_system draws the menu; a
// knob drives it): the connected computer's power and reset buttons, behind a code of four digits, and the channel
// of the KVM switch. It asks over a local socket (/run/nanokvm/panel.sock, the root user's), one request a
// connection, a line of text each way:
//   status                          ok <buttons 0|1> <code set 0|1> <power LED -1|0|1> <channels> <channel>, then a
//                                   line per channel: <turned on 0|1> <name>
//   unlock <code>                   ok | wrong | locked <seconds> | error <why>
//   press power|power-long|reset <code>   the same
//   channel <n>                     ok | error <why>
// Three wrong codes in a row lock the code for a minute. Without a code set, every code is wrong.
#include <string>
#include <string_view>

namespace nkos::system::panel {

// Listens on a device with the mini-display; does nothing elsewhere.
void start();
void stop();

// The code (/etc/nkos/lcd_code holds its hash). set_code: four digits, or "" to remove it; "" or the error. Slow (it
// hashes): off the event loop.
bool code_set();
std::string set_code(std::string_view code);

} // namespace nkos::system::panel
