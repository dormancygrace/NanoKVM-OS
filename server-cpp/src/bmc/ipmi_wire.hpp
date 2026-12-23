#pragma once

// What the parts of the IPMI server share: function numbers, completion codes, byte order.

#include "bmc/ipmi_sensors.hpp"

namespace nkos::bmc::ipmi {

inline constexpr std::uint8_t net_fn_chassis = 0x00, net_fn_sensor = 0x04, net_fn_app = 0x06, net_fn_storage = 0x0A,
                       net_fn_transport = 0x0C;
inline constexpr std::uint8_t priv_operator = 3;
// Completion codes.
inline constexpr std::uint8_t cc_ok = 0x00, cc_node_busy = 0xC0, cc_invalid_command = 0xC1, cc_request_too_short = 0xC7,
                       cc_reservation_cancelled = 0xC5, cc_out_of_range = 0xC9, cc_not_present = 0xCB,
                       cc_invalid_field = 0xCC, cc_insufficient_priv = 0xD4, cc_not_in_this_state = 0xD5, cc_priv_exceeded = 0x81;

inline std::uint32_t le32(const Bytes &b, std::size_t at)
{
	return static_cast<std::uint32_t>(b[at]) | static_cast<std::uint32_t>(b[at + 1]) << 8 |
	       static_cast<std::uint32_t>(b[at + 2]) << 16 | static_cast<std::uint32_t>(b[at + 3]) << 24;
}

inline Bytes le32(std::uint32_t v)
{
	return {static_cast<std::uint8_t>(v), static_cast<std::uint8_t>(v >> 8), static_cast<std::uint8_t>(v >> 16),
	        static_cast<std::uint8_t>(v >> 24)};
}

inline void append(Bytes &out, const Bytes &more) { out.insert(out.end(), more.begin(), more.end()); }

inline Bytes le16(std::size_t v) { return {static_cast<std::uint8_t>(v), static_cast<std::uint8_t>(v >> 8)}; }

} // namespace nkos::bmc::ipmi
