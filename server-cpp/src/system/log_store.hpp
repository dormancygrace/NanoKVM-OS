#pragma once

// The logs of this boot in RAM (docs/LOGS.md). A log is a run of files on tmpfs, so it outlives the server: a restart, an
// exec or a crash continues it. The server appends its own lines; the system log and the kernel's are copied from
// syslogd's small files and the kernel's ring once a minute and before somebody reads them.

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <string_view>

namespace nkos::system::logs {

// The bytes of a log have positions, counted from the first of this boot. Each file is named by the position of its
// first byte, <dir>/<name>.<position>, so nothing else has to be kept. Files begin with a line.
class Store {
public:
	static constexpr std::size_t files = 4;

	Store(std::string dir, std::string name, std::size_t limit);
	~Store();
	Store(const Store &) = delete;
	Store &operator=(const Store &) = delete;

	// Safe from any thread. Above the limit the oldest file goes.
	void append(std::string_view text);
	std::uint64_t begin() const;
	std::uint64_t end() const;
	std::size_t limit() const { return files * part_limit; }
	// The bytes from a position; the position moves up to the oldest byte still there.
	std::string read(std::uint64_t &from) const;

private:
	struct Part {
		std::uint64_t at = 0;
		std::size_t size = 0;
	};
	std::string path(const Part &part) const;
	bool next();

	const std::string prefix;
	const std::size_t part_limit;
	mutable std::mutex mutex;
	std::deque<Part> parts;
	int fd = -1;
};

// Where the copy of syslogd's files stands.
struct FileCursor {
	std::uint64_t inode = 0, offset = 0;
};
// Appends the whole lines that <dir>/messages, and messages.0 that it was rotated to, got since. False without files.
bool copy_syslog(const std::string &dir, FileCursor &cursor, Store &out);

// A record of /dev/kmsg as the kernel log shows it, "<6>[   12.345678] text", and its sequence number; "" for none.
std::string kernel_line(std::string_view record, std::uint64_t &sequence);

// The kernel's ring by /dev/kmsg.
class KernelLog {
public:
	~KernelLog();
	// Appends the records from next on, and moves it. False when the ring cannot be read.
	bool copy(std::uint64_t &next, Store &out);

private:
	int fd = -1;
};

} // namespace nkos::system::logs
