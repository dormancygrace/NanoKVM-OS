#include "usb/requests.hpp"

#include "common/json_read.hpp"

namespace nkos::usb {

namespace {

struct IdentityJson {
	std::string vendorId, productId, manufacturer, product, serialNumber;
};
struct CompositionJson {
	std::optional<bool> keyboard, relative, absolute, network, disk, serial, audio, userDisk, printer, webcam, agent;
	std::string mode, revision;
	std::optional<IdentityJson> identity;
	std::optional<StorageIdentity> storageIdentity;
};
struct DeviceJson {
	std::string device;
};
struct RoleJson {
	std::string role;
};
struct FlagJson {
	std::optional<bool> enabled, expectedEnabled;
};
struct ModeJson {
	std::string mode;
};
struct ImageDrivesJson {
	std::optional<int> count, expected, expectedVisible;
};

} // namespace

bool bind_composition(std::string_view body, CompositionRequest &r)
{
	r = {};
	CompositionJson in;
	if (!json::read(in, body)) return false;
	r.keyboard = in.keyboard, r.relative = in.relative, r.absolute = in.absolute, r.network = in.network;
	r.disk = in.disk, r.serial = in.serial, r.audio = in.audio, r.printer = in.printer, r.webcam = in.webcam,
	r.agent = in.agent, r.user_disk = in.userDisk;
	r.mode = in.mode, r.revision = in.revision;
	if (in.identity)
		r.identity = Identity{in.identity->vendorId, in.identity->productId, in.identity->manufacturer, in.identity->product,
		                      in.identity->serialNumber};
	r.storage_identity = in.storageIdentity;
	return r.keyboard && r.relative && r.absolute && r.network && r.disk && r.serial && r.audio &&
	       (r.mode == "normal" || r.mode == "hid-only") && !r.revision.empty();
}

bool bind_device(std::string_view body, std::string &device)
{
	DeviceJson in;
	bool ok = json::read(in, body);
	device = ok ? in.device : "";
	return !device.empty();
}

bool bind_role(std::string_view body, std::string &role)
{
	RoleJson in;
	bool ok = json::read(in, body);
	role = ok ? in.role : "";
	return role == "gadget" || role == "host" || role == "off";
}

bool bind_image_drives(std::string_view body, int &count, int &expected, std::optional<int> &expected_visible)
{
	ImageDrivesJson in;
	if (!json::read(in, body) || !in.count || !in.expected) return false;
	expected_visible = in.expectedVisible;
	if (expected_visible && (*expected_visible < 1 || *expected_visible > image_drive_limit)) return false;
	count = *in.count, expected = *in.expected;
	return count >= 1 && count <= image_drive_limit && expected >= 1 && expected <= image_drive_limit;
}

bool bind_flag(std::string_view body, bool &enabled, bool &expected)
{
	FlagJson in;
	if (!json::read(in, body) || !in.enabled || !in.expectedEnabled) return false;
	enabled = *in.enabled;
	expected = *in.expectedEnabled;
	return true;
}

bool bind_mode(std::string_view body, std::string &mode)
{
	ModeJson in;
	bool ok = json::read(in, body);
	mode = ok ? in.mode : "";
	return ok;
}

} // namespace nkos::usb
