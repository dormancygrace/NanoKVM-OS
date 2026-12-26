#include "video/clip_store.hpp"

#include <algorithm>
#include <cstring>
#include <sys/mman.h>

namespace nkos::video {

namespace {

// Encoded video does not compress: swapped to zram it would take as much memory again, so the blocks stay out of
// swap. The kernel can still move them, which the reusable video memory needs.
unsigned char *new_block()
{
	void *p = ::mmap(nullptr, ClipStore::block_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (p == MAP_FAILED) return nullptr;
	(void)::mlock(p, ClipStore::block_size);
	return static_cast<unsigned char *>(p);
}

void free_block(unsigned char *block) { ::munmap(block, ClipStore::block_size); }

} // namespace

ClipStore::ClipStore(std::size_t blocks, std::function<bool()> grant) : limit_(blocks), grant_(std::move(grant)) {}

ClipStore::~ClipStore() { clear(); }

void ClipStore::clear()
{
	for (auto *block : blocks_) free_block(block);
	blocks_.clear();
	gops_.clear();
	clips_.clear();
	// The sequence goes on: a reader from before finds none of its blocks.
	end_ = (end_ + block_size - 1) / block_size * block_size;
	base_ = end_;
	open_ = false;
	pins_.clear();
}

const ClipStore::Clip *ClipStore::clip(std::uint64_t id) const
{
	for (const auto &c : clips_)
		if (c.id == id) return &c;
	return nullptr;
}

std::shared_ptr<ClipStore::Pin> ClipStore::pin(std::uint64_t from)
{
	auto p = std::make_shared<Pin>(from);
	pins_.push_back(p);
	return p;
}

// Takes the oldest block out of the ring, with every GOP that began in it; false while somebody reads it.
bool ClipStore::drop_block()
{
	if (blocks_.empty()) return false;
	std::uint64_t next = base_ + block_size;
	std::erase_if(pins_, [](const auto &p) { return p.expired(); });
	for (const auto &p : pins_)
		if (auto pin = p.lock(); pin && pin->from < next) return false;
	while (!gops_.empty() && gops_.front().begin < next) {
		if (gops_.size() == 1) open_ = false;
		gops_.pop_front();
	}
	forget_unused_clips();
	base_ = next;
	// The block being written went too (a ring of one block): what comes next begins in the new one.
	end_ = std::max(end_, base_);
	return true;
}

void ClipStore::forget_unused_clips()
{
	while (!clips_.empty() && (gops_.empty() || gops_.front().clip != clips_.front().id)) clips_.pop_front();
}

// Has blocks for the sequence up to `until`.
bool ClipStore::make_room(std::uint64_t until)
{
	while (base_ + blocks_.size() * block_size < until) {
		if (blocks_.size() < limit_ && (blocks_.empty() || !grant_ || grant_()))
			if (auto *block = new_block()) {
				blocks_.push_back(block);
				continue;
			}
		if (blocks_.empty()) return false;
		bool was_open = open_;
		auto *oldest = blocks_.front();
		if (!drop_block()) return false;
		blocks_.pop_front();
		blocks_.push_back(oldest);
		// The GOP being written fills the whole ring: its beginning is gone, so the rest is of no use.
		if (was_open && !open_) return false;
	}
	return true;
}

void ClipStore::write(const void *from, std::size_t n)
{
	auto *p = static_cast<const unsigned char *>(from);
	while (n > 0) {
		std::uint64_t at = end_ - base_;
		std::size_t in_block = at % block_size, part = std::min(n, block_size - in_block);
		std::memcpy(blocks_[at / block_size] + in_block, p, part);
		p += part;
		n -= part;
		end_ += part;
	}
}

void ClipStore::read(std::uint64_t from, unsigned char *to, std::size_t n) const
{
	while (n > 0) {
		std::uint64_t at = from - base_;
		std::size_t in_block = at % block_size, part = std::min(n, block_size - in_block);
		std::memcpy(to, blocks_[at / block_size] + in_block, part);
		to += part;
		n -= part;
		from += part;
	}
}

bool ClipStore::append(std::int64_t at_us, std::int64_t duration_us, std::span<const Nal> nals)
{
	std::uint64_t size = 0;
	for (auto &nal : nals) size += 4 + nal.size();
	std::int64_t offset = at_us - gops_.back().start_us;
	// A GOP of an hour is none; the header holds its time in 32 bits.
	if (offset < 0 || offset > 3'600'000'000 || size > limit_ * block_size || !make_room(end_ + sizeof(Header) + size)) {
		open_ = false;
		return false;
	}
	Header header{static_cast<std::uint32_t>(size), static_cast<std::uint32_t>(offset)};
	write(&header, sizeof header);
	for (auto &nal : nals) {
		auto n = static_cast<std::uint32_t>(nal.size());
		unsigned char length[4] = {static_cast<unsigned char>(n >> 24), static_cast<unsigned char>(n >> 16),
		                           static_cast<unsigned char>(n >> 8), static_cast<unsigned char>(n)};
		write(length, sizeof length);
		write(nal.data(), nal.size());
	}
	auto &gop = gops_.back();
	gop.end = end_;
	gop.end_us = at_us + duration_us;
	gop.samples++;
	gop.bytes += size;
	return true;
}

bool ClipStore::key(const ClipFormat &format, std::int64_t at_us, std::int64_t duration_us, std::span<const Nal> nals)
{
	bool goes_on = !gops_.empty() && !clips_.empty() && clips_.back().format == format &&
	               at_us - gops_.back().end_us <= max_pause_us;
	if (!goes_on) clips_.push_back({next_clip_++, format});
	Gop gop;
	gop.begin = gop.end = end_;
	gop.start_us = gop.end_us = at_us;
	gop.clip = clips_.back().id;
	gops_.push_back(gop);
	open_ = true;
	if (append(at_us, duration_us, nals)) return true;
	// The empty GOP goes again (make_room may have dropped it already).
	if (!gops_.empty() && gops_.back().samples == 0) gops_.pop_back();
	while (!clips_.empty() && (gops_.empty() || clips_.back().id != gops_.back().clip)) clips_.pop_back();
	return false;
}

bool ClipStore::delta(std::int64_t at_us, std::int64_t duration_us, std::span<const Nal> nals)
{
	// A clip ends with a pause, also when the encoder goes on where it was.
	if (open_ && at_us - gops_.back().end_us > max_pause_us) open_ = false;
	return open_ && append(at_us, duration_us, nals);
}

void ClipStore::set_blocks(std::size_t blocks)
{
	limit_ = blocks;
	while (blocks_.size() > limit_) {
		auto *oldest = blocks_.front();
		// The block being written goes only with everything.
		if (blocks_.size() == 1) return clear();
		if (!drop_block()) return;
		blocks_.pop_front();
		free_block(oldest);
	}
}

bool ClipStore::release(std::size_t blocks, std::size_t least)
{
	if (blocks == 0 || blocks_.size() < blocks + std::max<std::size_t>(least, 1)) return false;
	for (const auto &p : pins_)
		if (auto pin = p.lock(); pin && pin->from < base_ + blocks * block_size) return false;
	set_blocks(blocks_.size() - blocks);
	return true;
}

void ClipStore::samples(const Gop &gop, const std::function<void(const Sample &)> &each) const
{
	std::uint64_t at = gop.begin;
	while (at < gop.end) {
		Header header;
		read(at, reinterpret_cast<unsigned char *>(&header), sizeof header);
		each({header.size, gop.start_us + header.offset_us});
		at += sizeof header + header.size;
	}
}

} // namespace nkos::video
