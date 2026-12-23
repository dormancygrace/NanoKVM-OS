#include "http/upload.hpp"

#include "common/loop.hpp"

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

WriteError FileWriter::write(std::string_view data)
{
	std::unique_lock lock(mutex_);
	if (error_) return error_;
	if (aborting_ || finishing_ || data.empty()) return {};
	// Allow bytes already in flight when the pause takes effect, bounded even if the peer keeps sending.
	constexpr auto queue_limit = queue_high + (1u << 20);
	if (data.size() > queue_limit - queued_) {
		error_ = {"Upload buffer limit exceeded"};
		return error_;
	}
	if (queued_ + data.size() > queue_high && !holding_) {
		if (!pause_request_body(request_, true)) {
			error_ = {"Could not pause the upload"};
			return error_;
		}
		holding_ = true;
	}
	queue_.emplace_back(data);
	queued_ += data.size();
	cv_.notify_one();
	return {};
}

void FileWriter::finish(std::function<void(const WriteError &)> done)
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

bool FileWriter::resume()
{
	{
		std::lock_guard lock(mutex_);
		resume_pending_ = false;
		if (aborting_ || !holding_ || queued_ >= queue_low) return true;
		holding_ = false;
	}
	return !request_open(request_) || pause_request_body(request_, false);
}

WriteError FileWriter::put(std::string_view data)
{
	for (std::size_t off = 0; off < data.size();) {
		ssize_t n = ::write(fd_, data.data() + off, data.size() - off);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) {
			int code = n < 0 ? errno : EIO;
			return {n < 0 ? std::strerror(code) : "short write", code};
		}
		off += static_cast<std::size_t>(n);
		written_ += static_cast<std::uint64_t>(n);
	}
	return {};
}

void FileWriter::run()
{
	// One queued piece can become many: an abort ends it in between.
	const Out out = [this](std::string_view data) {
		{
			std::lock_guard lock(mutex_);
			if (aborting_) return WriteError{"aborted"};
		}
		return put(data);
	};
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
		WriteError failure = filter_ ? filter_(chunk, false, out) : put(chunk);
		std::lock_guard lock(mutex_);
		queued_ -= chunk.size();
		if (failure) {
			// Nothing more is written; finish() or abort() reports it. write() queues nothing after an error.
			if (!error_) error_ = std::move(failure);
			queue_.clear();
			queued_ = 0;
		}
		if (!aborting_ && queued_ < queue_low && holding_ && !resume_pending_) {
			resume_pending_ = true;
			loop::post(drained_);
		}
	}
	WriteError result;
	{
		std::lock_guard lock(mutex_);
		result = error_;
	}
	if (!result && filter_) result = filter_({}, true, out);
	if (!result && ::fsync(fd_) != 0) {
		int code = errno;
		result = {std::strerror(code), code};
	}
	std::function<void(const WriteError &)> done;
	{
		std::lock_guard lock(mutex_);
		done = std::move(done_);
	}
	if (done) loop::post([done = std::move(done), result] { done(result); });
}

} // namespace nkos::http
