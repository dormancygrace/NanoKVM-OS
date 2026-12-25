// GHASH over whole blocks with the 4 KiB table of AES::prepareGHASH() (0003-table-ghash.patch), for the CPUs without
// carry-less multiplication. The C906 has it in assembly (soc/sg2002/cpu/go-crypto-c906/gen_ghash_table.py).
// 1392 bytes on a Cortex-A53: 7.9 us; ZeroTier's own bit-sliced multiplication 22.6; NEON polynomial products 9.8.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

// What the eight bits shifted out at the low end add at the high end.
constexpr std::array<uint64_t, 256> reduction = [] {
	std::array<uint64_t, 256> out {};
	for (unsigned int i = 0; i < 256; ++i) {
		uint64_t hi = 0, lo = i;
		for (int bit = 0; bit < 8; ++bit) {
			const uint64_t carry = (uint64_t(0) - (lo & 1)) & UINT64_C(0xe100000000000000);
			lo = (hi << 63) | (lo >> 1);
			hi = (hi >> 1) ^ carry;
		}
		out[i] = hi;
	}
	return out;
}();

uint64_t bigEndian(const uint8_t* in) noexcept
{
	uint64_t value;
	std::memcpy(&value, in, sizeof(value));
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	value = __builtin_bswap64(value);
#endif
	return value;
}

}	// anonymous namespace

// acc: the low, then the high half; table: 256 low halves, then 256 high ones.
extern "C" void zt_ghash_blocks(uint64_t acc[2], const uint64_t* table, const uint8_t* in, size_t blocks)
{
	uint64_t lo = acc[0], hi = acc[1];
	for (; blocks; --blocks, in += 16) {
		const uint64_t halves[2] = { lo ^ bigEndian(in + 8), hi ^ bigEndian(in) };
		lo = hi = 0;
		for (uint64_t half : halves) {
			for (int i = 0; i < 8; ++i, half >>= 8) {
				const uint64_t carry = reduction[lo & 255];
				lo = (lo >> 8) | (hi << 56);
				hi = (hi >> 8) ^ carry;
				lo ^= table[half & 255];
				hi ^= table[256 + (half & 255)];
			}
		}
	}
	acc[0] = lo;
	acc[1] = hi;
}
