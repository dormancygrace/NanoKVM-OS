#include "storage/unpack.hpp"

#include "storage/internal.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <format>
#include <lzma.h>
#include <sys/resource.h>
#include <zlib.h>
#include <zstd.h>
#include <zstd_errors.h>

namespace nkos::storage {

namespace {

constexpr std::size_t out_size = 256 << 10;
// The longest of the signatures.
constexpr std::size_t head_size = 6;

// What xz -9 takes, the largest of its presets and the window of official images (Raspberry Pi OS): 64 MiB and the
// decoder itself.
constexpr std::uint64_t usual_window = 66 << 20;
// What xz -8 takes. For a window up to this no other memory is given up.
constexpr std::uint64_t small_window = 34 << 20;
// MemAvailable lags behind what was freed by less than this.
constexpr std::uint64_t drift = 1 << 20;
// Left to everything else while such a window is held.
constexpr std::uint64_t reserve = 32 << 20;

std::uint64_t available_memory()
{
	if (unpack_memory) return unpack_memory();
	std::string info;
	std::uint64_t kib = 0;
	if (!go::read_file("/proc/meminfo", info))
		if (auto at = info.find("MemAvailable:"); at != std::string::npos) {
			at = info.find_first_of("0123456789", at);
			if (at != std::string::npos) std::from_chars(info.data() + at, info.data() + info.size(), kib);
		}
	return kib * 1024;
}

std::uint64_t memory_limit()
{
	const std::uint64_t available = available_memory();
	return std::max(available / 2, std::min(available - std::min(available, reserve), usual_window));
}

// Memory may have recovered since the decoder was opened. Allow for reporting lag only when freeing memory.
std::uint64_t make_room(std::uint64_t window)
{
	const std::uint64_t available = available_memory(), needed = window + reserve;
	if (free_memory && available && window > small_window && window <= usual_window && available < needed)
		free_memory(needed - available + drift);
	return memory_limit();
}

std::uint64_t mib(std::uint64_t bytes) { return (bytes + (1 << 20) - 1) >> 20; }

go::Error corrupt() { return go::Error::of("the compressed image is damaged"); }
go::Error out_of_memory() { return go::Error::of("not enough memory to unpack the image"); }

} // namespace

std::string unpacked_name(const std::string &name, bool &packed)
{
	packed = false;
	for (const char *end : {".gz", ".xz", ".zst"})
		if (go::equal_fold(go::ext(name), end)) {
			packed = true;
			return name.substr(0, name.size() - go::ext(name).size());
		}
	return name;
}

// One compressed format. step() unpacks from in (what it consumed is removed) into out and tells how much it wrote;
// done: the file may end here.
struct Unpacker::Decoder {
	virtual ~Decoder() = default;
	virtual go::Error step(std::string_view &in, char *out, std::size_t size, std::size_t &written) = 0;
	virtual go::Error end(char *out, std::size_t size, std::size_t &written) = 0;
};

namespace {

struct Gzip : Unpacker::Decoder {
	z_stream z{};
	bool ready = false, member = true, trailer = false;
	std::string magic;  // the start of what follows a member
	Gzip() { ready = inflateInit2(&z, 15 + 16) == Z_OK; }
	~Gzip() override
	{
		if (ready) inflateEnd(&z);
	}
	go::Error step(std::string_view &in, char *out, std::size_t size, std::size_t &written) override
	{
		written = 0;
		if (!ready) return out_of_memory();
		if (!member) {
			// Another member continues the file; anything else after the last one is not part of it (OpenWrt appends the
			// signature of its images), as gzip itself treats it.
			while (!trailer && magic.size() < 2 && !in.empty()) {
				magic += in.front();
				in.remove_prefix(1);
				trailer = !std::string_view("\x1f\x8b", 2).starts_with(magic);
			}
			if (trailer) in = {};
			if (trailer || magic.size() < 2) return {};
			if (inflateReset(&z) != Z_OK) return corrupt();
			member = true;
			std::string first = std::move(magic);
			magic.clear();
			std::string_view rest = first;
			std::size_t none = 0;
			if (auto e = step(rest, out, size, none)) return e;
		}
		z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.data()));
		z.avail_in = static_cast<uInt>(std::min<std::size_t>(in.size(), 1u << 30));
		uInt given = z.avail_in;
		z.next_out = reinterpret_cast<Bytef *>(out);
		z.avail_out = static_cast<uInt>(size);
		int r = inflate(&z, Z_NO_FLUSH);
		in.remove_prefix(given - z.avail_in);
		written = size - z.avail_out;
		if (r == Z_STREAM_END) member = false;
		else if (r == Z_MEM_ERROR) return out_of_memory();
		else if (r != Z_OK && r != Z_BUF_ERROR) return corrupt();
		return {};
	}
	go::Error end(char *, std::size_t, std::size_t &written) override
	{
		written = 0;
		return member ? go::Error::of("the compressed image is incomplete") : go::Error{};
	}
};

