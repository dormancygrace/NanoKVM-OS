#pragma once

// Outbound SRTP on the crypto engine: the RTP packets of a video frame go to it in few requests instead of one each.
// - AEAD_AES_128_GCM (HWCRYPTO_GCM_BATCH): 16 packets a request, the whole packet on the engine.
// - AES128_CM_HMAC_SHA1_80 (HWCRYPTO_CTR_SHA1): 64 packets a request, AES-CTR of each payload and SHA-1 of the inner
//   HMAC hash; the CPU does the payload's last partial block and the HMAC's outer block.
// The chip says which of them a browser gets first and from which size the engine pays (soc::chip.crypto). A packet the
// engine cannot take, or every packet when the engine is missing or failed, is protected in software. The rollover
// counters are kept per SSRC here (the protector owns the connection's outbound RTP, retransmissions included).

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace nkos::video::srtp_frame {

// The bytes a protector may write after a packet.
inline constexpr std::size_t room = 128;

class Protector {
public:
	// With the master key and salt of a profile, named as OpenSSL does; none for a profile it does not know. Without
	// engine it protects in software only.
	static std::unique_ptr<Protector> make(std::string_view profile, std::span<const unsigned char> key,
	                                       std::span<const unsigned char> salt, bool engine);
	virtual ~Protector() = default;
	// Packets with room after each; sizes become the protected sizes. False on a malformed packet.
	virtual bool protect(std::byte **packets, std::size_t *sizes, std::size_t count) = 0;
};

} // namespace nkos::video::srtp_frame
