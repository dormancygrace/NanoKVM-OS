#pragma once

// Key names of the AI tools: MCP's press_keys (KeyboardEvent.code names, service/mcp/keyboard.go), the agent's
// kvm_actions hotkey (codes, aliases and single characters). The typing tool takes the keyboard layouts of
// input/keyboard_routes.hpp.

#include <cstdint>
#include <string>
#include <string_view>

namespace nkos::ai {

// MCP's modifierMap and keyCodeMap.
bool mcp_modifier(std::string_view name, std::uint8_t &bit);
bool mcp_key_code(std::string_view name, std::uint8_t &code);

// A key of the agent's hotkey: the HID value and whether it is a modifier; error "unsupported key: ..." / "empty key".
bool hotkey_key(const std::string &key, std::uint8_t &code, bool &modifier, std::string &error);

} // namespace nkos::ai
