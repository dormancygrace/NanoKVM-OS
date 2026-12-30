#pragma once

// Copies the NanoKVM makes to the memory card of a Pro by itself, in the folder NanoKVM: a settings backup every day
// or week (encrypted, as the page Settings recovery makes and restores it), the recordings of the computer's crashes
// and the NanoKVM's own kernel crashes, and the logs. Once a minute it looks what is due; what the card already has
// tells that, so a new card gets everything at once. An ejected card stays as it is.
//
//   GET  /api/storage/card/copies       the choice, and of the card in the slot when something
//                                       was last copied, when all was last seen there, and why the last pass failed
//   POST /api/storage/card/copies       sets it (the password confirmed: a backup holds every key of the device)
//   POST /api/storage/card/copies/run   copies now, with a new settings backup

#include "http/router.hpp"

#include <cstdint>
#include <string>

namespace nkos::storage::copies {

struct Choice {
	bool settings = false;
	std::string every = "day";   // or week
	std::string password;        // of the settings backups
	bool recordings = false;     // and kernel crashes
	bool logs = false;
	bool any() const { return settings || recordings || logs; }
};

// The place to copy to: a card's folder, by its open directory.
struct Target {
	std::string folder;
	std::uint64_t card = 0;   // its sequence number
};
// Every kind on its own: a reason for the page, "" when all is copied. made: set when something was copied now. Only what
// has the name and the type of such a copy ever makes room for a newer one.
std::string copy_settings(const Choice &choice, const Target &to, std::int64_t now, bool always, bool &made);
// recordings: a folder of files; crashes: one of folders of files.
std::string copy_crashes(const std::string &recordings, const std::string &crashes, const Target &to, bool &made);

void add_routes(http::Router &router);

} // namespace nkos::storage::copies
