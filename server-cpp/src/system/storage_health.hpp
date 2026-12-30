#pragma once

// The disks of the device (System > Device): the SD card on the boards with an SG2002, the eMMC and a memory card on a
// Pro. What they are, how worn the eMMC says it is, a speed test and a check that reads every sector.
//
//   GET  /api/system/storage         the disks, and the test that runs or ran last
//   POST /api/system/storage/speed   disk=mmcblk0, sequence=N of the disk that was shown: writes and reads a file of 64 MiB there
//   POST /api/system/storage/check   the same: reads the whole disk; changes nothing on it
//   POST /api/system/storage/cancel

#include "http/router.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nkos::system::storage_health {

struct Disk {
	std::string name;            // mmcblk0
	std::string type;            // SD or eMMC
	std::string model, date;     // date: MM/YYYY
	std::uint64_t bytes = 0, sequence = 0;
	bool system = false;         // NanoKVM OS runs from it
	// What an eMMC of version 5.0 or later says: the used part of its life in steps of 10 %, 1 to 10, and 11 past it,
	// of its two kinds of memory (0: unknown), and its spare blocks: 1 enough, 2 80 % used, 3 90 % used.
	int life_a = 0, life_b = 0, spare = 0;
};
std::vector<Disk> disks(const std::string &sys_block = "/sys/block");

// Both tell their progress, and end when it answers false.
using Progress = std::function<bool(std::uint64_t bytes)>;
struct Speed {
	std::uint64_t write = 0, read = 0;   // bit/s
	std::string reason;                  // "" when all went well
};
// In a file that has no name any more, in the open directory.
Speed measure(int directory, const Progress &reading, const Progress &writing);
struct Check {
	std::uint64_t bad = 0;    // areas of 1 MiB that cannot be read
	std::string reason;
};
// there: whether the disk is still the same one. A trouble that says nothing about the disk's sectors is a reason, and
// counts no area.
Check read_all(int disk, std::uint64_t bytes, const Progress &progress, const std::function<bool()> &there);

void add_routes(http::Router &router);

} // namespace nkos::system::storage_health
