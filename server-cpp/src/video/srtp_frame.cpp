#include "video/srtp_frame.hpp"

#include "common/log.hpp"
#include "device/soc.hpp"

#include <openssl/aes.h>
#include <openssl/evp.h>
#include <openssl/sha.h>

#if defined(__riscv_xtheadvector)
#include <bit>
#include <riscv_vector.h>
#define NKOS_SRTP_VECTOR 1
#endif

#include <atomic>
#include <cerrno>
#include <climits>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <optional>
#include <sys/ioctl.h>
#include <unistd.h>
#include <vector>

// The OpenSSL low-level AES and SHA-1 calls take one block at a time with no context set-up: what a per-packet tail
// and outer HMAC block need (the EVP interface costs more than the block here). A whole payload goes through EVP, which
// has the fastest AES-CTR of the CPU: many blocks at once with its vector or AES instructions.
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

namespace nkos::video::srtp_frame {

namespace {

// The driver's ABI (platform/hwcrypto.h).
constexpr unsigned abi = 1;
constexpr std::size_t engine_max = 4096;
constexpr std::size_t chain_max = 64;
struct ChainPacket {
	std::uint64_t data;
	std::uint32_t length, crypt_offset, crypt_length, reserved;
	std::uint8_t iv[16], state[20];
	std::uint32_t reserved2;
};
struct ChainRequest {
	std::uint32_t version, count;
	std::uint8_t key[16], state[20];
	std::uint32_t reserved;
	std::uint64_t packets;
	std::uint32_t reserved2[4];
};
static_assert(sizeof(ChainPacket) == 64);
static_assert(sizeof(ChainRequest) == 72);
constexpr unsigned long chain_ioctl = (3ul << 30) | (sizeof(ChainRequest) << 16) | ('K' << 8) | 0xc5;

constexpr std::size_t batch_max = 16;
constexpr std::size_t batch_bytes = 65536;
struct GcmPacket {
	std::uint8_t j0[16], aad[16];
	std::uint32_t aad_length, length;
	std::uint64_t data;
};
struct GcmRequest {
	std::uint32_t version, count, key_length, reserved;
	std::uint8_t key[32], h[16];
	std::uint64_t packets;
	std::uint32_t reserved2[4];
};
static_assert(sizeof(GcmPacket) == 48);
static_assert(sizeof(GcmRequest) == 88);
constexpr unsigned long gcm_ioctl = (3ul << 30) | (sizeof(GcmRequest) << 16) | ('K' << 8) | 0xc6;

constexpr std::size_t tag_length = 10;
constexpr std::size_t gcm_tag_length = 16;

// The engine, shared by every connection; given up (software from then on) after the first failure.
std::mutex device_mutex;
int device = -2;  // -2 not opened yet, -1 none
std::atomic<bool> device_failed{false};

int engine()
{
	std::lock_guard lock(device_mutex);
	if (device == -2) {
		device = ::open("/dev/nanokvm-hwcrypto", O_RDWR | O_CLOEXEC);
		if (device < 0) log::info("SRTP: device unavailable ({}); using software", std::strerror(errno));
		else log::info("SRTP: packet accelerator enabled");
	}
	return device_failed ? -1 : device;
}

void engine_failed()
{
	if (!device_failed.exchange(true)) log::warn("SRTP: hardware disabled ({}); using software", std::strerror(errno));
}

void put32(std::byte *p, std::uint32_t v)
{
	p[0] = std::byte(v >> 24);
	p[1] = std::byte(v >> 16);
	p[2] = std::byte(v >> 8);
	p[3] = std::byte(v);
}

// RFC 3711 4.3: the AES-CM key derivation, key_derivation_rate 0.
void derive(const AES_KEY &master, const unsigned char *salt, unsigned char label, unsigned char *out, std::size_t n)
{
	unsigned char iv[16] = {};
	std::memcpy(iv, salt, 14);
	iv[7] ^= label;
	for (std::size_t done = 0, counter = 0; done < n; counter++) {
		iv[14] = static_cast<unsigned char>(counter >> 8);
		iv[15] = static_cast<unsigned char>(counter);
		unsigned char block[16];
		AES_encrypt(iv, block, &master);
		std::size_t take = std::min<std::size_t>(16, n - done);
		std::memcpy(out + done, block, take);
		done += take;
	}
}

struct Item {
	std::byte *data;
	std::size_t size, header;
	std::uint32_t ssrc, roc;
	std::uint16_t seq;
	unsigned char iv[16];
};

// The packets of a connection as both profiles need them: header length, SSRC and rollover counter.
class Reader {
public:
	bool read(std::byte *data, std::size_t size, Item &it)
	{
		if (size < 12) return false;
		auto u8 = [&](std::size_t i) { return std::to_integer<unsigned>(data[i]); };
		std::size_t header = 12 + 4 * (u8(0) & 0x0f);
		if (u8(0) & 0x10) {
			if (size < header + 4) return false;
			header += 4 + 4 * ((u8(header + 2) << 8) | u8(header + 3));
		}
		// EVP_EncryptUpdate takes the payload length as an int.
		if (size < header || size - header > INT_MAX) return false;
		it.data = data;
		it.size = size;
		it.header = header;
		it.seq = static_cast<std::uint16_t>((u8(2) << 8) | u8(3));
		it.ssrc = (u8(8) << 24) | (u8(9) << 16) | (u8(10) << 8) | u8(11);
		it.roc = rollover(it.ssrc, it.seq);
		return true;
	}

private:
	struct Roc {
		std::uint32_t roc = 0;
		std::uint16_t highest = 0;
		bool seen = false;
	};

