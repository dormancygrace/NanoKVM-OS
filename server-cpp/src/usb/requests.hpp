#pragma once

// The USB requests: a JSON body read into its fields and checked. Each returns false for a body that is not the
// request (not JSON, a field of another type, a required field missing or out of its values).

#include "usb/gadget.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace nkos::usb {

// The original seven device fields, mode (normal or hid-only) and revision are required. Printer, webcam and
// agent are optional for older clients.
struct CompositionRequest {
	std::optional<bool> keyboard, relative, absolute, network, disk, serial, audio, printer, webcam, agent;
	std::string mode, revision;
	std::optional<Identity> identity;
	std::optional<StorageIdentity> storage_identity;
	std::optional<bool> user_disk;
};
bool bind_composition(std::string_view body, CompositionRequest &out);

// {"device": name}, required.
bool bind_device(std::string_view body, std::string &device);
// {"role": gadget, host or off}.
bool bind_role(std::string_view body, std::string &role);
// {"enabled", "expectedEnabled"}, both required.
bool bind_flag(std::string_view body, bool &enabled, bool &expected);

// Desired and expected configured counts, plus the optional number of visible drives when confirmed.
bool bind_image_drives(std::string_view body, int &count, int &expected, std::optional<int> &expected_visible);

// {"mode": text}.
bool bind_mode(std::string_view body, std::string &mode);

} // namespace nkos::usb
