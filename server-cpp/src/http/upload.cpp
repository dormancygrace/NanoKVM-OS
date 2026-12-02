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
	// Allow bytes already in flight when the pause takes effect, bounded even if the peer keeps sending.
	constexpr auto queue_limit = queue_high + (1u << 20);
	if (data.size() > queue_limit - queued_) {
		error_ = "Upload buffer limit exceeded";
		return false;
	}
	if (queued_ + data.size() > queue_high && !holding_) {
		if (!pause_request_body(request_, true)) {
			error_ = "Could not pause the upload";
			return false;
		}
		holding_ = true;
	}
	queue_.emplace_back(data);
	queued_ += data.size();
	cv_.notify_one();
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

void FileWriter::resume()
{
	{
		std::lock_guard lock(mutex_);
		resume_pending_ = false;
		if (aborting_ || queued_ >= queue_low) return;
		holding_ = false;
	}
	if (request_open(request_) && !pause_request_body(request_, false)) resume_failed_();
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
		if (queued_ < queue_low && holding_ && !resume_pending_) {
			resume_pending_ = true;
			loop::post([weak = weak_from_this()] {
				if (auto self = weak.lock()) self->resume();
			});
		}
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
