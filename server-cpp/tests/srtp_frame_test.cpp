// Outbound SRTP in software: the packets of libsrtp's own tests, and a longer run whose bytes libsrtp 2.8.0 gave.
#include "check.hpp"
#include "video/srtp_frame.hpp"

#include <openssl/evp.h>

#include <cstring>
#include <string>
#include <vector>

using namespace nkos::video;
using Bytes = std::vector<unsigned char>;

namespace {

Bytes bytes(std::string_view hex)
{
	Bytes out;
	for (std::size_t i = 0; i + 1 < hex.size(); i += 2) out.push_back(std::stoi(std::string(hex.substr(i, 2)), nullptr, 16));
	return out;
}

std::string hex(const Bytes &in)
{
	std::string out;
	for (unsigned char b : in) {
		char text[3];
		std::snprintf(text, sizeof text, "%02x", b);
		out += text;
	}
	return out;
}

// Protects the packets together.
std::vector<Bytes> protect(srtp_frame::Protector &p, std::vector<Bytes> packets)
{
	std::vector<std::byte *> data;
	std::vector<std::size_t> sizes;
	for (auto &b : packets) {
		sizes.push_back(b.size());
		b.resize(b.size() + srtp_frame::room);
		data.push_back(reinterpret_cast<std::byte *>(b.data()));
	}
	CHECK(p.protect(data.data(), sizes.data(), packets.size()));
	for (std::size_t i = 0; i < packets.size(); i++) packets[i].resize(sizes[i]);
	return packets;
}

Bytes packet(std::uint16_t seq, unsigned contributors, unsigned extension_words, std::size_t payload)
{
	Bytes p = {static_cast<unsigned char>(0x80 | (extension_words ? 0x10 : 0) | contributors), 96, static_cast<unsigned char>(seq >> 8),
	           static_cast<unsigned char>(seq), 1, 2, 3, 4, 0xca, 0xfe, 0xba, 0xbe};
	for (unsigned i = 0; i < 4 * contributors; i++) p.push_back(static_cast<unsigned char>(i));
	if (extension_words) {
		p.insert(p.end(), {0xbe, 0xde, 0, static_cast<unsigned char>(extension_words)});
		for (unsigned i = 0; i < 4 * extension_words; i++) p.push_back(static_cast<unsigned char>(0x40 + i));
	}
	for (std::size_t i = 0; i < payload; i++) p.push_back(static_cast<unsigned char>(i * 7 + seq));
	return p;
}

// Payloads of every length around a block and of a video packet, headers with and without contributors and an
// extension, the sequence number wrapping, and packets sent again from before the wrap.
std::vector<Bytes> run()
{
	std::vector<Bytes> out;
	for (unsigned i = 0; i < 80; i++)
		out.push_back(packet(static_cast<std::uint16_t>(65500 + i), i % 5 == 1 ? i % 3 : 0, i % 7 == 2 ? 1 + i % 3 : 0,
		                     i % 2 ? 1204 - i % 16 : i));
	for (unsigned i = 30; i < 40; i++) out.push_back(packet(static_cast<std::uint16_t>(65500 + i), 0, 0, 100 + i));
	return out;
}

std::string digest(const std::vector<Bytes> &packets)
{
	Bytes all, out(32);
	for (auto &p : packets) all.insert(all.end(), p.begin(), p.end());
	EVP_Digest(all.data(), all.size(), out.data(), nullptr, EVP_sha256(), nullptr);
	return hex(out);
}

void profile(const char *name, const char *key, const char *salt, const char *want, const char *want_run)
{
	auto k = bytes(key), s = bytes(salt);
	auto one = srtp_frame::Protector::make(name, k, s, true), many = srtp_frame::Protector::make(name, k, s, false);
	CHECK(one && many);
	if (!one || !many) return;
	auto got = protect(*one, {bytes("800f1234decafbadcafebabeabababababababababababababababab")});
	CHECK(hex(got[0]) == want, hex(got[0]));
	got = protect(*many, run());
	CHECK(digest(got) == want_run, digest(got));
	// Packet by packet it is the same.
	std::vector<Bytes> single;
	auto again = srtp_frame::Protector::make(name, k, s, true);
	for (auto &p : run()) single.push_back(protect(*again, {p})[0]);
	CHECK(single == got);
}

} // namespace

int main()
{
	profile("SRTP_AES128_CM_SHA1_80", "e1f97a0d3e018be0d64fa32c06de4139", "0ec675ad498afeebb6960b3aabe6",
	        "800f1234decafbadcafebabe4e55dc4ce79978d88ca4d215949d2402b78d6acc99ea179b8dbb",
	        "7782de5b1e96d06d3307404e58129e06205f7ac0405d9840dc5cfa3b3780e720");
	profile("SRTP_AEAD_AES_128_GCM", "000102030405060708090a0b0c0d0e0f", "a0a1a2a3a4a5a6a7a8a9aaab",
	        "800f1234decafbadcafebabec5002ede04cfdd2eb91159e0880aa06ed2976826f796b201df3131a127e8a392",
	        "7503587c5e8217bfa14739955d5abbbed9d77abab78dffca07f49de27619f726");
	Bytes key(32), salt(12);
	CHECK(!srtp_frame::Protector::make("SRTP_AEAD_AES_256_GCM", key, salt, true));
	CHECK(!srtp_frame::Protector::make("SRTP_AEAD_AES_128_GCM", key, salt, true));
	return finish("srtp_frame");
}
