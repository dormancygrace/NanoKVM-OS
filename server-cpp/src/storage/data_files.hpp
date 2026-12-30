#pragma once

// What the file page's routes share (data_files.cpp, file_jobs.cpp): the two places with files, /data and the memory
// card, paths below them, and the reasons a request fails with.

#include "storage/internal.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::http {
class Router;
struct Response;
}

namespace nkos::storage::files {

enum class Place { data, card };
// The query's "volume": "" or "data", "card".
bool parse_place(const std::string &value, Place &place);
// The card's sequence number as the page got it: not 0.
bool parse_sequence(const std::string &value, std::uint64_t &sequence);

// Where a file or a folder is: name is the path below the place's root, "." for the root itself. card: the insertion
// of the memory card (card::Disk::sequence) it was chosen on, 0 for whichever is in the slot.
struct Where {
	Place place = Place::data;
	std::string name = ".";
	std::uint64_t card = 0;
	std::string absolute() const;
	Where child(const std::string &entry) const { return {place, name == "." ? entry : name + "/" + entry, card}; }
};

// Why a request failed: the reason the page shows (the user disk's words, "inUse", "unavailable", "readOnly" and
// "tooLarge"), the detail for the log.
struct Failure {
	const char *reason = nullptr;
	std::string detail;
	explicit operator bool() const { return reason != nullptr; }
};
Failure errno_failure(const char *op, const Where &where, int e);
Failure error_failure(const char *op, const Where &where, const Error &e);
Failure path_failure();
void answer(http::Response &res, const Failure &f);

struct Fd {
	int fd = -1;
	Fd() = default;
	explicit Fd(int fd) : fd(fd) {}
	Fd(const Fd &) = delete;
	Fd &operator=(const Fd &) = delete;
	~Fd();
};

// The path below the root that value names, "." for the root: no empty, "." or ".." element and no NUL, so a path
// means what it reads; no element that ends with a dot, which exFAT drops (so "x." would be "x"); none of the
// NanoKVM's own entries.
bool parse_path(const std::string &value, Where &where);
// One element of a path: a new name.
bool parse_name(const std::string &value, Place place, bool top);
std::string base_name(const std::string &name);
std::string folder_of(const std::string &name);

// The place's root; "changed" when where was chosen on another card.
Failure open_root(Fd &root, const Where &where);
Failure same_card(int root, const Where &where);
// The first element of the name is not the capture settings.
Failure guard_top(int root, const Where &where);
// The place opened for one operation, and the first element of the name checked.
Failure open_checked(Fd &root, const Where &where);
// The directory that holds where (beneath root), and its last element.
struct Parent {
	Fd dir;
	std::string base;
};
Failure open_parent(int root, const Where &where, Parent &p);

// What is on its way to a place: a file or a folder in the place's staging folder, which gets its name at the end
// without replacing anything there and is removed if it does not get that far.
struct Staged {
	Where where;
	Fd root, stage;
	Parent parent;
	std::string temp;
	bool published = false;
	bool synced = false;   // the name is on the card too, not only what it holds

	// Refuses a name that exists. opened: the place's root when the caller has it, which this borrows.
	Failure open(int opened = -1);
	// Bytes the place has room for beside the reserve.
	Failure room(std::uint64_t &bytes) const;
	Failure publish();
	~Staged();
};
inline constexpr std::uint64_t space_reserve = 16ull << 20;   // left free on the card

std::string random_text();
// Removes name in the open folder dir, a folder with everything in it. each is asked before every file: a failure
// ends it there. go_on is asked before every entry, folders too.
Failure remove_tree(int dir, const std::string &name, const Where &where, const std::function<Failure(const std::string &path)> &each = {},
                    const std::function<Failure()> &go_on = {}, int depth = 0);
// Gives an entry another place on the same file system, replacing nothing; an image in a virtual drive, also below a
// folder, stays where it is.
Failure move_entry(int from_root, const Where &from, int to_root, const Where &to);
// The file is in no virtual drive. For remove_tree, which holds the gadget lock.
Failure unused_file(const std::string &path);
// more: asked before each name is kept, with its length; false ends the reading there.
Failure names_in(int dir, const Where &where, std::vector<std::string> &names, const std::function<bool(std::size_t length)> &more = {});
bool sync_directory(int fd, const Where &where);
// For a check: a place's root instead of the card's data partition and the memory card.
inline std::function<Failure(Fd &root, Place place)> root_for_check;

// Copying, moving and deleting files and whole folders (file_jobs.cpp).
enum class Operation { copy, move, remove };
struct Job {
	Operation operation = Operation::copy;
	std::vector<Where> items;
	Where folder;   // where copies and moved items go
};
// Runs a job to its end on the calling thread; job_status() tells how it went, as GET /api/files/job does.
void run_job(const Job &job);
std::string job_status();
void add_job_routes(http::Router &router);

} // namespace nkos::storage::files
