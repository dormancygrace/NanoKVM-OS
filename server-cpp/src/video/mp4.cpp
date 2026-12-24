#include "video/mp4.hpp"

#include "video/parameter_sets.hpp"

#include <algorithm>
#include <string_view>

namespace nkos::video::mp4 {

namespace {

constexpr std::uint32_t timescale = 90000;

std::uint64_t ticks(std::int64_t us) { return static_cast<std::uint64_t>(us) * 9 / 100; }

// Big-endian output with boxes whose size is filled in when they end.
struct Out {
	std::string s;

	void u8(unsigned v) { s.push_back(static_cast<char>(v)); }
	void u16(unsigned v) { u8(v >> 8), u8(v); }
	void u32(std::uint32_t v) { u16(v >> 16), u16(v & 0xffff); }
	void u64(std::uint64_t v) { u32(static_cast<std::uint32_t>(v >> 32)), u32(static_cast<std::uint32_t>(v)); }
	void zeros(std::size_t n) { s.append(n, '\0'); }
	void text(std::string_view v) { s.append(v); }
	void patch(std::size_t at, std::uint32_t v)
	{
		for (int i = 0; i < 4; i++) s[at + static_cast<std::size_t>(i)] = static_cast<char>(v >> (24 - 8 * i));
	}
	template <typename F>
	void box(std::string_view type, F &&fill)
	{
		std::size_t at = s.size();
		u32(0);
		text(type);
		fill();
		patch(at, static_cast<std::uint32_t>(s.size() - at));
	}
	template <typename F>
	void full_box(std::string_view type, unsigned version, std::uint32_t flags, F &&fill)
	{
		box(type, [&] {
			u32(version << 24 | flags);
			fill();
		});
	}
	void matrix()
	{
		for (std::uint32_t v : {0x10000u, 0u, 0u, 0u, 0x10000u, 0u, 0u, 0u, 0x40000000u}) u32(v);
	}
};

int nal_type(Codec codec, Nal nal) { return codec == Codec::h264 ? nal[0] & 31 : nal[0] >> 1 & 63; }

// Parameter sets stand in the file's header and an access unit delimiter says nothing in it.
bool sample_unit(Codec codec, int type)
{
	return codec == Codec::h264 ? type != 7 && type != 8 && type != 9 : type < 32 || type > 35;
}

void configuration(Out &o, const ClipFormat &f, const SpsInfo &sps)
{
	auto set = [&](std::string_view nal) {
		o.u16(static_cast<unsigned>(nal.size()));
		o.text(nal);
	};
	if (f.codec == Codec::h264) {
		o.box("avcC", [&] {
			o.u8(1);
			o.text(std::string_view(f.sps).substr(1, 3));  // profile, constraints, level
			o.u8(0xff);                                    // four bytes of length before each unit
			o.u8(0xe0 | 1);
			set(f.sps);
			o.u8(1);
			set(f.pps);
			if (static_cast<unsigned char>(f.sps[1]) == 100) {
				o.u8(0xfc | static_cast<unsigned>(sps.chroma_format));
				o.u8(0xf8 | static_cast<unsigned>(sps.luma_bits - 8));
				o.u8(0xf8 | static_cast<unsigned>(sps.chroma_bits - 8));
				o.u8(0);
			}
		});
		return;
	}
	o.box("hvcC", [&] {
		o.u8(1);
		for (unsigned char b : sps.profile_tier_level) o.u8(b);
		o.u16(0xf000);  // min_spatial_segmentation_idc: unknown
		o.u8(0xfc);     // parallelismType: unknown
		o.u8(0xfc | static_cast<unsigned>(sps.chroma_format));
		o.u8(0xf8 | static_cast<unsigned>(sps.luma_bits - 8));
		o.u8(0xf8 | static_cast<unsigned>(sps.chroma_bits - 8));
		o.u16(0);  // the frame rate is not constant
		o.u8(static_cast<unsigned>(sps.sub_layers) << 3 | (sps.temporal_id_nested ? 4u : 0u) | 3);
		o.u8(3);
		for (auto &[type, nal] : {std::pair{32u, &f.vps}, std::pair{33u, &f.sps}, std::pair{34u, &f.pps}}) {
			o.u8(0x80 | type);  // all of them are here, none in the samples
			o.u16(1);
			set(*nal);
		}
	});
}

} // namespace

std::vector<Nal> nal_units(const unsigned char *data, std::size_t size)
{
	std::vector<Nal> out;
	std::size_t begin = 0;
	bool open = false;
	auto close = [&](std::size_t end) {
		while (end > begin && data[end - 1] == 0) end--;
		if (open && end > begin) out.emplace_back(data + begin, end - begin);
	};
	for (std::size_t i = 0; i + 2 < size;) {
		if (data[i + 2] > 1) {
			i += 3;
		} else if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1) {
			close(i);
			begin = i += 3;
			open = true;
		} else {
			i++;
		}
	}
	close(size);
	return out;
}

