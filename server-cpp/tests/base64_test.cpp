// base64: the encoding against OpenSSL's for every length around the block boundaries, the round trip, and what the
// decoder takes and refuses (Go's base64.StdEncoding: line ends skipped, strict padding).
#include "check.hpp"
#include "common/base64.hpp"

#include <openssl/evp.h>

#include <random>
#include <string>

using namespace nkos;

int main()
{
	std::mt19937 gen(20261201);
	for (std::size_t n : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 47u, 48u, 49u, 255u, 256u, 257u, 4096u, 70001u}) {
		std::string data(n, '\0');
		for (auto &c : data) c = static_cast<char>(gen());
		std::string want(4 * ((n + 2) / 3) + 1, '\0');
		want.resize(static_cast<std::size_t>(EVP_EncodeBlock(reinterpret_cast<unsigned char *>(want.data()),
		                                                     reinterpret_cast<const unsigned char *>(data.data()), static_cast<int>(n))));
		std::string text = base64::encode(data);
		CHECK(text == want && text.size() == base64::encoded_size(n), std::to_string(n));
		auto back = base64::decode(text);
		CHECK(back && *back == data, std::to_string(n));
		// Appended to a string that is being built, at every position against a word boundary (the encoder stores
		// whole aligned words wherever it starts), and read back with line ends in it.
		for (std::size_t lead = 0; lead < 9; lead++) {
			std::string built(lead, '#');
			base64::append(built, data);
			CHECK(built == std::string(lead, '#') + want, std::to_string(n) + " at " + std::to_string(lead));
		}
		std::string lines;
		for (std::size_t i = 0; i < text.size(); i++) lines += text[i], lines += i % 7 == 6 ? "\r\n" : "";
		back = base64::decode(lines + "\n");
		CHECK(back && *back == data, std::to_string(n));
	}

	struct Case {
		const char *text;
		const char *plain;  // nullptr: refused
	};
	const Case cases[] = {
	    {"", ""},           {"QQ==", "A"},       {"QUI=", "AB"},       {"QUJD", "ABC"},      {"QUJDRA==", "ABCD"},
	    {"QUJD\nRA==", "ABCD"}, {"\r\nQQ==\r\n", "A"}, {"QQ=\n=", "A"},
	    // not whole groups, padding out of place, data after the padding, characters outside the alphabet
	    {"Q", nullptr},     {"QQ", nullptr},     {"QQ=", nullptr},     {"QUJ", nullptr},     {"Q===", nullptr},
	    {"=QQ=", nullptr},  {"QQ=Q", nullptr},   {"QQ==QUJD", nullptr}, {"QUI=QUJD", nullptr}, {"QUJD=", nullptr},
	    {"QUJD====", nullptr}, {"QQ== ", nullptr}, {"Q Q=", nullptr},   {"QUJ-", nullptr},    {"QUJ_", nullptr},
	    {"QUJD\xff", nullptr},
	};
	for (const auto &c : cases) {
		auto got = base64::decode(c.text);
		CHECK(got.has_value() == (c.plain != nullptr) && (!got || *got == c.plain), c.text);
	}
	return finish("base64");
}
