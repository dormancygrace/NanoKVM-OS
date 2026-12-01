#pragma once

#include "common/oserr.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::system::tls {

struct Instant {
	std::int64_t sec = 0;
	std::int64_t nsec = 0;
};
Instant now();

struct Certificate {
	std::string der;  // the leaf bytes used to compare ACME renewals
	std::string subject, issuer, subject_cn;
	std::int64_t not_before = 0, not_after = 0;
	std::string key_type;
	std::vector<std::string> dns_names, ip_addresses;
	bool self_signed = false;
};

struct Pair {
	Certificate leaf;
	std::size_t chain_length = 0;  // including the leaf
	std::string fingerprint;
};

struct Parsed {
	Pair pair;
	std::string cert_out, key_out;  // certificate chain and unencrypted PKCS#8 key
};

std::expected<Parsed, std::string> parse_certificate_pair(std::string_view cert_pem, std::string_view key_pem);
std::expected<Parsed, std::string> load_certificate_pair(const std::string &crt, const std::string &key);
std::string describe(const Pair &pair, Instant at);

// Publish the key first so an interrupted first boot can be retried.
std::string generate_certificate_files(const std::string &crt, const std::string &key, Instant at);

std::optional<std::string> read_file(const std::string &path, std::string &error);
using oserr::errno_text;
using oserr::path_error;
std::string format_date(std::int64_t unix);

} // namespace nkos::system::tls
