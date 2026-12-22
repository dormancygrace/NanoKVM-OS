#include "kvmswitch/xh_hk4401_proto.hpp"

namespace nkos::kvmswitch::xh_hk4401 {

std::size_t build_select(Variant variant, int channel, std::array<std::uint8_t, 16> &out, int channels)
{
	if (channel < 1 || channel > channels || channels > max_channels) return 0;
	std::size_t n = 0;
	auto put = [&](const char *text) {
		while (*text) out[n++] = static_cast<std::uint8_t>(*text++);
	};
	auto digit = static_cast<std::uint8_t>('0' + channel);
	auto report = [&] {
		put("G0");
		out[n++] = digit;
		put("gA");
	};
	switch (variant) {
	case Variant::v1:
		put("SW");
		out[n++] = digit;
		put("\r\nA");
		report();
		break;
	case Variant::v2:
		report();
		out[n++] = 0;
		break;
	case Variant::v3:
		put("SW");
		out[n++] = digit;
		put("\r\n");
		break;
	}
	return n;
}

int Parser::feed(std::span<const std::uint8_t> bytes, int *count)
{
	int last = 0;
	if (count) *count = 0;
	for (std::uint8_t b : bytes) {
		bool advanced = false;
		switch (matched_) {
		case 0: advanced = b == 'G'; break;
		case 1: advanced = b == '0'; break;
		case 2:
			advanced = b >= '1' && b <= '8';
			digit_ = b;
			break;
		case 3: advanced = b == 'g'; break;
		case 4: advanced = b == 'A'; break;
		}
		if (!advanced) {
			// The byte that broke a report may begin the next one.
			matched_ = b == 'G' ? 1 : 0;
			continue;
		}
		if (++matched_ < 5) continue;
		matched_ = 0;
		int channel = digit_ - '0';
		if (channel > channels) {
			// A report of a relative of this switch with more ports: not a channel of this one.
			ignored++;
			continue;
		}
		reports++;
		last = channel;
		if (count) ++*count;
	}
	return last;
}

} // namespace nkos::kvmswitch::xh_hk4401
