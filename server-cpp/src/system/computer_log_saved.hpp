#pragma once

// The computer's log as it was at a crash, saved on the card (docs/COMPUTER-LOG.md): which signs are one crash, and its
// file, "MILLISECONDS-KIND.gz" with the time of the crash by the NanoKVM's clock and its kind.

#include "system/computer_log_core.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::system::computer_log {

// What tells of a crash: a stop screen or a panic, a computer that no longer answers, or the computer itself, which
// writes after its restart that it was not shut down.
inline constexpr std::string_view kinds[] = {"bsod", "panic", "silent", "restart"};

// The kind when the record tells of a crash, or "". restarted: the computer wrote it once it ran again.
std::string_view crash_sign(const Record &record, bool &restarted);

// Takes the signs of one crash together. Not for several threads at once.
class Crashes {
public:
	struct Sign {
		std::string id;  // of the crash
		bool first = false;
	};
	Sign sign(std::string_view kind, bool restarted, std::int64_t ms, Clock::time_point now);
	// The agent has sent something. True when it is back after a crash, once for each: the computer has started again.
	bool heard(Clock::time_point now);
	std::string id() const { return last ? last->id : ""; }
	// Nothing more belongs to the crash.
	void done(const std::string &id);

private:
	struct Crash {
		std::string id;
		Clock::time_point at;
		bool open = true, back = false;
	};
	std::optional<Crash> last;
	std::optional<Clock::time_point> heard_at;
};

struct Saved {
	std::string id, kind;
	std::int64_t time = 0;  // ms
	std::uint64_t bytes = 0;
};

// Every function but crash_time blocks on the card.
class Files {
public:
	static constexpr std::size_t kept = 5;
	static constexpr std::uint64_t reserve = 32ull << 20;  // stays free
	// A crash's file has the whole log and, added once, so much of what came after it.
	static constexpr std::size_t max_more = 512 * 1024, max_file = log_bytes + max_more;

	explicit Files(std::string dir) : dir(std::move(dir)) {}
	// Newest first.
	std::vector<Saved> list() const;
	// "" or why it is not saved. The oldest files go when there are too many.
	std::string save(const std::string &id, std::string_view lines) const;
	// Adds lines to a file that is there.
	std::string add(const std::string &id, std::string_view lines) const;
	std::optional<std::string> read(const std::string &id) const;
	bool remove(const std::string &id) const;

private:
	const std::string dir;
};

// The time of a crash by its id; none when it is not one.
std::optional<std::int64_t> crash_time(std::string_view id);

} // namespace nkos::system::computer_log