struct Xz : Unpacker::Decoder {
	lzma_stream s = LZMA_STREAM_INIT;
	bool ready = false, ended = false;
	std::uint64_t limit = memory_limit();
	Xz() { ready = lzma_stream_decoder(&s, std::max<std::uint64_t>(limit, 1), LZMA_CONCATENATED) == LZMA_OK; }
	~Xz() override { lzma_end(&s); }
	go::Error run(std::string_view &in, char *out, std::size_t size, std::size_t &written, lzma_action action)
	{
		written = 0;
		if (!ready) return out_of_memory();
		s.next_in = reinterpret_cast<const std::uint8_t *>(in.data());
		s.avail_in = in.size();
		s.next_out = reinterpret_cast<std::uint8_t *>(out);
		s.avail_out = size;
		lzma_ret r = lzma_code(&s, action);
		// The size of the window is known now, and nothing is allocated yet.
		if (r == LZMA_MEMLIMIT_ERROR && (limit = make_room(lzma_memusage(&s))) >= lzma_memusage(&s) &&
		    lzma_memlimit_set(&s, limit) == LZMA_OK)
			r = lzma_code(&s, action);
		in.remove_prefix(in.size() - s.avail_in);
		written = size - s.avail_out;
		switch (r) {
		case LZMA_OK: return {};
		case LZMA_STREAM_END: ended = true; return {};
		case LZMA_MEMLIMIT_ERROR:
			// Refused before the window is allocated.
			return go::Error::of(std::format("unpacking the image takes {} MiB of memory and {} MiB may be used: compress it "
			                                 "with a smaller dictionary (xz -6)", mib(lzma_memusage(&s)), limit >> 20));
		case LZMA_MEM_ERROR: return out_of_memory();
		case LZMA_BUF_ERROR: return action == LZMA_FINISH ? go::Error::of("the compressed image is incomplete") : go::Error{};
		default: return corrupt();
		}
	}
	go::Error step(std::string_view &in, char *out, std::size_t size, std::size_t &written) override
	{
		return run(in, out, size, written, LZMA_RUN);
	}
	go::Error end(char *out, std::size_t size, std::size_t &written) override
	{
		written = 0;
		if (ended) return {};
		std::string_view none;
		// The first call that gets nowhere is not an error yet to liblzma.
		go::Error e = run(none, out, size, written, LZMA_FINISH);
		return e || ended || written ? e : run(none, out, size, written, LZMA_FINISH);
	}
};

