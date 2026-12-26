#pragma once

// A file with records that the loop thread keeps in memory and writes whole (sign-ins, API tokens). write() returns
// when the text is on the card; write_later() leaves that to the worker thread, for what a power loss may take.
// Called on the loop thread.

#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"

#include <cstdint>
#include <mutex>
#include <string>

namespace nkos::auth {

class RecordFile {
public:
	explicit RecordFile(std::string path) : path_(std::move(path)) {}

	const std::string &path() const { return path_; }
	bool write(const std::string &text) { return put(++last_, text); }
	void write_later(std::string text)
	{
		loop::work([this, number = ++last_, text = std::move(text)] {
			if (!put(number, text)) log::warn("cannot write {}", path_);
		});
	}

private:
	// A queued text that a newer one has overtaken is not written any more, also when writing the newer one failed.
	bool put(std::uint64_t number, const std::string &text)
	{
		std::lock_guard lock(mutex_);
		if (number < put_) return true;
		put_ = number;
		return config::atomic_write(path_, text, 0600);
	}

	std::string path_;
	std::uint64_t last_ = 0;  // loop thread
	std::mutex mutex_;        // of put_ and the file
	std::uint64_t put_ = 0;
};

} // namespace nkos::auth
