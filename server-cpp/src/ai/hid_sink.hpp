#pragma once

// Where the AI families' HID reports go: the server writes them to the USB gadget (keyboard /dev/hidg0, relative
// mouse /dev/hidg1, absolute mouse /dev/hidg2, and media keys: report-ID reports on /dev/hidg2, input/hid.hpp)
// through the input lane of the AI operation, the differential check records them.

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nkos::input::control {
class Cancel;
}

namespace nkos::ai {

enum class HidDevice { keyboard, relative, absolute, media };
// What became of a report: written to the computer; failed (a write was tried: what the computer got is
// uncertain; error says why); off (not sent: its USB function is off); refused (not sent: its operation was
// cancelled before the report's turn came); dropped (not sent: an earlier report of the same queue failed and the
// ones behind it were discarded).
// not_read: the report timed out waiting for the computer (or was dropped behind one that did): it was not sent.
enum class HidWrite { written, failed, off, refused, dropped, not_read };

struct HidSink {
	virtual ~HidSink() = default;
	// Writes one report now and waits for the result; false with error when it was not written. operation: the AI
	// operation whose report it is (a cancelled one's reports are not written); nullptr for none.
	virtual bool write(HidDevice device, const std::vector<std::uint8_t> &report,
	                   const std::shared_ptr<input::control::Cancel> &operation, std::string &error) = 0;
	// The same, for a writer that counts what reached the computer: a report for a function that is off is told
	// apart from a written one. The device's state is read by the writer at the write, not before.
	virtual HidWrite write_checked(HidDevice device, const std::vector<std::uint8_t> &report,
	                               const std::shared_ptr<input::control::Cancel> &operation, std::string &error) = 0;
	// Writes without waiting (errors are only logged).
	virtual void post(HidDevice device, std::vector<std::uint8_t> report) = 0;
};

// The gadget, through one lane of the HID writers (mcp_routes.cpp).
HidSink &gadget_hid();

} // namespace nkos::ai