	// The sender's rollover counter for seq (RFC 3711 3.3.1): the highest sequence number sent so far decides
	// whether seq wrapped forward or is an older (retransmitted) one.
	std::uint32_t rollover(std::uint32_t ssrc, std::uint16_t seq)
	{
		Roc &r = rocs_[ssrc];
		if (!r.seen) {
			r = Roc{0, seq, true};
			return 0;
		}
		std::uint32_t v = r.roc;
		if (r.highest < 32768) {
			if (seq > r.highest && seq - r.highest > 32768) v = r.roc - 1;
		} else if (seq < r.highest - 32768) {
			v = r.roc + 1;
		}
		if (v == r.roc + 1 || (v == r.roc && seq > r.highest)) {
			r.roc = v;
			r.highest = seq;
		}
		return v;
	}

	std::map<std::uint32_t, Roc> rocs_;
};

struct FreeCipher {
	void operator()(EVP_CIPHER_CTX *c) const { EVP_CIPHER_CTX_free(c); }
};
using Cipher = std::unique_ptr<EVP_CIPHER_CTX, FreeCipher>;

// AEAD_AES_128_GCM (RFC 7714).
class Gcm final : public Protector {
public:
	Gcm(const unsigned char *master_key, const unsigned char *master_salt, bool use_engine) : use_engine_(use_engine)
	{
		AES_KEY master, session;
		AES_set_encrypt_key(master_key, 128, &master);
		// The 96-bit salt takes the place of the 112-bit one's first 12 bytes.
		unsigned char salt[14] = {};
		std::memcpy(salt, master_salt, sizeof salt_);
		derive(master, salt, 0, key_, sizeof key_);
		derive(master, salt, 2, salt_, sizeof salt_);
		AES_set_encrypt_key(key_, 128, &session);
		AES_encrypt(hash_key_, hash_key_, &session);
		if (!ctx_ || EVP_EncryptInit_ex(ctx_.get(), EVP_aes_128_gcm(), nullptr, key_, nullptr) != 1) ctx_.reset();
	}

	bool protect(std::byte **packets, std::size_t *sizes, std::size_t count) override
	{
		std::vector<Item> items(count);
		for (std::size_t i = 0; i < count; i++) {
			if (!reader_.read(packets[i], sizes[i], items[i])) return false;
			nonce(items[i]);
		}
		std::size_t done = 0;
		int fd = use_engine_ ? engine() : -1;
		while (fd >= 0 && done < count) {
			auto n = batch(fd, items.data() + done, count - done);
			if (!n) return false;
			if (*n == 0) break;
			done += *n;
		}
		for (std::size_t i = done; i < count; i++)
			if (!software(items[i])) return false;
		for (std::size_t i = 0; i < count; i++) sizes[i] = items[i].size + gcm_tag_length;
		return true;
	}

private:
	// IV = salt XOR (00 00 | SSRC | ROC | SEQ), and behind it GCM's first counter.
	void nonce(Item &it) const
	{
		std::memset(it.iv, 0, sizeof it.iv);
		put32(reinterpret_cast<std::byte *>(it.iv + 2), it.ssrc);
		put32(reinterpret_cast<std::byte *>(it.iv + 6), it.roc);
		it.iv[10] = static_cast<unsigned char>(it.seq >> 8);
		it.iv[11] = static_cast<unsigned char>(it.seq);
		for (std::size_t b = 0; b < sizeof salt_; b++) it.iv[b] ^= salt_[b];
		it.iv[15] = 1;
	}

	// The number of packets completed. Zero allows a software retry. A partial copy invalidates the batch.
	std::optional<std::size_t> batch(int fd, Item *items, std::size_t count)
	{
		GcmPacket packets[batch_max] = {};
		std::size_t n = 0, size = 0, room = 0;
		for (; n < count && n < batch_max; n++) {
			const Item &it = items[n];
			std::size_t length = it.size - it.header, takes = ((length + 15) & ~std::size_t(15)) + 16;
			if (length == 0 || length > engine_max || it.header > sizeof packets[n].aad || room + takes > batch_bytes) break;
			room += takes;
			size += it.size;
			std::memcpy(packets[n].j0, it.iv, 16);
			std::memcpy(packets[n].aad, it.data, it.header);
			packets[n].aad_length = static_cast<std::uint32_t>(it.header);
			packets[n].length = static_cast<std::uint32_t>(length);
			packets[n].data = reinterpret_cast<std::uintptr_t>(it.data + it.header);
		}
		if (n == 0 || size < soc::chip.crypto.srtp_gcm_bytes) return 0;
		GcmRequest r{};
		r.version = abi;
		r.count = static_cast<std::uint32_t>(n);
		r.key_length = sizeof key_;
		std::memcpy(r.key, key_, sizeof key_);
		std::memcpy(r.h, hash_key_, sizeof hash_key_);
		r.packets = reinterpret_cast<std::uintptr_t>(packets);
		if (::ioctl(fd, gcm_ioctl, &r) == 0) return n;
		// HWCRYPTO_GCM_BATCH may have copied some packets back in place on EFAULT.
		const bool partial = errno == EFAULT;
		engine_failed();
		if (partial) return std::nullopt;
		return 0;
	}