std::vector<Nal> delta_picture(Codec codec, const std::vector<Nal> &units)
{
	std::vector<Nal> out;
	for (auto &nal : units)
		if (sample_unit(codec, nal_type(codec, nal))) out.push_back(nal);
	return out;
}

std::optional<ClipFormat> key_picture(Codec codec, const std::vector<Nal> &units, std::vector<Nal> &sample)
{
	ClipFormat f;
	f.codec = codec;
	bool idr = false;
	for (auto &nal : units) {
		std::string set(reinterpret_cast<const char *>(nal.data()), nal.size());
		int type = nal_type(codec, nal);
		if (codec == Codec::h264) {
			if (type == 7) f.sps = std::move(set);
			else if (type == 8) f.pps = std::move(set);
			else if (type == 5) idr = true;
		} else {
			if (type == 32) f.vps = std::move(set);
			else if (type == 33) f.sps = std::move(set);
			else if (type == 34) f.pps = std::move(set);
			else if (type >= 16 && type <= 21) idr = true;
		}
	}
	if (!idr || f.sps.size() < 4 || f.pps.empty() || (codec == Codec::h265 && f.vps.empty()) || f.sps.size() > 0xffff ||
	    f.pps.size() > 0xffff || f.vps.size() > 0xffff)
		return std::nullopt;
	auto info = read_sps(codec, f.sps);
	if (!info) return std::nullopt;
	f.width = info->width;
	f.height = info->height;
	sample = delta_picture(codec, units);
	return f;
}

