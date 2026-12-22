#pragma once

// The UART protocol of the XH-HK4401 four-port HDMI and USB KVM switch (the wire the switch's button unit plugs
// into), written from the protocol's observed behaviour; nothing here touches a device. docs/XH-HK4401.md says
// where each fact comes from and what only the hardware can tell.
//
// The switch is told a channel with a short ASCII string and says which channel is active with "G0<n>gA". Units
// differ in which command they take and in when they speak; the variants are numbered as PiKVM's driver numbers
// them:
//   1  command "SW<n>\r\nAG0<n>gA"; the switch reports its channel every second or two, as "AG0<n>gA".
//   2  command "G0<n>gA" and a NUL; the switch reports only when its own buttons are pressed, as the same bytes.
//      A switch told over the UART says nothing: the change cannot be confirmed.
//   3  command "SW<n>\r\n"; the switch reports its channel every second or so, as "G0<n>gA".
// Every variant's report contains "G0<n>gA", so one parser reads them all. There is no command that asks for the
// channel, and no answer other than the report.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace nkos::kvmswitch::xh_hk4401 {

// The digit of the protocol carries channels 1 to 8. The XH-HK4401 has four; its relatives with the same wire have
// two or eight, so the number is a setting.
inline constexpr int max_channels = 8;
inline constexpr int default_channels = 4;
constexpr bool valid_channels(int n) { return n == 2 || n == 4 || n == 8; }
inline constexpr int default_baud = 19200;

enum class Variant { v1 = 1, v2 = 2, v3 = 3 };
constexpr bool valid_variant(int v) { return v >= 1 && v <= 3; }

// The bytes that select channel (1..channels) in out; their number, 0 for a channel that does not exist.
std::size_t build_select(Variant variant, int channel, std::array<std::uint8_t, 16> &out, int channels = default_channels);

// Whether a switch of this variant reports its channel by itself (so that a commanded change can be confirmed and
// a silent switch be told from a working one).
constexpr bool reports_periodically(Variant variant) { return variant != Variant::v2; }

// Finds the reports in the switch's bytes, in whatever pieces they come. Holds five bytes at most; anything that
// is not a report (noise, the prefix or terminator of another variant, a report of a channel this switch does not
// have) is passed over.
class Parser {
public:
	// The channel (1..channels) of the last report completed by bytes, 0 when none was; count (when given) gets the number
	// of reports completed.
	int feed(std::span<const std::uint8_t> bytes, int *count = nullptr);
	void reset() { matched_ = 0; }
	std::uint64_t reports = 0, ignored = 0;
	int channels = default_channels;  // how many this switch has

private:
	int matched_ = 0;       // how much of "G0<n>gA" has been seen
	std::uint8_t digit_ = 0;
};

} // namespace nkos::kvmswitch::xh_hk4401
