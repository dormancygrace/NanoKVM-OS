#pragma once

#include "http/router.hpp"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace nkos::http {

struct WriteError {
	std::string message;
	int file_errno = 0;  // Set for disk I/O errors only.
	explicit operator bool() const { return !message.empty(); }
};

// Writes to a file from a thread of its own. write() from the loop thread; done gets the result on the loop thread
// after finish() (empty error: written and synced), or nothing after abort(). write() never waits for the disk:
// with more than 16 MiB queued the writer holds the body of the request that feeds it (feeds(), see
// http::pause_request_body) and lets it go on once less than 8 MiB is queued, so a slow card slows that upload
// and nothing else on the loop. One further MiB accommodates input already on the wire.
class FileWriter {
public:
	// Opens path with flags (O_WRONLY and O_CLOEXEC are added) and mode; nullptr with error set when it fails.
	static std::shared_ptr<FileWriter> open(const std::string &path, int flags, unsigned mode, std::string &error);
	~FileWriter();
	// Queues data or returns the disk or flow-control error that stopped the upload.
	WriteError write(std::string_view data);
	// Set before the first write. The drain callback runs on the loop and calls resume() while the sink is active.
	void feeds(std::uint64_t request_id, std::function<void()> drained) {
		request_ = request_id;
		drained_ = std::move(drained);
	}
	bool resume();
	// Turns what is queued into what the file gets, on the writer's thread: once per queued piece, then with an empty
	// piece and end set. Set before the first write.
	using Out = std::function<WriteError(std::string_view data)>;
	void through(std::function<WriteError(std::string_view data, bool end, const Out &out)> filter) { filter_ = std::move(filter); }
	// Whether the request is held for the disk now (a stall timer must not count that time). Loop thread.
	bool holding() const { return holding_; }
	void finish(std::function<void(const WriteError &error)> done);
	void abort();
	// Bytes on the disk so far (the writer's thread counts them; any thread reads).
	std::uint64_t written() const { return written_.load(); }
	int fd() const { return fd_; }

private:
	FileWriter() = default;
	void run();
	WriteError put(std::string_view data);
	int fd_ = -1;
	std::thread thread_;
	std::mutex mutex_;
	std::condition_variable cv_;
	std::uint64_t request_ = 0;
	std::atomic<bool> holding_{false};
	bool resume_pending_ = false;
	std::function<void()> drained_;
	std::function<WriteError(std::string_view, bool, const Out &)> filter_;
	std::deque<std::string> queue_;
	std::size_t queued_ = 0;
	bool finishing_ = false, aborting_ = false;
	WriteError error_;
	std::function<void(const WriteError &)> done_;
	std::atomic<std::uint64_t> written_{0};
};

} // namespace nkos::http
