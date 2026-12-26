#pragma once

// What a connection (the VNC thread) and its viewer (the loop thread) hand each other: the pictures waiting to be
// sent, and what each side has to know of the other to pace them.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <utility>

#include <sys/eventfd.h>
#include <unistd.h>

namespace nkos::vnc {

// Wakes the VNC thread's poll. Any thread.
class Wake {
public:
	Wake() : fd_(::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK)) {}
	~Wake()
	{
		if (fd_ >= 0) ::close(fd_);
	}
	Wake(const Wake &) = delete;
	Wake &operator=(const Wake &) = delete;
	int fd() const { return fd_; }
	void signal()
	{
		std::uint64_t one = 1;
		(void)!::write(fd_, &one, sizeof one);
	}
	void clear()
	{
		std::uint64_t n;
		(void)!::read(fd_, &n, sizeof n);
	}

private:
	int fd_;
};

// A picture of the H.264 stream (an access unit), or a tile message of the MJPEG capture.
struct Picture {
	std::shared_ptr<const void> keep;
	const unsigned char *data = nullptr;
	std::size_t size = 0;
	bool h264 = false;
	// It needs none before it: an IDR picture that starts a decoder, or a whole JPEG.
	bool start = false;
	std::uint16_t width = 0, height = 0;
};

struct Link {
	explicit Link(std::shared_ptr<Wake> w) : wake(std::move(w)) {}

	const std::shared_ptr<Wake> wake;

	// Set by the VNC thread: it asked for a picture and has none waiting; the connection still carries earlier ones.
	std::atomic<bool> due{false}, behind{false};
	// Set by the viewer: it let pictures go because nobody asked for them; the next request needs a new start.
	std::atomic<bool> paused{false};
	// Set by the VNC thread, cleared by the loop thread: what the client sent is not handled yet.
	std::atomic<bool> busy{false};
	// The computer's keyboard LEDs as RFB has them (bit 0 Scroll, 1 Num, 2 Caps); -1: not known.
	std::atomic<int> leds{-1};

	// The queue. push: false when it is full (the picture is not taken); a start replaces what waits.
	bool push(Picture p, std::size_t max_pictures, std::size_t max_bytes)
	{
		{
			std::lock_guard lock(mutex_);
			if (p.start) drop();
			if (pictures_.size() >= max_pictures || bytes_ + p.size > max_bytes) return false;
			bytes_ += p.size;
			pictures_.push_back(std::move(p));
			due = false;
		}
		wake->signal();
		return true;
	}
	std::deque<Picture> take()
	{
		std::lock_guard lock(mutex_);
		bytes_ = 0;
		return std::exchange(pictures_, {});
	}
	void clear()
	{
		std::lock_guard lock(mutex_);
		drop();
	}
	std::size_t waiting() const
	{
		std::lock_guard lock(mutex_);
		return pictures_.size();
	}
	// The first picture waiting is one to start with.
	bool starts() const
	{
		std::lock_guard lock(mutex_);
		return !pictures_.empty() && pictures_.front().start;
	}

private:
	void drop()
	{
		pictures_.clear();
		bytes_ = 0;
	}
	mutable std::mutex mutex_;
	std::deque<Picture> pictures_;
	std::size_t bytes_ = 0;
};

} // namespace nkos::vnc
