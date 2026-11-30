#pragma once

// The e-mail of an event: the addresses a channel may name and the header lines of the message. libcurl builds the
// body (the text as quoted-printable, the picture as a base64 attachment) and speaks SMTP.

#include "notify/model.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::notify::mail {

struct Address {
	std::string name, address;
	// The value of a From line: the address in angle brackets, after the name when there is one.
	std::string header() const;
};

// "user@host", or a name (plain or in double quotes) before "<user@host>". nullopt for anything else: comments,
// groups, quoted local parts and address literals are not read.
std::optional<Address> parse(std::string_view text);

// A header value as it may stand in a header: the text itself when it is printable ASCII, else RFC 2047 words
// (UTF-8 in base64, each at most 75 characters, joined by a space).
std::string encoded(std::string_view text);

// The header lines of an event's message, without the MIME ones. message_id: empty for a random one.
std::vector<std::string> headers(const Address &from, const std::vector<std::string> &to, const Rendered &r,
                                 const std::string &message_id = {});

} // namespace nkos::notify::mail
