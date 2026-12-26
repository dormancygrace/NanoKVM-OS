// The incident recorder's memory (video/clip_store) and its MP4 files (video/mp4): what the ring keeps and forgets,
// that a reader's part is not overwritten, and that a file's index describes the bytes that follow it. And the crashes
// saved on the card (video/saved_recordings): which go when a new one comes, and that no unfinished file is left.

#include "check.hpp"
#include "video/clip_store.hpp"
#include "video/mp4.hpp"
#include "video/parameter_sets.hpp"
#include "video/saved_recordings.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <unistd.h>

using namespace nkos::video;

namespace {

constexpr std::int64_t frame_us = 16'667;

std::string bytes(std::initializer_list<int> v)
{
	std::string s;
	for (int b : v) s.push_back(static_cast<char>(b));
	return s;
}

// 1920x1080 parameter sets as x264 (Main) and x265 (Main) write them.
const std::string h264_sps = bytes({0x67, 0x4d, 0x40, 0x28, 0xec, 0xa0, 0x3c, 0x01, 0x13, 0xf2, 0xe0, 0x2d, 0x40, 0x40, 0x40, 0x50, 0x00, 0x00, 0x03, 0x00, 0x10, 0x00, 0x00, 0x07, 0x80, 0xf1, 0x83, 0x19, 0x60});
const std::string h264_pps = bytes({0x68, 0xeb, 0xec, 0xb2, 0x2c});

Nal nal(const std::string &s) { return {reinterpret_cast<const unsigned char *>(s.data()), s.size()}; }

std::string slice(std::size_t size, unsigned seed, bool key)
{
	std::mt19937 random(seed);
	std::string s(size, '\1');
	for (auto &c : s) c = static_cast<char>(1 + random() % 255);
	s[0] = static_cast<char>(key ? 0x65 : 0x41);
	return s;
}

std::uint32_t be32(const std::string &s, std::size_t at)
{
	std::uint32_t v = 0;
	for (std::size_t i = 0; i < 4; i++) v = v << 8 | static_cast<unsigned char>(s[at + i]);
	return v;
}

// The contents of the box at the path below [from, to), or empty.
std::string box(const std::string &file, std::vector<std::string> path, std::size_t from, std::size_t to)
{
	while (from + 8 <= to) {
		std::size_t size = be32(file, from);
		if (size < 8 || from + size > to) return {};
		if (file.compare(from + 4, 4, path.front()) == 0) {
			if (path.size() == 1) return file.substr(from + 8, size - 8);
			path.erase(path.begin());
			return box(file, path, from + 8, from + size);
		}
		from += size;
	}
	return {};
}

void test_ring()
{
	ClipFormat format{Codec::h264, "", h264_sps, h264_pps, 1920, 1080};
	ClipStore store(4);
	std::int64_t at = 1'000'000;
	unsigned seed = 0;
	auto gop = [&](int frames, std::size_t size) {
		bool ok = true;
		for (int i = 0; i < frames; i++, at += frame_us) {
			auto s = slice(size, seed++, i == 0);
			Nal n = nal(s);
			ok = (i == 0 ? store.key(format, at, frame_us, {&n, 1}) : store.delta(at, frame_us, {&n, 1})) && ok;
		}
		return ok;
	};
	CHECK(store.wants_key());
	auto s = slice(10, 1, false);
	Nal n = nal(s);
	CHECK(!store.delta(at, frame_us, {&n, 1}));
	// 10 GOPs of 0.6 MiB in 4 MiB: the oldest go, in order, and the rest is whole.
	for (int i = 0; i < 10; i++) CHECK(gop(6, 100'000));
	CHECK(store.allocated() == 4);
	CHECK(store.gops().size() >= 5 && store.gops().size() <= 7);
	CHECK(store.gops().front().samples == 6 && store.gops().back().samples == 6);
	unsigned first = static_cast<unsigned>(10 - store.gops().size()) * 6;
	for (auto &g : store.gops()) {
		std::uint64_t p = g.begin;
		store.samples(g, [&](const ClipStore::Sample &sample) {
			std::string got(sample.size, '\0');
			store.read(p + sizeof(ClipStore::Header), reinterpret_cast<unsigned char *>(got.data()), got.size());
			auto want = slice(100'000, first, first % 6 == 0);
			CHECK(be32(got, 0) == want.size() && got.substr(4) == want);
			CHECK(sample.at_us == 1'000'000 + first * frame_us);
			p += sizeof(ClipStore::Header) + sample.size;
			first++;
		});
		CHECK(p == g.end);
	}
	// One clip until a pause or another format.
	CHECK(store.gops().front().clip == store.gops().back().clip);
	auto clip = store.gops().back().clip;
	at += ClipStore::max_pause_us + 1;
	CHECK(gop(2, 1000));
	CHECK(store.gops().back().clip != clip);
	// Without a key picture after the pause, the recording waits for one.
	auto late = slice(1000, seed++, false);
	Nal late_nal = nal(late);
	at += ClipStore::max_pause_us + 1;
	CHECK(!store.delta(at, frame_us, {&late_nal, 1}) && store.wants_key() && store.gops().back().samples == 2);
	clip = store.gops().back().clip;
	format.width = 1280;
	CHECK(gop(2, 1000));
	CHECK(store.gops().back().clip != clip && store.clip(store.gops().back().clip)->format.width == 1280);

	// What a reader still needs stays; the recording stops there and goes on once the reader is past it.
	auto oldest = store.gops().front();
	auto pin = store.pin(oldest.begin);
	bool all = true;
	for (int i = 0; i < 10; i++) all = gop(6, 100'000) && all;
	CHECK(!all && store.holds(oldest.begin) && store.gops().front().begin == oldest.begin);
	pin.reset();
	CHECK(gop(6, 100'000) && !store.holds(oldest.begin));

	// A GOP larger than the ring is not kept, and the store recovers at the next one.
	CHECK(!gop(60, 100'000));
	CHECK(gop(6, 100'000));
	CHECK(store.gops().back().samples == 6);

	// All that was asked for or nothing: not below the least, nor from under a reader.
	auto gops = store.gops().size();
	CHECK(!store.release(3, 2));
	pin = store.pin(store.gops().back().begin);
	CHECK(!store.release(3, 1) && store.allocated() == 4 && store.blocks() == 4 && store.gops().size() == gops);
	pin.reset();
	CHECK(store.release(1, 2) && store.allocated() == 3 && store.blocks() == 3);

	store.set_blocks(2);
	CHECK(store.allocated() == 2 && gop(3, 100'000) && store.allocated() == 2);
	auto before = store.gops().back().begin;
	store.clear();
	CHECK(store.allocated() == 0 && store.gops().empty() && !store.holds(before) && store.wants_key());
	CHECK(gop(3, 1000) && store.gops().size() == 1);

	// Memory that is not granted: the ring stays as it is and turns.
	ClipStore small(8, [] { return false; });
	int kept = 0;
	for (int i = 0; i < 30; i++, at += frame_us) {
		auto k = slice(100'000, seed++, true);
		Nal kn = nal(k);
		kept += small.key(format, at, frame_us, {&kn, 1});
	}
	CHECK(kept >= 27);  // the picture for which the only block is emptied is lost
	CHECK(small.allocated() == 1 && !small.gops().empty());
}

std::string annex_b(std::initializer_list<std::string> units)
{
	std::string s;
	bool four = true;
	for (auto &u : units) {
		s += four ? std::string("\0\0\0\1", 4) : std::string("\0\0\1", 3);
		four = !four;
		s += u;
	}
	return s;
}

void test_mp4()
{
	auto info = read_sps(Codec::h264, h264_sps);
	CHECK(info && info->width == 1920 && info->height == 1080);
	CHECK(!read_sps(Codec::h264, h264_sps.substr(0, 6)));

	auto key = slice(5000, 1, true);
	auto picture = annex_b({bytes({0x09, 0x10}), h264_sps, h264_pps, key});
	auto units = mp4::nal_units(reinterpret_cast<const unsigned char *>(picture.data()), picture.size());
	CHECK(units.size() == 4 && units[1].size() == h264_sps.size() && units[3].size() == key.size());
	std::vector<Nal> sample;
	auto format = mp4::key_picture(Codec::h264, units, sample);
	CHECK(format && format->sps == h264_sps && format->pps == h264_pps && format->width == 1920);
	CHECK(sample.size() == 1 && sample[0].size() == key.size());
	auto no_sets = annex_b({key});
	units = mp4::nal_units(reinterpret_cast<const unsigned char *>(no_sets.data()), no_sets.size());
	CHECK(!mp4::key_picture(Codec::h264, units, sample));

	mp4::Track track;
	track.format = *format;
	track.gop_samples = {3, 3, 2};
	std::int64_t at = 5'000'000;
	std::uint32_t total = 0;
	for (std::uint32_t i = 0; i < 8; i++, at += i == 5 ? 1'000'000 : frame_us) {
		track.samples.push_back({100 + i, at});
		total += 100 + i;
	}
	track.end_us = at;
	auto head = mp4::file_head(track);
	CHECK(head);
	std::string file = *head + std::string(total, 'x');
	CHECK(be32(file, head->size() - 8) == total + 8 && file.compare(head->size() - 4, 4, "mdat") == 0);
	auto table = [&](const char *name) { return box(file, {"moov", "trak", "mdia", "minf", "stbl", name}, 0, file.size()); };
	auto stsz = table("stsz"), stco = table("stco"), stss = table("stss"), stts = table("stts"), stsc = table("stsc");
	CHECK(be32(stsz, 8) == 8 && be32(stsz, 12) == 100 && be32(stsz, 12 + 28) == 107);
	CHECK(be32(stco, 4) == 3 && be32(stco, 8) == head->size() && be32(stco, 12) == head->size() + 303);
	CHECK(be32(stss, 4) == 3 && be32(stss, 8) == 1 && be32(stss, 12) == 4 && be32(stss, 16) == 7);
	CHECK(be32(stsc, 4) == 2);
	std::uint64_t samples = 0, ticks = 0;
	for (std::uint32_t i = 0; i < be32(stts, 4); i++) {
		samples += be32(stts, 8 + 8 * i);
		ticks += std::uint64_t(be32(stts, 8 + 8 * i)) * be32(stts, 12 + 8 * i);
	}
	CHECK(samples == 8 && ticks == static_cast<std::uint64_t>(track.end_us - 5'000'000) * 9 / 100);
	CHECK(!mp4::file_head({*format, {}, {}, 0, 0}));
}

// recorder_test FIXTURES h264|h265 STREAM OUT: records an Annex B stream (one access unit delimiter before each
// picture) and writes the MP4, to be looked at with a player.
int convert(Codec codec, const char *from, const char *to)
{
	std::ifstream in(from, std::ios::binary);
	std::string data((std::istreambuf_iterator<char>(in)), {});
	auto units = mp4::nal_units(reinterpret_cast<const unsigned char *>(data.data()), data.size());
	auto delimiter = [codec](Nal n) { return codec == Codec::h264 ? (n[0] & 31) == 9 : (n[0] >> 1 & 63) == 35; };
	ClipStore store(64);
	std::int64_t at = 0;
	for (std::size_t i = 0; i < units.size(); at += frame_us) {
		std::size_t next = i + 1;
		while (next < units.size() && !delimiter(units[next])) next++;
		std::vector<Nal> picture(units.begin() + static_cast<long>(i), units.begin() + static_cast<long>(next)), sample;
		if (auto format = mp4::key_picture(codec, picture, sample)) CHECK(store.key(*format, at, frame_us, sample));
		else CHECK(store.delta(at, frame_us, mp4::delta_picture(codec, picture)));
		i = next;
	}
	mp4::Track track;
	track.format = store.clip(store.gops().front().clip)->format;
	track.created = 1'800'000'000;
	std::string body;
	for (auto &gop : store.gops()) {
		track.gop_samples.push_back(gop.samples);
		track.end_us = gop.end_us;
		std::uint64_t p = gop.begin;
		store.samples(gop, [&](const ClipStore::Sample &s) {
			track.samples.push_back({s.size, s.at_us});
			std::size_t had = body.size();
			body.resize(had + s.size);
			store.read(p + sizeof(ClipStore::Header), reinterpret_cast<unsigned char *>(body.data()) + had, s.size);
			p += sizeof(ClipStore::Header) + s.size;
		});
	}
	auto head = mp4::file_head(track);
	CHECK(head);
	if (head) std::ofstream(to, std::ios::binary) << *head << body;
	return finish("recorder_test convert");
}

void test_saved()
{
	namespace fs = std::filesystem;
	auto data = fs::temp_directory_path() / ("nkos-saved-" + std::to_string(::getpid()));
	fs::remove_all(data);
	fs::create_directories(data);
	saved::Place place{data.string(), false, 0};
	auto save = [&](const std::string &id, std::size_t part, const std::string &text) {
		std::string error;
		auto w = saved::Writer::create(place, id, part, error);
		CHECK(w && error.empty(), error);
		return w && w->write(text).empty() && w->commit().empty();
	};
	CHECK(saved::list(place).empty());
	CHECK(saved::make_room(place, 1).empty());
	for (int n = 1; n <= 5; n++) CHECK(save(saved::recording_id(1000 + n, n % 2 ? "bsod" : "panic"), 1, "first"));
	CHECK(save("1005-bsod", 2, "second one"));
	auto list = saved::list(place);
	CHECK(list.size() == 5 && list.at(0).id == "1005-bsod" && list.at(0).parts == std::vector<std::uint64_t>({5, 10}));
	CHECK(list.at(4).id == "1001-bsod" && list.at(3).kind == "panic" && list.at(3).at == 1002);

	// A sixth takes the place of the oldest; one that can never fit removes nothing.
	auto huge = place;
	huge.reserve = std::uint64_t(1) << 62;
	CHECK(!saved::make_room(huge, 1).empty() && saved::list(place).size() == 5);
	CHECK(saved::make_room(place, 1).empty());
	list = saved::list(place);
	CHECK(list.size() == 4 && list.back().id == "1002-panic");

	// Given up, and left by a power loss.
	{
		std::string error;
		auto w = saved::Writer::create(place, "2000-panic", 1, error);
		CHECK(w && w->write("half").empty());
	}
	CHECK(!fs::exists(place.folder() + "/2000-panic-1.mp4.part"));
	std::ofstream(place.folder() + "/2001-panic-1.mp4.part") << "half";
	saved::clean(place);
	CHECK(!fs::exists(place.folder() + "/2001-panic-1.mp4.part"));
	CHECK(saved::list(place).size() == 4);

	std::int64_t size = 0;
	int fd = saved::open_part(place, "1005-bsod", 2, size);
	CHECK(fd >= 0 && size == 10);
	if (fd >= 0) ::close(fd);
	CHECK(saved::open_part(place, "1005-bsod", 3, size) < 0);
	for (const char *id : {"", "x", "1005", "1005-", "1005-other", "../1005-bsod", "1005-bsod/..", "-bsod"})
		CHECK(!saved::valid_id(id) && saved::open_part(place, id, 1, size) < 0 && !saved::remove(place, id).empty(), id);
	CHECK(saved::remove(place, "1005-bsod").empty() && saved::list(place).size() == 3);
	CHECK(!fs::exists(place.folder() + "/1005-bsod-2.mp4"));
	// Not the card: nothing is written.
	saved::Place none{data.string(), true, 0};
	std::string error;
	CHECK(!saved::Writer::create(none, "3000-bsod", 1, error) && !error.empty());
	fs::remove_all(data);
}

} // namespace

int main(int argc, char **argv)
{
	if (argc == 5) return convert(std::string(argv[2]) == "h264" ? Codec::h264 : Codec::h265, argv[3], argv[4]);
	test_ring();
	test_mp4();
	test_saved();
	return finish("recorder_test");
}
