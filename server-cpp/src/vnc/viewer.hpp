#pragma once

// The viewers of the VNC server on the loop thread: each one's share of the picture and its keyboard and mouse. Loop
// thread only.

#include "vnc/link.hpp"
#include "vnc/rfb.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nkos::vnc::viewer {

struct Input {
	enum class Kind { key, pointer } kind = Kind::key;
	bool down = false;                          // key
	std::uint32_t keysym = 0, scancode = 0;     // key
	std::uint16_t buttons = 0;                  // pointer: RFB's bits 0..8
	std::uint16_t x = 0, y = 0;                 // pointer, in the picture of width x height
	std::uint16_t width = 0, height = 0;
};

// A connection signed in; id is its number until close(id).
void open(std::uint64_t id, std::shared_ptr<Link> link, std::string address, bool encrypted);
void close(std::uint64_t id);
void close_all();
// What its client understands: decides how the picture goes to it.
void set_encodings(std::uint64_t id, const rfb::Encodings &encodings);
// The next picture must need none before it.
void refresh(std::uint64_t id);
void input(std::uint64_t id, const std::vector<Input> &events);
// The computer's keyboard layout, for the viewers that send characters (input/keyboard_routes.hpp).
void set_layout(const std::string &layout);
// The size the picture will most likely have.
std::pair<std::uint16_t, std::uint16_t> expected_size();

// [{"address","encrypted","picture":"h264"|"jpeg"|"","control":bool,"since":<unix seconds>}], in the order they came.
std::string list_json();

} // namespace nkos::vnc::viewer
