#include "notify/mail.hpp"

#include <chrono>

namespace nkos::notify::mail {

std::vector<std::string> headers(const gostd::mail::Address &from, const std::vector<std::string> &to, const Rendered &r,
                                 const std::string &message_id)
{
	std::string domain = "nanokvm";
	if (auto at = from.address.rfind('@'); at != std::string::npos) domain = from.address.substr(at + 1);
	std::string list;
	for (std::size_t i = 0; i < to.size(); i++) list += (i ? ", " : "") + to[i];
	auto secs = std::chrono::floor<std::chrono::seconds>(r.time.time_since_epoch()).count();
	return {
		"From: " + from.string(),
		"To: " + list,
		"Subject: " + gostd::mime::q_encode("utf-8", "[" + r.device + "] " + r.title),
		"Date: " + gostd::format_rfc1123z(r.time),
		"Message-ID: <" + (message_id.empty() ? new_id() : message_id) + "." + std::to_string(secs) + "@" + domain + ">",
		// Out-of-office replies are not sent to it (RFC 3834).
		"Auto-Submitted: auto-generated",
	};
}

} // namespace nkos::notify::mail