	bool software(Item &it)
	{
		auto *p = reinterpret_cast<unsigned char *>(it.data);
		const int header = static_cast<int>(it.header), payload = static_cast<int>(it.size - it.header);
		int n = 0;
		return ctx_ && EVP_EncryptInit_ex(ctx_.get(), nullptr, nullptr, nullptr, it.iv) == 1 &&
		       EVP_EncryptUpdate(ctx_.get(), nullptr, &n, p, header) == 1 &&
		       (payload == 0 || EVP_EncryptUpdate(ctx_.get(), p + header, &n, p + header, payload) == 1) &&
		       EVP_EncryptFinal_ex(ctx_.get(), p + it.size, &n) == 1 &&
		       EVP_CIPHER_CTX_ctrl(ctx_.get(), EVP_CTRL_GCM_GET_TAG, gcm_tag_length, p + it.size) == 1;
	}

	bool use_engine_;
	unsigned char key_[16], salt_[12], hash_key_[16] = {};
	Cipher ctx_{EVP_CIPHER_CTX_new()};
	Reader reader_;
};

// AES128_CM_HMAC_SHA1_80 (RFC 3711).
class CtrSha1 final : public Protector {
public:
	CtrSha1(const unsigned char *master_key, const unsigned char *master_salt, bool use_engine) : use_engine_(use_engine)
	{
		AES_KEY master;
		AES_set_encrypt_key(master_key, 128, &master);
		derive(master, master_salt, 0, key_, 16);
		unsigned char auth[20];
		derive(master, master_salt, 1, auth, 20);
		derive(master, master_salt, 2, salt_, 14);
		AES_set_encrypt_key(key_, 128, &aes_);
		if (!ctr_ || EVP_EncryptInit_ex(ctr_.get(), EVP_aes_128_ctr(), nullptr, key_, nullptr) != 1) ctr_.reset();
		unsigned char ipad[64] = {}, opad[64] = {};
		std::memcpy(ipad, auth, 20);
		std::memcpy(opad, auth, 20);
		for (int i = 0; i < 64; i++) {
			ipad[i] ^= 0x36;
			opad[i] ^= 0x5c;
		}
		SHA1_Init(&inner_);
		SHA1_Update(&inner_, ipad, 64);
		SHA1_Init(&outer_);
		SHA1_Update(&outer_, opad, 64);
		const unsigned h[5] = {inner_.h0, inner_.h1, inner_.h2, inner_.h3, inner_.h4};
		for (int i = 0; i < 5; i++) put32(reinterpret_cast<std::byte *>(inner_state_ + 4 * i), h[i]);
	}

