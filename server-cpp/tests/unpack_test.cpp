// The unpacker of compressed images against files of the real gzip, xz and zstd (run.sh): the content in pieces of any
// size, and what must be refused: damage, a missing end, more than fits, and a window larger than the memory allows.
#include "check.hpp"
#include "storage/unpack.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace nkos::storage;

namespace {

std::string dir;

std::string file(const std::string &name)
{
	std::ifstream in(dir + "/" + name, std::ios::binary);
	return {std::istreambuf_iterator<char>(in), {}};
}

// The error, or what came out.
std::string unpack(const std::string &packed, std::size_t piece = 64 << 10, std::int64_t limit = 1 << 30)
{
	std::string out;
	auto write = [&](std::string_view data) {
		out += data;
		return go::Error{};
	};
	Unpacker u(limit);
	go::Error e;
	for (std::size_t at = 0; at < packed.size() && !e; at += piece) e = u.feed(std::string_view(packed).substr(at, piece), write);
	if (!e) e = u.finish(write);
	return e ? e.text : out;
}

} // namespace

int main(int, char **argv)
{
	dir = argv[1];
	unpack_memory = [] { return 64ull << 20; };
	const std::string image = file("image");
	const auto refused = [](const std::string &result, const char *why) { return result.size() < 200 && result.contains(why); };
	for (const char *format : {"gz", "xz", "zst"}) {
		const std::string packed = file(std::string("image.") + format);
		CHECK(unpack(packed) == image, format);
		CHECK(unpack(packed.substr(0, 9000), 1).size() < 200, format);
		CHECK(unpack(packed, 4093) == image, format);
		CHECK(unpack(packed + packed) == image + image, format);
		CHECK(refused(unpack(packed.substr(0, packed.size() - 5)), "incomplete"), format);
		CHECK(refused(unpack(packed.substr(0, packed.size() / 2)), "incomplete"), format);
		CHECK(unpack(packed, 1 << 16, static_cast<std::int64_t>(image.size())) == image, format);
		CHECK(refused(unpack(packed, 1 << 16, static_cast<std::int64_t>(image.size()) - 1), "free space"), format);
		std::string damaged = packed;
		std::fill_n(damaged.begin() + 6, 4000, '\x5a');
		CHECK(refused(unpack(damaged), "damaged") || refused(unpack(damaged), "memory"), format + unpack(damaged).substr(0, 99));
	}
	// The signature that OpenWrt appends is not part of the image.
	CHECK(unpack(file("image.gz") + "\x1fsignature") == image);
	CHECK(refused(unpack(file("wide.xz")), "xz -6"));
	CHECK(refused(unpack(file("wide.zst")), "zstd -19"));
	// The window of official images fits while 32 MiB remain, though it is more than half; a larger one does not.
	unpack_memory = [] { return 98ull << 20; };
	CHECK(unpack(file("usual.xz")) == image);
	CHECK(refused(unpack(file("wide.xz")), "66 MiB may be used"));
	unpack_memory = [] { return 96ull << 20; };
	CHECK(refused(unpack(file("usual.xz")), "takes 65 MiB of memory and 64 MiB may be used"));
	// What can be given up is, for that window only.
	static std::uint64_t available = 60ull << 20, asked = 0;
	unpack_memory = [] { return available; };
	free_memory = [](std::uint64_t bytes) { available += asked = bytes; };
	CHECK(refused(unpack(file("wide.xz")), "30 MiB may be used") && !asked);
	CHECK(unpack(file("usual.xz")) == image && asked >> 20 == 37);
	// Not for a smaller window, nor when the memory is not known.
	available = 15ull << 20, asked = 0;
	CHECK(refused(unpack(file("image.xz")), "7 MiB may be used") && !asked);
	available = 0;
	CHECK(refused(unpack(file("usual.xz")), "0 MiB may be used") && !asked);
	CHECK(refused(unpack(image), "not compressed"));
	CHECK(refused(unpack("\x1f\x8b"), "not compressed"));

	bool packed = false;
	CHECK(unpacked_name("a.iso.XZ", packed) == "a.iso" && packed);
	CHECK(unpacked_name("a.img", packed) == "a.img" && !packed);
	return finish("unpack_test");
}
