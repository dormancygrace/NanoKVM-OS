#pragma once

// The logs saved on the card, of three boots: <dir>/{current,previous,older}/{boot.json,system.log,kernel.log,
// application.log} (docs/LOGS.md). Only a save writes there, and the move of the slots at the first start of a boot.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::system::logs {

struct SavedBoot {
	std::string slot;
	std::int64_t started_at = 0, saved_at = 0;  // ms
};
struct SavedLog {
	std::string content;
	bool truncated = false;
	std::int64_t saved_at = 0;
};

// What of lines comes after the last line of saved; all of it when that line is not there.
std::string_view lines_after(std::string_view saved, std::string_view lines);

// Not for several threads at once.
class Archive {
public:
	static constexpr std::size_t file_limit = 2 * 1024 * 1024, kept = file_limit / 2;

	// reserve: on a card with other people's files. So much stays free there, and a slot with anything in it that is not
	// from here, or that cannot be read, stays as it is: rotate and prepare fail then.
	Archive(std::string dir, std::string boot, std::uint64_t reserve = 0) : dir(std::move(dir)), boot(std::move(boot)), reserve(reserve) {}

	// Moves what an earlier boot saved on by one slot; nothing when it is done or there is nothing.
	bool rotate();
	// Before a save: this boot's slot. created: it was not there.
	bool prepare(std::int64_t started_at, bool &created);
	// Appends lines to current/<source>.log, or makes the file anew. At the limit the newest half stays.
	bool write(const std::string &source, std::string_view lines, bool anew);
	bool has(const std::string &source) const;
	// Why the last of these failed.
	enum class Trouble { io, space, foreign };
	Trouble trouble() const { return trouble_; }

	std::vector<SavedBoot> boots() const;
	std::optional<SavedLog> read(const std::string &slot, const std::string &source) const;

private:
	std::optional<std::string> boot_of(const std::string &slot, std::int64_t &started_at) const;

	// The names in a slot, none when it is not there. On a card false too when anything in it is not from here.
	bool contents(const std::string &slot, std::vector<std::string> &names);
	bool remove_slot(const std::string &slot);
	bool room(std::uint64_t bytes);

	const std::string dir, boot;
	const std::uint64_t reserve;
	Trouble trouble_ = Trouble::io;
};

} // namespace nkos::system::logs
