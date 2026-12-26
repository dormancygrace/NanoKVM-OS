#pragma once

// Compressed images: gzip, xz and Zstandard, unpacked as they arrive (a download from a URL, a browser's upload), so
// that neither the packed file nor a second copy needs room on the card. The name says that a file is packed
// (NAME.iso.gz becomes NAME.iso); how it is packed is told by its first bytes, whatever the ending says.

#include "storage/go.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace nkos::storage {

// The image's name without .gz, .xz or .zst (in any case); packed tells whether it had one.
std::string unpacked_name(const std::string &name, bool &packed);

// The available memory. A decoder's window is up to 4 GiB, as the file asks, and the device has 256 MiB: the decoder
// may take half of what is available when it starts, or a window of xz -9 while 32 MiB remain. Replaceable by a check.
inline std::function<std::uint64_t()> unpack_memory;
// Gives up this many bytes for a window as xz -9 makes, or none, and returns when that is done. Called on a transfer's
// thread.
inline std::function<void(std::uint64_t bytes)> free_memory;

class Unpacker {
public:
	using Write = std::function<go::Error(std::string_view data)>;
	// limit: the most unpacked bytes the card has room for.
	explicit Unpacker(std::int64_t limit);
	~Unpacker();
	Unpacker(const Unpacker &) = delete;
	Unpacker &operator=(const Unpacker &) = delete;

	// Unpacks the next bytes of the file into write. The first error is final. The calling thread, the transfer's
	// own, runs behind the interactive work from here on (nice 10, as curl).
	go::Error feed(std::string_view data, const Write &write);
	// The file has ended: an error unless it was complete.
	go::Error finish(const Write &write);

	struct Decoder;

private:
	go::Error start();
	go::Error put(std::string_view data, const Write &write);
	std::int64_t left_;
	std::string head_;  // the first bytes, until they tell the format
	std::unique_ptr<Decoder> decoder_;
	std::unique_ptr<char[]> out_;
	go::Error error_;
	bool niced_ = false;
};

} // namespace nkos::storage
