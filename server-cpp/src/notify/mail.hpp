#pragma once

// The header lines of an event's e-mail. libcurl builds the body (the text as quoted-printable, the picture as a
// base64 attachment) and speaks SMTP; the addresses are read by gostd::mail, as before.

#include "notify/gostd.hpp"
#include "notify/model.hpp"

#include <string>
#include <vector>

namespace nkos::notify::mail {

// From, To, Subject, Date, Message-ID and Auto-Submitted, without the MIME ones. message_id: empty for a random one.
std::vector<std::string> headers(const gostd::mail::Address &from, const std::vector<std::string> &to, const Rendered &r,
                                 const std::string &message_id = {});

} // namespace nkos::notify::mail