struct Zstd : Unpacker::Decoder {
	ZSTD_DStream *s = ZSTD_createDStream();
	std::uint64_t limit = memory_limit();
	std::size_t wanted = 1;  // 0 at the end of a frame
	Zstd()
	{
		auto bounds = ZSTD_dParam_getBounds(ZSTD_d_windowLogMax);
		int log = std::clamp(static_cast<int>(std::bit_width(limit)) - 1, bounds.lowerBound, bounds.upperBound);
		if (s) ZSTD_DCtx_setParameter(s, ZSTD_d_windowLogMax, log);
	}
	~Zstd() override { ZSTD_freeDStream(s); }
	go::Error step(std::string_view &in, char *out, std::size_t size, std::size_t &written) override
	{
		written = 0;
		if (!s) return out_of_memory();
		ZSTD_inBuffer from{in.data(), in.size(), 0};
		ZSTD_outBuffer to{out, size, 0};
		std::size_t r = ZSTD_decompressStream(s, &to, &from);
		in.remove_prefix(from.pos);
		written = to.pos;
		if (!ZSTD_isError(r)) {
			// A call that neither took nor gave anything says nothing about the frame.
			if (from.pos || to.pos) wanted = r;
			return {};
		}
		switch (ZSTD_getErrorCode(r)) {
		case ZSTD_error_frameParameter_windowTooLarge:
			return go::Error::of(std::format("unpacking the image takes more memory than the {} MiB that may be used: compress it "
			                                 "with a smaller window (zstd -19 without --ultra or --long)", limit >> 20));
		case ZSTD_error_memory_allocation: return out_of_memory();
		default: return corrupt();
		}
	}
	go::Error end(char *, std::size_t, std::size_t &written) override
	{
		written = 0;
		return wanted ? go::Error::of("the compressed image is incomplete") : go::Error{};
	}
};

} // namespace

Unpacker::Unpacker(std::int64_t limit) : left_(limit), out_(std::make_unique<char[]>(out_size)) {}
Unpacker::~Unpacker() = default;

go::Error Unpacker::start()
{
	auto is = [&](std::string_view magic) { return std::string_view(head_).starts_with(magic); };
	if (is({"\x1f\x8b", 2})) decoder_ = std::make_unique<Gzip>();
	else if (is({"\xfd" "7zXZ\0", 6})) decoder_ = std::make_unique<Xz>();
	else if (is({"\x28\xb5\x2f\xfd", 4})) decoder_ = std::make_unique<Zstd>();
	else return go::Error::of("the file is not compressed with gzip, xz or Zstandard");
	return {};
}

go::Error Unpacker::put(std::string_view data, const Write &write)
{
	if (static_cast<std::int64_t>(data.size()) > left_) return go::Error::of(err_image_space, "space");
	left_ -= static_cast<std::int64_t>(data.size());
	return data.empty() ? go::Error{} : write(data);
}

go::Error Unpacker::feed(std::string_view data, const Write &write)
{
	if (error_) return error_;
	if (!niced_) {
		niced_ = true;
		::setpriority(PRIO_PROCESS, 0, 10);  // of the calling thread on Linux
	}
	std::string first;
	if (!decoder_) {
		head_.append(data);
		if (head_.size() < head_size) return {};
		if ((error_ = start())) return error_;
		first = std::move(head_);
		data = first;
	}
	std::size_t written = 0;
	// A full buffer means that the decoder may hold more.
	do {
		const std::size_t had = data.size();
		if ((error_ = decoder_->step(data, out_.get(), out_size, written))) return error_;
		if (had && data.size() == had && !written) return error_ = corrupt();
		if ((error_ = put({out_.get(), written}, write))) return error_;
	} while (!data.empty() || written == out_size);
	return {};
}

go::Error Unpacker::finish(const Write &write)
{
	if (error_) return error_;
	if (!decoder_) return error_ = go::Error::of("the file is not compressed with gzip, xz or Zstandard");
	std::size_t written = 0;
	do {
		if ((error_ = decoder_->end(out_.get(), out_size, written))) return error_;
		if ((error_ = put({out_.get(), written}, write))) return error_;
	} while (written);
	return {};
}

} // namespace nkos::storage