	bool protect(std::byte **packets, std::size_t *sizes, std::size_t count) override
	{
		std::vector<Item> items(count);
		for (std::size_t i = 0; i < count; i++)
			if (!prepare(packets[i], sizes[i], items[i])) return false;
		std::size_t done = 0;
		int fd = use_engine_ ? engine() : -1;
		if (fd >= 0) {
			// The engine takes whole 16-byte blocks of payloads at a 4-byte aligned offset, at most engine_max
			// bytes with the hash padding, chain_max packets a request; the others are done in software.
			while (done < count) {
				std::size_t first = done, n = 0, bytes = 0;
				for (std::size_t i = done; i < count && i < done + chain_max; i++) bytes += items[i].size;
				if (bytes < soc::chip.crypto.srtp_bytes) break;
				ChainPacket chain[chain_max];
				while (done + n < count && n < chain_max) {
					Item &it = items[done + n];
					std::size_t crypt = (it.size - it.header) & ~std::size_t(15);
					std::size_t end = it.size + 4;
					std::size_t total = (end + 9 + 63) & ~std::size_t(63);
					if (crypt == 0 || it.header % 4 != 0 || total > engine_max || total - it.size > room) break;
					tail(it);
					put32(it.data + it.size, it.roc);
					it.data[end] = std::byte(0x80);
					std::memset(it.data + end + 1, 0, total - 8 - end - 1);
					std::uint64_t bits = std::uint64_t(64 + end) * 8;
					for (int b = 0; b < 8; b++) it.data[total - 1 - b] = std::byte(bits >> (8 * b));
					ChainPacket &p = chain[n];
					std::memset(&p, 0, sizeof p);
					p.data = reinterpret_cast<std::uintptr_t>(it.data);
					p.length = static_cast<std::uint32_t>(total);
					p.crypt_offset = static_cast<std::uint32_t>(it.header);
					p.crypt_length = static_cast<std::uint32_t>(crypt);
					std::memcpy(p.iv, it.iv, 16);
					n++;
				}
				if (n == 0) break;
				ChainRequest r{};
				r.version = abi;
				r.count = static_cast<std::uint32_t>(n);
				std::memcpy(r.key, key_, 16);
				std::memcpy(r.state, inner_state_, 20);
				r.packets = reinterpret_cast<std::uintptr_t>(chain);
				std::size_t completed = 0;
				if (::ioctl(fd, chain_ioctl, &r) == 0) {
					completed = r.count;
				} else {
					engine_failed();
				}
				std::size_t k = 0;
#if defined(NKOS_SRTP_VECTOR)
				for (; k + 4 <= completed; k += 4)
					finish_four(items.data() + first + k, chain + k, outer_);
#endif
				for (; k < completed; ++k)
					finish(items[first + k], chain[k].state);
				// A packet the engine did not take goes back to plaintext: the partial block's key stream again.
				for (std::size_t pending = completed; pending < n; ++pending) tail(items[first + pending]);
				done = first + completed;
				if (completed < n) break;
			}
		}
		for (std::size_t i = done; i < count; i++)
			if (!software(items[i])) return false;
		for (std::size_t i = 0; i < count; i++) sizes[i] = items[i].size + tag_length;
		return true;
	}

private:
	// The packet with its IV.
	bool prepare(std::byte *data, std::size_t size, Item &it)
	{
		if (!reader_.read(data, size, it)) return false;
		// IV = (k_s * 2^16) XOR (SSRC * 2^64) XOR (index * 2^16), index = ROC * 2^16 + SEQ.
		std::memset(it.iv, 0, 16);
		std::memcpy(it.iv, salt_, 14);
		for (int b = 0; b < 4; b++) it.iv[4 + b] ^= static_cast<unsigned char>(it.ssrc >> (24 - 8 * b));
		std::uint64_t index = (std::uint64_t(it.roc) << 16) | it.seq;
		for (int b = 0; b < 6; b++) it.iv[8 + b] ^= static_cast<unsigned char>(index >> (40 - 8 * b));
		return true;
	}

	// XORs the payload's last partial block with its key stream (the engine takes whole blocks).
	void tail(Item &it)
	{
		std::size_t payload = it.size - it.header;
		std::size_t blocks = payload / 16;
		std::size_t rest = payload % 16;
		if (!rest) return;
		unsigned char counter[16], stream[16];
		std::memcpy(counter, it.iv, 16);
		std::uint64_t low = 0;
		for (int b = 0; b < 8; b++) low = (low << 8) | counter[8 + b];
		std::uint64_t added = low + blocks;
		if (added < low)
			for (int b = 7; b >= 0 && ++counter[b] == 0; b--) {
			}
		for (int b = 0; b < 8; b++) counter[8 + b] = static_cast<unsigned char>(added >> (56 - 8 * b));
		AES_encrypt(counter, stream, &aes_);
		std::byte *p = it.data + it.header + 16 * blocks;
		for (std::size_t i = 0; i < rest; i++) p[i] ^= std::byte(stream[i]);
	}

