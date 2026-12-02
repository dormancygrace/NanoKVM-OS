#pragma once

#include "http/router.hpp"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

namespace nkos::http {

// Writes to a file from a thread of its own. write() from the loop thread; done gets the result on the loop thread
// after finish() (empty error: written and synced), or nothing after abort(). write() never waits for the disk:
// with more than 16 MiB queued the writer holds the body of the request that feeds it (feeds(), see
// http::pause_request_body) and lets it go on once less than 8 MiB is queued, so a slow card slows that upload
// and nothing else on the loop. One further MiB accommodates input already on the wire.
class FileWriter : public std::enable_shared_from_this<FileWriter> {
public:
	// Opens path with flags (O_WRONLY and O_CLOEXEC are added) and mode; nullptr with error set when it fails.
	static std::shared_ptr<FileWriter> open(const std::string &path, int flags, unsigned mode, std::string &error);
	~FileWriter();
	// Queues data; false (with the reason in failure()) when writing or receive flow control fails: the caller stops the
	// upload then instead of reading the rest of the body for nothing.
	bool write(std::string_view data);
	std::string failure();
	// The request whose body is written here. Loop thread, before the first write.
	void feeds(std::uint64_t request_id, std::function<void()> resume_failed) {
		request_ = request_id;
		resume_failed_ = std::move(resume_failed);
	}
	// Whether the request is held for the disk now (a stall timer must not count that time). Loop thread.
	bool holding() const { return holding_; }
	void finish(std::function<void(const std::string &error)> done);
	void abort();
	std::uint64_t written() const { return written_; }
	int fd() const { return fd_; }

private:
	FileWriter() = default;
	void run();
	void resume();
	int fd_ = -1;
	std::thread thread_;
	std::mutex mutex_;
	std::condition_variable cv_;
	std::uint64_t request_ = 0;
	std::atomic<bool> holding_{false};
	bool resume_pending_ = false;
	std::function<void()> resume_failed_;
	std::deque<std::string> queue_;
	std::size_t queued_ = 0;
	bool finishing_ = false, aborting_ = false;
	std::string error_;
	std::function<void(const std::string &)> done_;
	std::uint64_t written_ = 0;
};

} // namespace nkos::http
