#pragma once

// Writing a disk image to the memory card (card_image.cpp).

#include "storage/go.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace nkos::http {
class Router;
}

namespace nkos::storage::card {

// An image on its way to a disk. The first MiB, with the partition table, is written last, after the rest has been read
// back and found right: a disk whose writing was cut short is blank at its start and nothing takes it for a system.
class ImageWriter {
public:
	// moved: the bytes written or read back since the last call; false cancels.
	ImageWriter(int fd, std::uint64_t capacity, std::function<bool(std::uint64_t bytes)> moved);
	~ImageWriter();
	// Blanks the first and the last MiB.
	go::Error start();
	go::Error put(std::string_view data);
	// verify is called between writing and reading back.
	go::Error finish(const std::function<void(std::uint64_t bytes)> &verify);

private:
	struct Hash;
	go::Error flush();
	go::Error finish_head();
	int fd_;
	std::uint64_t capacity_, at_ = 0, flushed_ = 0;
	std::function<bool(std::uint64_t)> moved_;
	std::string head_, block_;
	std::unique_ptr<Hash> hash_;
};

// The open image file, maybe packed, to the card of this sequence. The card stays as it was unless the file's first sector
// can be read and unpacked, and gets no partition table when the file changes meanwhile or a virtual drive has it.
go::Error write_image(int file, bool packed, std::uint64_t sequence);

void add_image_routes(http::Router &router);

} // namespace nkos::storage::card