	// The HMAC's outer block over the inner digest; the 80-bit tag after the payload.
	void finish(Item &it, const unsigned char *inner)
	{
		SHA_CTX ctx = outer_;
		alignas(8) unsigned char block[64] = {};
		std::memcpy(block, inner, 20);
		block[20] = 0x80;
		// Big-endian bit length of the outer pad and inner digest, (64 + 20) * 8.
		block[62] = 0x02;
		block[63] = 0xa0;
		SHA1_Transform(&ctx, block);
		std::byte *tag = it.data + it.size;
		put32(tag, ctx.h0);
		put32(tag + 4, ctx.h1);
		tag[8] = std::byte(ctx.h2 >> 24);
		tag[9] = std::byte(ctx.h2 >> 16);
	}

#if defined(NKOS_SRTP_VECTOR) && !defined(__clang__)
	// HMAC-SHA1-80 on four packets. The keyed outer state has consumed 64 bytes.
	// The last block contains the 20-byte inner digest, padding and the 672-bit length.
	[[gnu::noinline]] static void finish_four(Item *items, const ChainPacket *chain, const SHA_CTX &outer)
	{
		using V = vuint32m1_t;
		constexpr std::size_t lanes = 4;
		alignas(16) std::uint32_t words[16][lanes] = {};
		for (unsigned lane = 0; lane < lanes; ++lane) {
			for (unsigned j = 0; j < 5; ++j) {
				std::uint32_t value;
				std::memcpy(&value, chain[lane].state + 4 * j, sizeof value);
				words[j][lane] = std::byteswap(value);
			}
			words[5][lane] = 0x80000000u;
			words[15][lane] = (64 + 20) * 8;
		}

		auto broadcast = [](std::uint32_t x) { return __riscv_vmv_v_x_u32m1(x, lanes); };
		auto rotate = [](V x, unsigned bits) {
			return __riscv_vor_vv_u32m1(__riscv_vsll_vx_u32m1(x, bits, lanes), __riscv_vsrl_vx_u32m1(x, 32 - bits, lanes), lanes);
		};
		auto load = [&](unsigned j) { return __riscv_vle32_v_u32m1(words[j & 15], lanes); };
		auto xor2 = [](V x, V y) { return __riscv_vxor_vv_u32m1(x, y, lanes); };
		auto and2 = [](V x, V y) { return __riscv_vand_vv_u32m1(x, y, lanes); };
		auto or2 = [](V x, V y) { return __riscv_vor_vv_u32m1(x, y, lanes); };
		auto add = [](V x, V y) { return __riscv_vadd_vv_u32m1(x, y, lanes); };
		V a = broadcast(outer.h0), b = broadcast(outer.h1), c = broadcast(outer.h2);
		V d = broadcast(outer.h3), e = broadcast(outer.h4);
		constexpr std::uint32_t constants[] = {0x5a827999, 0x6ed9eba1, 0x8f1bbcdc, 0xca62c1d6};
		// One turn of the message schedule per iteration keeps its indices constant.
		for (unsigned base = 0; base < 80; base += 16) {
#pragma GCC unroll 16
			for (unsigned i = 0; i < 16; ++i) {
				const unsigned round = base + i;
				V w = load(round);
				if (round >= 16) {
					w = rotate(xor2(xor2(load(round - 3), load(round - 8)), xor2(load(round - 14), w)), 1);
					__riscv_vse32_v_u32m1(words[round & 15], w, lanes);
				}
				V f;
				if (round < 20) f = xor2(d, and2(b, xor2(c, d)));
				else if (round >= 40 && round < 60) f = or2(and2(b, c), and2(or2(b, c), d));
				else f = xor2(xor2(b, c), d);
				const V next = add(add(e, rotate(a, 5)), add(f, __riscv_vadd_vx_u32m1(w, constants[round / 20], lanes)));
				e = d;
				d = c;
				c = rotate(b, 30);
				b = a;
				a = next;
			}
		}
		__riscv_vse32_v_u32m1(words[0], __riscv_vadd_vx_u32m1(a, outer.h0, lanes), lanes);
		__riscv_vse32_v_u32m1(words[1], __riscv_vadd_vx_u32m1(b, outer.h1, lanes), lanes);
		__riscv_vse32_v_u32m1(words[2], __riscv_vadd_vx_u32m1(c, outer.h2, lanes), lanes);
		for (unsigned lane = 0; lane < lanes; ++lane) {
			std::byte *tag = items[lane].data + items[lane].size;
			put32(tag, words[0][lane]);
			put32(tag + 4, words[1][lane]);
			tag[8] = std::byte(words[2][lane] >> 24);
			tag[9] = std::byte(words[2][lane] >> 16);
		}
	}
#elif defined(NKOS_SRTP_VECTOR)
	// Clang: the round below is written out in XTheadVector instructions. Its order (the schedule word and constant
	// added to e first, then the rotation, then f) takes 6.2-6.5 us for four blocks on the SG2002; the intrinsics
	// above compiled by nanokvm-llvm take 7.3-7.5 us, as long as four OpenSSL SHA1_Transform calls.
	// Four SHA-1 compressions at once, one per 32-bit lane: words[j][lane] is message word j of a lane, all four lanes
	// start from the same state h. The schedule stays in v16..v31, the working state in v1..v5 (the names of a..e
	// move by one register per round), the round constant in v9; v6..v8 are scratch. Returns the first three
	// state words of each lane in words[0..2].
	#define SHA4_ROL(x, l, r) "th.vsll.vi	v6, " x ", " #l "\n\tth.vsrl.vi	" x ", " x ", " #r "\n\tth.vor.vv	" x ", " x ", v6\n\t"
	#define SHA4_F1(b, c, d) "th.vxor.vv	v7, " c ", " d "\n\tth.vand.vv	v7, v7, " b "\n\tth.vxor.vv	v7, v7, " d "\n\t"
	#define SHA4_F2(b, c, d) "th.vxor.vv	v7, " b ", " c "\n\tth.vxor.vv	v7, v7, " d "\n\t"
	#define SHA4_F3(b, c, d) "th.vor.vv	v7, " b ", " c "\n\tth.vand.vv	v7, v7, " d "\n\tth.vand.vv	v10, " b ", " c "\n\tth.vor.vv	v7, v7, v10\n\t"
	#define R(F, a, b, c, d, e, w) \
		"th.vadd.vv	v8, " w ", v9\n\tth.vsll.vi	v6, " a ", 5\n\tth.vadd.vv	" e ", " e ", v8\n\tth.vsrl.vi	v8, " a ", 27\n\t" \
		"th.vor.vv	v6, v6, v8\n\t" SHA4_##F(b, c, d) "th.vadd.vv	" e ", " e ", v6\n\t" \
		"th.vadd.vv	" e ", " e ", v7\n\t" SHA4_ROL(b, 30, 2)
	#define RS(F, a, b, c, d, e, w, w3, w8, w14) \
		"th.vxor.vv	" w ", " w ", " w3 "\n\tth.vxor.vv	" w ", " w ", " w8 "\n\tth.vxor.vv	" w ", " w ", " w14 "\n\t" SHA4_ROL(w, 1, 31) \
		R(F, a, b, c, d, e, w)
	[[gnu::noinline]] static void sha1_four(std::uint32_t (*words)[4], const std::uint32_t h[5])
	{
		std::uint32_t *p = &words[0][0];
		std::size_t four = 4, step = 16;
		__asm__ volatile(
			".option push\n\t"
			".option arch, +xtheadvector\n\t"
			"th.vsetvli	zero, %[four], e32, m1\n\t"
			"mv	t0, %[p]\n\t"
			"th.vle.v	v16, (t0)\n\tadd	t0, t0, %[step]\n\tth.vle.v	v17, (t0)\n\tadd	t0, t0, %[step]\n\t"
			"th.vle.v	v18, (t0)\n\tadd	t0, t0, %[step]\n\tth.vle.v	v19, (t0)\n\tadd	t0, t0, %[step]\n\t"
			"th.vle.v	v20, (t0)\n\tadd	t0, t0, %[step]\n\tth.vle.v	v21, (t0)\n\tadd	t0, t0, %[step]\n\t"
			"th.vle.v	v22, (t0)\n\tadd	t0, t0, %[step]\n\tth.vle.v	v23, (t0)\n\tadd	t0, t0, %[step]\n\t"
			"th.vle.v	v24, (t0)\n\tadd	t0, t0, %[step]\n\tth.vle.v	v25, (t0)\n\tadd	t0, t0, %[step]\n\t"
			"th.vle.v	v26, (t0)\n\tadd	t0, t0, %[step]\n\tth.vle.v	v27, (t0)\n\tadd	t0, t0, %[step]\n\t"
			"th.vle.v	v28, (t0)\n\tadd	t0, t0, %[step]\n\tth.vle.v	v29, (t0)\n\tadd	t0, t0, %[step]\n\t"
			"th.vle.v	v30, (t0)\n\tadd	t0, t0, %[step]\n\tth.vle.v	v31, (t0)\n\t"
			"th.vmv.v.x	v1, %[h0]\n\tth.vmv.v.x	v2, %[h1]\n\tth.vmv.v.x	v3, %[h2]\n\t"
			"th.vmv.v.x	v4, %[h3]\n\tth.vmv.v.x	v5, %[h4]\n\t"
			"th.vmv.v.x	v9, %[k0]\n\t"
			R(F1, "v1", "v2", "v3", "v4", "v5", "v16")
			R(F1, "v5", "v1", "v2", "v3", "v4", "v17")
			R(F1, "v4", "v5", "v1", "v2", "v3", "v18")
			R(F1, "v3", "v4", "v5", "v1", "v2", "v19")
			R(F1, "v2", "v3", "v4", "v5", "v1", "v20")
			R(F1, "v1", "v2", "v3", "v4", "v5", "v21")
			R(F1, "v5", "v1", "v2", "v3", "v4", "v22")
			R(F1, "v4", "v5", "v1", "v2", "v3", "v23")
			R(F1, "v3", "v4", "v5", "v1", "v2", "v24")
			R(F1, "v2", "v3", "v4", "v5", "v1", "v25")
			R(F1, "v1", "v2", "v3", "v4", "v5", "v26")
			R(F1, "v5", "v1", "v2", "v3", "v4", "v27")
			R(F1, "v4", "v5", "v1", "v2", "v3", "v28")
			R(F1, "v3", "v4", "v5", "v1", "v2", "v29")
			R(F1, "v2", "v3", "v4", "v5", "v1", "v30")
			R(F1, "v1", "v2", "v3", "v4", "v5", "v31")
			RS(F1, "v5", "v1", "v2", "v3", "v4", "v16", "v29", "v24", "v18")
			RS(F1, "v4", "v5", "v1", "v2", "v3", "v17", "v30", "v25", "v19")
			RS(F1, "v3", "v4", "v5", "v1", "v2", "v18", "v31", "v26", "v20")
			RS(F1, "v2", "v3", "v4", "v5", "v1", "v19", "v16", "v27", "v21")
			"th.vmv.v.x	v9, %[k1]\n\t"
			RS(F2, "v1", "v2", "v3", "v4", "v5", "v20", "v17", "v28", "v22")
			RS(F2, "v5", "v1", "v2", "v3", "v4", "v21", "v18", "v29", "v23")
			RS(F2, "v4", "v5", "v1", "v2", "v3", "v22", "v19", "v30", "v24")
			RS(F2, "v3", "v4", "v5", "v1", "v2", "v23", "v20", "v31", "v25")
			RS(F2, "v2", "v3", "v4", "v5", "v1", "v24", "v21", "v16", "v26")
			RS(F2, "v1", "v2", "v3", "v4", "v5", "v25", "v22", "v17", "v27")
			RS(F2, "v5", "v1", "v2", "v3", "v4", "v26", "v23", "v18", "v28")
			RS(F2, "v4", "v5", "v1", "v2", "v3", "v27", "v24", "v19", "v29")
			RS(F2, "v3", "v4", "v5", "v1", "v2", "v28", "v25", "v20", "v30")
			RS(F2, "v2", "v3", "v4", "v5", "v1", "v29", "v26", "v21", "v31")
			RS(F2, "v1", "v2", "v3", "v4", "v5", "v30", "v27", "v22", "v16")
			RS(F2, "v5", "v1", "v2", "v3", "v4", "v31", "v28", "v23", "v17")
			RS(F2, "v4", "v5", "v1", "v2", "v3", "v16", "v29", "v24", "v18")
			RS(F2, "v3", "v4", "v5", "v1", "v2", "v17", "v30", "v25", "v19")
			RS(F2, "v2", "v3", "v4", "v5", "v1", "v18", "v31", "v26", "v20")
			RS(F2, "v1", "v2", "v3", "v4", "v5", "v19", "v16", "v27", "v21")
			RS(F2, "v5", "v1", "v2", "v3", "v4", "v20", "v17", "v28", "v22")
			RS(F2, "v4", "v5", "v1", "v2", "v3", "v21", "v18", "v29", "v23")
			RS(F2, "v3", "v4", "v5", "v1", "v2", "v22", "v19", "v30", "v24")
			RS(F2, "v2", "v3", "v4", "v5", "v1", "v23", "v20", "v31", "v25")
			"th.vmv.v.x	v9, %[k2]\n\t"
			RS(F3, "v1", "v2", "v3", "v4", "v5", "v24", "v21", "v16", "v26")
			RS(F3, "v5", "v1", "v2", "v3", "v4", "v25", "v22", "v17", "v27")
			RS(F3, "v4", "v5", "v1", "v2", "v3", "v26", "v23", "v18", "v28")
			RS(F3, "v3", "v4", "v5", "v1", "v2", "v27", "v24", "v19", "v29")
			RS(F3, "v2", "v3", "v4", "v5", "v1", "v28", "v25", "v20", "v30")
			RS(F3, "v1", "v2", "v3", "v4", "v5", "v29", "v26", "v21", "v31")
			RS(F3, "v5", "v1", "v2", "v3", "v4", "v30", "v27", "v22", "v16")
			RS(F3, "v4", "v5", "v1", "v2", "v3", "v31", "v28", "v23", "v17")
			RS(F3, "v3", "v4", "v5", "v1", "v2", "v16", "v29", "v24", "v18")
			RS(F3, "v2", "v3", "v4", "v5", "v1", "v17", "v30", "v25", "v19")
			RS(F3, "v1", "v2", "v3", "v4", "v5", "v18", "v31", "v26", "v20")
			RS(F3, "v5", "v1", "v2", "v3", "v4", "v19", "v16", "v27", "v21")
			RS(F3, "v4", "v5", "v1", "v2", "v3", "v20", "v17", "v28", "v22")
			RS(F3, "v3", "v4", "v5", "v1", "v2", "v21", "v18", "v29", "v23")
			RS(F3, "v2", "v3", "v4", "v5", "v1", "v22", "v19", "v30", "v24")
			RS(F3, "v1", "v2", "v3", "v4", "v5", "v23", "v20", "v31", "v25")
			RS(F3, "v5", "v1", "v2", "v3", "v4", "v24", "v21", "v16", "v26")
			RS(F3, "v4", "v5", "v1", "v2", "v3", "v25", "v22", "v17", "v27")
			RS(F3, "v3", "v4", "v5", "v1", "v2", "v26", "v23", "v18", "v28")
			RS(F3, "v2", "v3", "v4", "v5", "v1", "v27", "v24", "v19", "v29")
			"th.vmv.v.x	v9, %[k3]\n\t"
			RS(F2, "v1", "v2", "v3", "v4", "v5", "v28", "v25", "v20", "v30")
			RS(F2, "v5", "v1", "v2", "v3", "v4", "v29", "v26", "v21", "v31")
			RS(F2, "v4", "v5", "v1", "v2", "v3", "v30", "v27", "v22", "v16")
			RS(F2, "v3", "v4", "v5", "v1", "v2", "v31", "v28", "v23", "v17")
			RS(F2, "v2", "v3", "v4", "v5", "v1", "v16", "v29", "v24", "v18")
			RS(F2, "v1", "v2", "v3", "v4", "v5", "v17", "v30", "v25", "v19")
			RS(F2, "v5", "v1", "v2", "v3", "v4", "v18", "v31", "v26", "v20")
			RS(F2, "v4", "v5", "v1", "v2", "v3", "v19", "v16", "v27", "v21")
			RS(F2, "v3", "v4", "v5", "v1", "v2", "v20", "v17", "v28", "v22")
			RS(F2, "v2", "v3", "v4", "v5", "v1", "v21", "v18", "v29", "v23")
			RS(F2, "v1", "v2", "v3", "v4", "v5", "v22", "v19", "v30", "v24")
			RS(F2, "v5", "v1", "v2", "v3", "v4", "v23", "v20", "v31", "v25")
			RS(F2, "v4", "v5", "v1", "v2", "v3", "v24", "v21", "v16", "v26")
			RS(F2, "v3", "v4", "v5", "v1", "v2", "v25", "v22", "v17", "v27")
			RS(F2, "v2", "v3", "v4", "v5", "v1", "v26", "v23", "v18", "v28")
			RS(F2, "v1", "v2", "v3", "v4", "v5", "v27", "v24", "v19", "v29")
			RS(F2, "v5", "v1", "v2", "v3", "v4", "v28", "v25", "v20", "v30")
			RS(F2, "v4", "v5", "v1", "v2", "v3", "v29", "v26", "v21", "v31")
			RS(F2, "v3", "v4", "v5", "v1", "v2", "v30", "v27", "v22", "v16")
			RS(F2, "v2", "v3", "v4", "v5", "v1", "v31", "v28", "v23", "v17")
			"th.vadd.vx	v1, v1, %[h0]\n\tth.vadd.vx	v2, v2, %[h1]\n\tth.vadd.vx	v3, v3, %[h2]\n\t"
			"mv	t0, %[p]\n\t"
			"th.vse.v	v1, (t0)\n\tadd	t0, t0, %[step]\n\tth.vse.v	v2, (t0)\n\tadd	t0, t0, %[step]\n\tth.vse.v	v3, (t0)\n\t"
			".option pop\n"
			:
			: [p] "r"(p), [four] "r"(four), [step] "r"(step), [h0] "r"(h[0]), [h1] "r"(h[1]), [h2] "r"(h[2]),
			  [h3] "r"(h[3]), [h4] "r"(h[4]), [k0] "r"(0x5a827999u), [k1] "r"(0x6ed9eba1u), [k2] "r"(0x8f1bbcdcu),
			  [k3] "r"(0xca62c1d6u)
			: "t0", "memory");
	}
	#undef R
	#undef RS
	#undef SHA4_ROL
	#undef SHA4_F1
	#undef SHA4_F2
	#undef SHA4_F3