std::optional<std::string> file_head(const Track &track)
{
	auto sps = read_sps(track.format.codec, track.format.sps);
	if (track.samples.empty() || !sps) return std::nullopt;
	const bool h264 = track.format.codec == Codec::h264;
	const auto count = static_cast<std::uint32_t>(track.samples.size());
	const std::int64_t start = track.samples.front().at_us;
	const std::uint64_t duration = ticks(std::max<std::int64_t>(track.end_us - start, 0));
	// Seconds since 1904.
	const std::uint64_t created = static_cast<std::uint64_t>(track.created) + 2082844800;
	std::uint64_t bytes = 0;
	for (auto &s : track.samples) bytes += s.size;
	if (bytes > 0xffff0000u - 16 * std::uint64_t(count)) return std::nullopt;

	Out o;
	o.s.reserve(4096 + std::size_t(count) * 12);
	o.box("ftyp", [&] {
		o.text("isom");
		o.u32(0x200);
		o.text("isomiso2mp41");
		o.text(h264 ? "avc1" : "hvc1");
	});
	std::size_t offsets = 0;
	o.box("moov", [&] {
		o.full_box("mvhd", 1, 0, [&] {
			o.u64(created), o.u64(created);
			o.u32(timescale);
			o.u64(duration);
			o.u32(0x10000);  // rate
			o.u16(0x100);    // volume
			o.zeros(10);
			o.matrix();
			o.zeros(24);
			o.u32(2);  // the next track
		});
		o.box("trak", [&] {
			o.full_box("tkhd", 1, 3, [&] {
				o.u64(created), o.u64(created);
				o.u32(1);
				o.zeros(4);
				o.u64(duration);
				o.zeros(16);
				o.matrix();
				o.u32(static_cast<std::uint32_t>(sps->width) << 16);
				o.u32(static_cast<std::uint32_t>(sps->height) << 16);
			});
			o.box("mdia", [&] {
				o.full_box("mdhd", 1, 0, [&] {
					o.u64(created), o.u64(created);
					o.u32(timescale);
					o.u64(duration);
					o.u16(0x55c4);  // no language
					o.u16(0);
				});
				o.full_box("hdlr", 0, 0, [&] {
					o.u32(0);
					o.text("vide");
					o.zeros(12);
					o.text(std::string_view("NanoKVM\0", 8));
				});
				o.box("minf", [&] {
					o.full_box("vmhd", 0, 1, [&] { o.zeros(8); });
					o.box("dinf", [&] {
						o.full_box("dref", 0, 0, [&] {
							o.u32(1);
							o.full_box("url ", 0, 1, [] {});
						});
					});
					o.box("stbl", [&] {
						o.full_box("stsd", 0, 0, [&] {
							o.u32(1);
							o.box(h264 ? "avc1" : "hvc1", [&] {
								o.zeros(6);
								o.u16(1);
								o.zeros(16);
								o.u16(static_cast<unsigned>(sps->width));
								o.u16(static_cast<unsigned>(sps->height));
								o.u32(0x480000), o.u32(0x480000);  // 72 dpi
								o.u32(0);
								o.u16(1);  // one picture per sample
								o.zeros(32);
								o.u16(24);
								o.u16(0xffff);
								configuration(o, track.format, *sps);
								o.box("colr", [&] {
									o.text("nclx");
									o.u16(1), o.u16(1), o.u16(1);  // BT.709
									o.u8(0);                       // limited range
								});
							});
						});
						// Times from the start of the file, so that rounding does not add up.
						o.full_box("stts", 0, 0, [&] {
							std::size_t at = o.s.size();
							o.u32(0);
							std::uint32_t entries = 0, run = 0, length = 0;
							for (std::size_t i = 0; i < track.samples.size(); i++) {
								std::int64_t next = i + 1 < track.samples.size() ? track.samples[i + 1].at_us : track.end_us;
								auto d = static_cast<std::uint32_t>(ticks(std::max(next - start, track.samples[i].at_us - start)) -
								                                    ticks(track.samples[i].at_us - start));
								if (run > 0 && d == length) {
									run++;
									continue;
								}
								if (run > 0) o.u32(run), o.u32(length), entries++;
								run = 1;
								length = d;
							}
							o.u32(run), o.u32(length), entries++;
							o.patch(at, entries);
						});
						o.full_box("stss", 0, 0, [&] {
							o.u32(static_cast<std::uint32_t>(track.gop_samples.size()));
							std::uint32_t sample = 1;
							for (auto n : track.gop_samples) {
								o.u32(sample);
								sample += n;
							}
						});
						// A chunk for each GOP.
						o.full_box("stsc", 0, 0, [&] {
							std::size_t at = o.s.size();
							o.u32(0);
							std::uint32_t entries = 0;
							for (std::size_t i = 0; i < track.gop_samples.size(); i++) {
								if (i > 0 && track.gop_samples[i] == track.gop_samples[i - 1]) continue;
								o.u32(static_cast<std::uint32_t>(i) + 1), o.u32(track.gop_samples[i]), o.u32(1);
								entries++;
							}
							o.patch(at, entries);
						});
						o.full_box("stsz", 0, 0, [&] {
							o.u32(0);
							o.u32(count);
							for (auto &s : track.samples) o.u32(s.size);
						});
						o.full_box("stco", 0, 0, [&] {
							o.u32(static_cast<std::uint32_t>(track.gop_samples.size()));
							offsets = o.s.size();
							o.zeros(4 * track.gop_samples.size());
						});
					});
				});
			});
		});
	});
	o.u32(static_cast<std::uint32_t>(bytes + 8));
	o.text("mdat");
	std::uint64_t at = o.s.size();
	if (at + bytes > 0xffffffffu) return std::nullopt;
	std::size_t sample = 0;
	for (std::size_t i = 0; i < track.gop_samples.size(); i++) {
		o.patch(offsets + 4 * i, static_cast<std::uint32_t>(at));
		for (std::uint32_t n = 0; n < track.gop_samples[i] && sample < track.samples.size(); n++) at += track.samples[sample++].size;
	}
	return std::move(o.s);
}

} // namespace nkos::video::mp4
