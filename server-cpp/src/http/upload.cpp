#include "http/upload.hpp"

#include "common/loop.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace nkos::http {

namespace {
constexpr std::size_t queue_high = 16u << 20, queue_low = 8u << 20;
}

std::shared_ptr<FileWriter> FileWriter::open(const std::string &path, int flags, unsigned mode, std::string &error)
{
	int fd = ::open(path.c_str(), flags | O_WRONLY | O_CLOEXEC, mode);
	if (fd < 0) {
		error = std::strerror(errno);
		return nullptr;
	}
	std::shared_ptr<FileWriter> w(new FileWriter);
	w->fd_ = fd;
	w->thread_ = std::thread([raw = w.get()] { raw->run(); });
	return w;
}

FileWriter::~FileWriter()
{
	{
		std::lock_guard lock(mutex_);
		aborting_ = true;
	}
	cv_.notify_all();
	if (thread_.joinable()) thread_.join();
	if (fd_ >= 0) ::close(fd_);
}

bool FileWriter::write(std::string_view data)
{
	std::unique_lock lock(mutex_);
	if (!error_.empty()) return false;
	if (aborting_ || finishing_) return true;
	queue_.emplace_back(data);
	queued_ += data.size();
	cv_.notify_one();
	// The card is slower than the network: the request waits, not the loop (see the header).
	if (queued_ > queue_high && request_ && !holding_ && pause_request_body(request_, true)) holding_ = true;
	return true;
}

std::string FileWriter::failure()
{
	std::lock_guard lock(mutex_);
	return error_;
}

void FileWriter::finish(std::function<void(const std::string &)> done)
{
	{
		std::lock_guard lock(mutex_);
		finishing_ = true;
		done_ = std::move(done);
	}
	cv_.notify_one();
}

void FileWriter::abort()
{
	{
		std::lock_guard lock(mutex_);
		aborting_ = true;
		done_ = nullptr;
	}
	cv_.notify_one();
}

void FileWriter::run()
{
	while (true) {
		std::string chunk;
		{
			std::unique_lock lock(mutex_);
			cv_.wait(lock, [this] { return !queue_.empty() || finishing_ || aborting_; });
			if (aborting_) return;
			if (queue_.empty()) break;  // finishing, all written
			chunk = std::move(queue_.front());
			queue_.pop_front();
		}
		std::string failure;
		for (std::size_t off = 0; off < chunk.size();) {
			ssize_t n = ::write(fd_, chunk.data() + off, chunk.size() - off);
			if (n < 0 && errno == EINTR) continue;
			if (n <= 0) {
				failure = n < 0 ? std::strerror(errno) : "short write";
				break;
			}
			off += static_cast<std::size_t>(n);
			written_ += static_cast<std::uint64_t>(n);
		}
		std::lock_guard lock(mutex_);
		queued_ -= chunk.size();
		if (!failure.empty() && error_.empty()) {
			// Nothing more is written; finish() or abort() reports it. write() queues nothing after an error.
			error_ = failure;
			queue_.clear();
			queued_ = 0;
		}
		// The request may be gone by the time this runs on the loop; resuming one that is gone does nothing.
		if (queued_ < queue_low && holding_.exchange(false))
			loop::post([id = request_] { pause_request_body(id, false); });
	}
	std::string result;
	{
		std::lock_guard lock(mutex_);
		result = error_;
	}
	if (result.empty() && ::fsync(fd_) != 0) result = std::strerror(errno);
	std::function<void(const std::string &)> done;
	{
		std::lock_guard lock(mutex_);
		done = std::move(done_);
	}
	if (done) loop::post([done = std::move(done), result] { done(result); });
}

} // namespace nkos::http