	// HMAC-SHA1-80 on four packets, as above: the keyed outer state has consumed 64 bytes, and the last block holds
	// the 20-byte inner digest, padding and the 672-bit length.
	[[gnu::noinline]] static void finish_four(Item *items, const ChainPacket *chain, const SHA_CTX &outer)
	{
		constexpr std::size_t lanes = 4;
		alignas(16) std::uint32_t words[16][lanes] = {};
		for (unsigned lane = 0; lane < lanes; ++lane) {
			for (unsigned j = 0; j < 5; ++j) {
				std::uint32_t value;
				std::memcpy(&value, chain[lane].state + 4 * j, sizeof value);
				words[j][lane] = std::byteswap(value);
			}
			words[5][lane] = 0x80000000u;
			words[15][lane] = (64 + 20) * 8;
		}

		const std::uint32_t h[5] = {outer.h0, outer.h1, outer.h2, outer.h3, outer.h4};
		sha1_four(words, h);
		for (unsigned lane = 0; lane < lanes; ++lane) {
			std::byte *tag = items[lane].data + items[lane].size;
			put32(tag, words[0][lane]);
			put32(tag + 4, words[1][lane]);
			tag[8] = std::byte(words[2][lane] >> 24);
			tag[9] = std::byte(words[2][lane] >> 16);
		}
	}
#endif

