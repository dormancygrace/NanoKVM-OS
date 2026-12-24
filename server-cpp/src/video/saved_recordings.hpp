#pragma once

// The recordings the incident recorder saves on the card when the computer crashed (recorder.hpp): MP4 files in
// /data/.nanokvm/recordings, a folder of the NanoKVM's own that the file page neither lists nor reaches. One crash is
// one recording of one or more parts, "SECONDS-KIND-PART.mp4" with the seconds since 1970 of the crash and its kind.
// A file being written ends with ".part". Every function blocks on the card: any thread but the loop's.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::video::saved {

// The newest are kept; a new one takes the place of the oldest.
inline constexpr std::size_t max_recordings = 5;
// Left free on the card.
inline constexpr std::uint64_t space_reserve = 256ull << 20;

struct Recording {
	std::string id;  // SECONDS-KIND
	std::string kind;  // bsod or panic
	std::int64_t at = 0;
	std::vector<std::uint64_t> parts;  // the size of each part, from part 1 on
};

struct Place {
	std::string data = "/data";
	bool card = true;  // refuse a directory that is not a mounted partition of its own
	std::uint64_t reserve = space_reserve;
	std::string folder() const { return data + "/.nanokvm/recordings"; }
};

std::string recording_id(std::int64_t at, std::string_view kind);
bool valid_id(std::string_view id);

// Newest first; empty without the card or the folder.
std::vector<Recording> list(const Place &place);
// Removes what an interrupted save left.
void clean(const Place &place);
// Makes room for a recording of `bytes`: the oldest go when there are too many or the card is too full. Nothing is
// removed when that would not be enough. "" or why there is no room.
std::string make_room(const Place &place, std::uint64_t bytes);
// "" also when it is already gone.
std::string remove(const Place &place, const std::string &id);
// A part's file open for reading, or -1. size is set.
int open_part(const Place &place, const std::string &id, std::size_t part, std::int64_t &size);

// One file on its way to the card: it has its name only once it is complete.
class Writer {
public:
	// nullptr with the error.
	static std::unique_ptr<Writer> create(const Place &place, const std::string &id, std::size_t part, std::string &error);
	~Writer();
	Writer(const Writer &) = delete;
	Writer &operator=(const Writer &) = delete;
	// "" or the error; the file goes with the writer then.
	std::string write(std::string_view data);
	std::string commit();

private:
	Writer() = default;
	int folder_ = -1, fd_ = -1;
	std::string name_, temp_;
	std::uint64_t unsynced_ = 0;
	bool committed_ = false;
};

} // namespace nkos::video::saved
