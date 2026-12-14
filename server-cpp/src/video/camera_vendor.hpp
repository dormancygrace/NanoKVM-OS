#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Settings a USB camera keeps in a UVC extension unit of its maker's, beside the standard controls V4L2 shows. Each
// is one byte of an extension unit register, read and written with UVCIOC_CTRL_QUERY; the table in camera_vendor.cpp
// says which byte, for which camera. The camera page shows them with the V4L2 controls, under ids outside V4L2's.
namespace nkos::video::camera::vendor {

struct Choice {
	std::int64_t value = 0;
	std::string name;
};

// type: menu, boolean or button (write-only: the camera does not report the setting; one button per value).
// value: the byte the camera reports; for a menu, a byte no entry names leaves the menu without a value.
struct Control {
	std::uint32_t id = 0;
	std::string name;
	std::string type;
	std::int64_t defaultValue = 0, value = 0;
	std::vector<Choice> menu;
};

// True for the ids of vendor controls.
bool owns(std::uint32_t id);

// The vendor controls of the camera at the USB device directory usb (sysfs), read through fd, its capture node.
// Empty for cameras the table does not know. Blocks on USB control transfers: pool thread. known: the values last
// read or written, without reading the camera again (a register read takes the C200 about 30 ms; only a vendor write
// changes them).
std::vector<Control> controls(int fd, const std::string &usb, bool known = false);

// Writes vendor control id; for a menu or boolean, value is the byte. streaming: the server's capture of the camera runs.
// Empty on success, otherwise why not. The caller serializes writes to the camera.
std::string set(int fd, const std::string &usb, std::uint32_t id, std::int64_t value, bool streaming);

} // namespace nkos::video::camera::vendor
