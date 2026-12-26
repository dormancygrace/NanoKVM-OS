#pragma once

// The memory of the incident recorder (recorder.hpp): the last encoded pictures in a ring of 1 MiB blocks. The bytes
// are one endless sequence cut into blocks; when the ring has its full size, the oldest block is reused and the GOPs
// that began in it are forgotten. A picture is stored as an MP4 sample (each NAL unit behind its length), after a
// small header of its own, so the list kept beside the ring has one entry per GOP only.
//
// A clip is a run of GOPs with the same parameter sets and no long pause: what one MP4 file can hold.
// One thread; the blocks are the only large allocation.

#include "video/encoder.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace nkos::video {

using Nal = std::span<const unsigned char>;

struct ClipFormat {
	Codec codec = Codec::h265;
	std::string vps, sps, pps;  // without start codes; H.264 has no VPS
	int width = 0, height = 0;
	bool operator==(const ClipFormat &) const = default;
};

class ClipStore {
public:
	static constexpr std::size_t block_size = 1u << 20;
	// A pause between two pictures after which a new clip begins.
	static constexpr std::int64_t max_pause_us = 5'000'000;

	struct Gop {
		std::uint64_t begin = 0, end = 0;  // in the endless sequence, headers included
		std::int64_t start_us = 0, end_us = 0;  // the first picture's time and the end of the last one's
		std::uint32_t samples = 0;
		std::uint64_t bytes = 0;  // of the samples
		std::uint64_t clip = 0;
	};
	struct Clip {
		std::uint64_t id = 0;
		ClipFormat format;
	};
	struct Sample {
		std::uint32_t size = 0;
		std::int64_t at_us = 0;
	};
	// Keeps what lies at or after `from` while it lives: the ring does not reuse those blocks.
	struct Pin {
		std::uint64_t from = 0;
	};

	// grant is asked before the ring grows by a block; a refusal reuses the oldest one instead.
	explicit ClipStore(std::size_t blocks, std::function<bool()> grant = {});
	~ClipStore();
	ClipStore(const ClipStore &) = delete;
	ClipStore &operator=(const ClipStore &) = delete;

	// Begins a GOP with its first picture (its sample is the NAL units), then adds the others. false: the picture was
	// not kept (its place is still being read, or no memory at all), and the store takes nothing until the next key
	// picture. Times never run backwards.
	bool key(const ClipFormat &format, std::int64_t at_us, std::int64_t duration_us, std::span<const Nal> nals);
	bool delta(std::int64_t at_us, std::int64_t duration_us, std::span<const Nal> nals);
	// Whether the next picture has to be a key picture.
	bool wants_key() const { return !open_; }
	// Ends the GOP being written: something is missing after it.
	void interrupt() { open_ = false; }

	// The most blocks the ring may have; a smaller one lets the oldest go at once, as far as nobody reads them.
	void set_blocks(std::size_t blocks);
	// Gives up exactly this many of the oldest blocks and makes the ring that much smaller. false, and nothing changes,
	// when fewer than `least` would stay or somebody reads one of them.
	bool release(std::size_t blocks, std::size_t least);
	std::size_t blocks() const { return limit_; }
	std::size_t allocated() const { return blocks_.size(); }
	void clear();

	const std::deque<Gop> &gops() const { return gops_; }
	const Clip *clip(std::uint64_t id) const;
	std::shared_ptr<Pin> pin(std::uint64_t from);
	// The samples of a GOP, in order.
	void samples(const Gop &gop, const std::function<void(const Sample &)> &each) const;
	// Whether the sequence from `from` on is still here (not after clear).
	bool holds(std::uint64_t from) const { return from >= base_ && from < end_; }
	// Copies a part of the endless sequence, which has to be here.
	void read(std::uint64_t at, unsigned char *to, std::size_t n) const;

	// Each sample's own header in the ring.
	struct Header {
		std::uint32_t size, offset_us;  // since the GOP began
	};

private:
	bool append(std::int64_t at_us, std::int64_t duration_us, std::span<const Nal> nals);
	bool make_room(std::uint64_t until);
	bool drop_block();
	void write(const void *from, std::size_t n);
	void forget_unused_clips();

	std::size_t limit_;
	std::function<bool()> grant_;
	std::deque<unsigned char *> blocks_;
	std::uint64_t base_ = 0;  // where the oldest block begins
	std::uint64_t end_ = 0;   // where the next picture goes
	std::deque<Gop> gops_;
	std::deque<Clip> clips_;
	std::uint64_t next_clip_ = 1;
	bool open_ = false;
	std::vector<std::weak_ptr<Pin>> pins_;
};

} // namespace nkos::video