	bool software(Item &it)
	{
		// AES-CTR over the payload.
		auto *p = reinterpret_cast<unsigned char *>(it.data + it.header);
		const int payload = static_cast<int>(it.size - it.header);
		int written = 0;
		if (!ctr_ || EVP_EncryptInit_ex(ctr_.get(), nullptr, nullptr, nullptr, it.iv) != 1) return false;
		if (payload > 0 && (EVP_EncryptUpdate(ctr_.get(), p, &written, p, payload) != 1 || written != payload)) return false;
		// HMAC-SHA1 over header, payload and ROC.
		SHA_CTX ctx = inner_;
		SHA1_Update(&ctx, it.data, it.size);
		unsigned char roc[4];
		put32(reinterpret_cast<std::byte *>(roc), it.roc);
		SHA1_Update(&ctx, roc, 4);
		unsigned char digest[20];
		SHA1_Final(digest, &ctx);
		finish(it, digest);
		return true;
	}

	bool use_engine_;
	unsigned char key_[16], salt_[14], inner_state_[20];
	AES_KEY aes_;
	Cipher ctr_{EVP_CIPHER_CTX_new()};
	SHA_CTX inner_, outer_;
	Reader reader_;
};

} // namespace

std::unique_ptr<Protector> Protector::make(std::string_view profile, std::span<const unsigned char> key,
                                           std::span<const unsigned char> salt, bool use_engine)
{
	if (profile == "SRTP_AEAD_AES_128_GCM" && key.size() == 16 && salt.size() == 12)
		return std::make_unique<Gcm>(key.data(), salt.data(), use_engine);
	if (profile == "SRTP_AES128_CM_SHA1_80" && key.size() == 16 && salt.size() == 14)
		return std::make_unique<CtrSha1>(key.data(), salt.data(), use_engine);
	return nullptr;
}

} // namespace nkos::video::srtp_frame
