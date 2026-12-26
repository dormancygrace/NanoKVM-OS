#include "auth/ldap.hpp"

#include "common/oserr.hpp"

#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <memory>

namespace nkos::auth::ldap {

namespace {

using Clock = std::chrono::steady_clock;

constexpr char ca_bundle[] = "/etc/ssl/certs/ca-certificates.crt";
constexpr std::size_t max_message = 4u << 20;
constexpr std::size_t max_groups = 4096;
constexpr int max_filter_depth = 16;
// For one address of a name that has more of them.
constexpr auto address_wait = std::chrono::seconds(3);

// --- BER -----------------------------------------------------------------------------------------------------------

constexpr unsigned char tag_integer = 0x02, tag_octets = 0x04, tag_enumerated = 0x0a, tag_boolean = 0x01, tag_sequence = 0x30;
constexpr unsigned char op_bind = 0x60, op_bind_answer = 0x61, op_unbind = 0x42, op_search = 0x63, op_entry = 0x64,
                        op_search_done = 0x65, op_extended = 0x77, op_extended_answer = 0x78;

std::string tlv(unsigned char tag, std::string_view content)
{
	std::string out(1, static_cast<char>(tag));
	if (content.size() < 0x80) {
		out += static_cast<char>(content.size());
	} else {
		std::string length;
		for (std::size_t n = content.size(); n; n >>= 8) length.insert(length.begin(), static_cast<char>(n & 0xff));
		out += static_cast<char>(0x80 | length.size());
		out += length;
	}
	return out.append(content);
}

std::string integer(unsigned char tag, std::uint32_t value)
{
	std::string bytes;
	do bytes.insert(bytes.begin(), static_cast<char>(value & 0xff));
	while (value >>= 8);
	if (static_cast<unsigned char>(bytes[0]) & 0x80) bytes.insert(bytes.begin(), '\0');
	return tlv(tag, bytes);
}

// The size of the element at the start of data with its header, once that much of it is there: 0 when more is needed,
// npos when it is not one (an indefinite or absurd length).
std::size_t element_size(std::string_view data, std::size_t &header)
{
	if (data.size() < 2) return 0;
	std::size_t length = static_cast<unsigned char>(data[1]);
	header = 2;
	if (length & 0x80) {
		std::size_t count = length & 0x7f;
		if (count == 0 || count > 4) return std::string_view::npos;
		if (data.size() < 2 + count) return 0;
		length = 0;
		for (std::size_t i = 0; i < count; i++) length = length << 8 | static_cast<unsigned char>(data[2 + i]);
		header += count;
	}
	if (length > max_message) return std::string_view::npos;
	return header + length;
}

struct Element {
	unsigned char tag = 0;
	std::string_view content;
};

// Takes the next element off data.
std::optional<Element> take(std::string_view &data)
{
	std::size_t header = 0, size = element_size(data, header);
	if (size == 0 || size == std::string_view::npos || size > data.size()) return std::nullopt;
	Element e{static_cast<unsigned char>(data[0]), data.substr(header, size - header)};
	data.remove_prefix(size);
	return e;
}

std::optional<std::uint32_t> number(const std::optional<Element> &e, unsigned char tag)
{
	if (!e || e->tag != tag || e->content.empty() || e->content.size() > 5) return std::nullopt;
	std::uint64_t value = 0;
	for (unsigned char c : e->content) value = value << 8 | c;
	return value > UINT32_MAX ? std::nullopt : std::optional(static_cast<std::uint32_t>(value));
}

// --- text ----------------------------------------------------------------------------------------------------------

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

int hex(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	c = lower(c);
	return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

std::string replaced(std::string text, std::string_view what, std::string_view with)
{
	for (std::size_t at = 0; (at = text.find(what, at)) != std::string::npos; at += with.size()) text.replace(at, what.size(), with);
	return text;
}

// A distinguished name for comparing: lower case, without the spaces that may stand around its separators.
std::string comparable(std::string_view dn)
{
	std::string out;
	for (std::size_t i = 0; i < dn.size(); i++) {
		if (dn[i] == '\\' && i + 1 < dn.size()) {
			out += dn[i++];
			out += lower(dn[i]);
			continue;
		}
		if (dn[i] == ' ') {
			std::size_t next = dn.find_first_not_of(' ', i);
			bool separator_next = next == std::string_view::npos || dn[next] == ',' || dn[next] == '=' || dn[next] == '+';
			bool separator_before = out.empty() || out.back() == ',' || out.back() == '=' || out.back() == '+';
			if (separator_next || separator_before) continue;
		}
		out += lower(dn[i]);
	}
	return out;
}

// The value of a name's first part, unescaped: "Admins, KVM" of "CN=Admins\, KVM,OU=Groups".
std::string first_value(std::string_view dn)
{
	std::string out;
	for (std::size_t i = dn.find('=') + 1; i < dn.size() && dn[i] != ',' && dn[i] != '+'; i++) {
		if (dn[i] == '\\' && i + 1 < dn.size()) {
			if (i + 2 < dn.size() && hex(dn[i + 1]) >= 0 && hex(dn[i + 2]) >= 0) {
				out += static_cast<char>(hex(dn[i + 1]) << 4 | hex(dn[i + 2]));
				i += 2;
			} else {
				out += dn[++i];
			}
			continue;
		}
		out += dn[i];
	}
	return out;
}

std::string_view trimmed(std::string_view s)
{
	while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
	while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
	return s;
}

bool equal_text(std::string_view a, std::string_view b)
{
	return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return lower(x) == lower(y); });
}

// --- filters -------------------------------------------------------------------------------------------------------

struct FilterParser {
	std::string_view text;
	std::size_t at = 0;

	bool eat(char c) { return at < text.size() && text[at] == c ? (at++, true) : false; }

	// An assertion value up to the closing parenthesis, split at its stars.
	std::optional<std::vector<std::string>> value()
	{
		std::vector<std::string> parts(1);
		for (; at < text.size() && text[at] != ')'; at++) {
			char c = text[at];
			if (c == '(' || c == '\0') return std::nullopt;
			if (c == '*') {
				parts.emplace_back();
			} else if (c == '\\') {
				if (at + 2 >= text.size() || hex(text[at + 1]) < 0 || hex(text[at + 2]) < 0) return std::nullopt;
				parts.back() += static_cast<char>(hex(text[at + 1]) << 4 | hex(text[at + 2]));
				at += 2;
			} else {
				parts.back() += c;
			}
		}
		return parts;
	}

	std::optional<std::string> filter(int depth)
	{
		if (depth > max_filter_depth || !eat('(') || at >= text.size()) return std::nullopt;
		std::optional<std::string> out;
		char kind = text[at];
		if (kind == '&' || kind == '|') {
			at++;
			std::string list;
			while (at < text.size() && text[at] == '(') {
				auto item = filter(depth + 1);
				if (!item) return std::nullopt;
				list += *item;
			}
			if (list.empty()) return std::nullopt;
			out = tlv(kind == '&' ? 0xa0 : 0xa1, list);
		} else if (kind == '!') {
			at++;
			auto item = filter(depth + 1);
			if (!item) return std::nullopt;
			out = tlv(0xa2, *item);
		} else {
			out = comparison();
		}
		return out && eat(')') ? out : std::nullopt;
	}

	std::optional<std::string> comparison()
	{
		std::size_t begin = at;
		while (at < text.size() && (std::isalnum(static_cast<unsigned char>(text[at])) || text[at] == '-' || text[at] == '.' || text[at] == ';')) at++;
		std::string_view attribute = text.substr(begin, at - begin);
		if (at < text.size() && text[at] == ':') return extensible(attribute);
		if (attribute.empty() || at >= text.size()) return std::nullopt;
		unsigned char tag = 0xa3;
		if (text[at] == '>') tag = 0xa5, at++;
		else if (text[at] == '<') tag = 0xa6, at++;
		else if (text[at] == '~') tag = 0xa8, at++;
		if (!eat('=')) return std::nullopt;
		auto parts = value();
		if (!parts) return std::nullopt;
		if (parts->size() == 1) return tlv(tag, tlv(tag_octets, attribute) + tlv(tag_octets, parts->front()));
		if (tag != 0xa3) return std::nullopt;
		if (parts->size() == 2 && parts->front().empty() && parts->back().empty()) return tlv(0x87, attribute);
		std::string pieces;
		for (std::size_t i = 0; i < parts->size(); i++) {
			const std::string &part = (*parts)[i];
			if (!part.empty()) pieces += tlv(i == 0 ? 0x80 : i + 1 == parts->size() ? 0x82 : 0x81, part);
			else if (i != 0 && i + 1 != parts->size()) return std::nullopt;
		}
		return tlv(0xa4, tlv(tag_octets, attribute) + tlv(tag_sequence, pieces));
	}

	// attribute:dn:rule:=value, of which Active Directory's nested groups need the rule.
	std::optional<std::string> extensible(std::string_view attribute)
	{
		bool dn = false;
		std::string_view rule;
		while (eat(':') && at < text.size() && text[at] != '=') {
			std::size_t begin = at;
			while (at < text.size() && (std::isalnum(static_cast<unsigned char>(text[at])) || text[at] == '-' || text[at] == '.')) at++;
			std::string_view word = text.substr(begin, at - begin);
			if (word.empty() || !rule.empty()) return std::nullopt;
			if (word == "dn" && !dn) dn = true;
			else rule = word;
		}
		if (!eat('=') || (attribute.empty() && rule.empty())) return std::nullopt;
		auto parts = value();
		if (!parts || parts->size() != 1) return std::nullopt;
		std::string content;
		if (!rule.empty()) content += tlv(0x81, rule);
		if (!attribute.empty()) content += tlv(0x82, attribute);
		content += tlv(0x83, parts->front());
		if (dn) content += tlv(0x84, std::string_view("\xff", 1));
		return tlv(0xa9, content);
	}
};

// --- the connection ------------------------------------------------------------------------------------------------

std::string ssl_error_text()
{
	unsigned long e = ERR_get_error();
	ERR_clear_error();
	const char *reason = e ? ERR_reason_error_string(e) : nullptr;
	return reason ? reason : "the connection was closed";
}

struct Result {
	std::uint32_t code = 0;
	std::string text;  // the server's own words
};

std::string describe(const Result &r)
{
	static constexpr std::pair<std::uint32_t, const char *> names[] = {
	    {1, "operations error"}, {2, "protocol error"}, {3, "time limit exceeded"}, {4, "size limit exceeded"},
	    {7, "authentication method not supported"}, {8, "stronger authentication required"}, {10, "referral"},
	    {13, "confidentiality required"}, {19, "constraint violation"}, {32, "no such object"}, {34, "invalid name"},
	    {48, "inappropriate authentication"}, {49, "invalid credentials"}, {50, "insufficient access rights"},
	    {51, "busy"}, {52, "unavailable"}, {53, "unwilling to perform"},
	};
	std::string out = "LDAP error " + std::to_string(r.code);
	for (const auto &[code, name] : names)
		if (code == r.code) out += std::string(", ") + name;
	std::string text;
	for (char c : r.text.substr(0, 300)) text += static_cast<unsigned char>(c) < 0x20 || c == 0x7f ? ' ' : c;
	return text.empty() ? out : out + ": " + text;
}

struct Entry {
	std::string dn;
	std::vector<std::string> values;  // of the one attribute asked for
};

class Connection {
public:
	explicit Connection(Clock::time_point deadline) : deadline_(deadline) {}
	Connection(const Connection &) = delete;
	Connection &operator=(const Connection &) = delete;
	~Connection()
	{
		if (ssl_ || plain_) (void)write(tlv(tag_sequence, integer(tag_integer, ++id_) + tlv(op_unbind, "")));
		if (ssl_) SSL_free(ssl_);
		if (context_) SSL_CTX_free(context_);
		if (fd_ >= 0) ::close(fd_);
	}

	std::string error;

	bool open(const Settings &s)
	{
		if (s.security != "ldaps" && s.security != "starttls" && s.security != "none") return error = "invalid security", false;
		if (!dial(s.server, std::to_string(s.port))) return false;
		// Only this setting sends anything readable: a StartTLS that fails never becomes it.
		if (s.security == "none") return plain_ = true;
		if (s.security == "starttls") {
			// The server's go-ahead must be all it has sent: what follows would be taken for encrypted.
			auto answer = ask_for_tls();
			if (!answer) return false;
			if (answer->code != 0) return error = "the server refused StartTLS: " + describe(*answer), false;
			if (!in_.empty()) return error = "the server sent data before the encryption", false;
		}
		return encrypt(s);
	}

	std::optional<Result> bind(const std::string &dn, const std::string &password)
	{
		return request(tlv(op_bind, integer(tag_integer, 3) + tlv(tag_octets, dn) + tlv(0x80, password)), op_bind_answer);
	}

	// Entries under base that match filter, each with the values of attribute; at most limit.
	std::optional<Result> search(const std::string &base, const std::string &filter, const std::string &attribute,
	                             std::uint32_t limit, std::vector<Entry> &entries)
	{
		auto left = std::chrono::duration_cast<std::chrono::seconds>(deadline_ - Clock::now()).count();
		std::string op = tlv(tag_octets, base) + integer(tag_enumerated, 2) + integer(tag_enumerated, 0) + integer(tag_integer, limit) +
		                 integer(tag_integer, static_cast<std::uint32_t>(std::max<long long>(1, left))) +
		                 tlv(tag_boolean, std::string_view("\0", 1)) + filter +
		                 // "1.1": no attributes (RFC 4511, 4.5.1.8).
		                 tlv(tag_sequence, tlv(tag_octets, attribute.empty() ? "1.1" : attribute));
		return request(tlv(op_search, op), op_search_done, &entries, limit);
	}

private:
	int fd_ = -1;
	SSL_CTX *context_ = nullptr;
	SSL *ssl_ = nullptr;
	bool plain_ = false;  // the administrator chose a connection without encryption
	std::uint32_t id_ = 0;
	std::string in_;
	Clock::time_point deadline_;

	bool wait(int fd, short events) { return wait(fd, events, deadline_); }

	bool wait(int fd, short events, Clock::time_point until)
	{
		auto left = std::chrono::duration_cast<std::chrono::milliseconds>(until - Clock::now()).count();
		if (left > 0) {
			pollfd p{fd, events, 0};
			if (::poll(&p, 1, static_cast<int>(left)) == 1) return true;
		}
		error = "the server does not answer";
		return false;
	}

	bool dial(const std::string &host, const std::string &port)
	{
		addrinfo hints{};
		hints.ai_family = AF_UNSPEC;
		hints.ai_socktype = SOCK_STREAM;
		addrinfo *list = nullptr;
		if (int rc = getaddrinfo(host.c_str(), port.c_str(), &hints, &list); rc != 0)
			return error = "cannot find " + host + ": " + gai_strerror(rc), false;
		std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> release(list, freeaddrinfo);
		for (addrinfo *a = list; a && fd_ < 0; a = a->ai_next) {
			int s = ::socket(a->ai_family, a->ai_socktype | SOCK_CLOEXEC | SOCK_NONBLOCK, a->ai_protocol);
			if (s < 0) {
				error = oserr::errno_text(errno);
				continue;
			}
			int rc = ::connect(s, a->ai_addr, a->ai_addrlen), code = errno;
			if (rc != 0 && code == EINPROGRESS) {
				// A silent address leaves time for the others of the name.
				if (!wait(s, POLLOUT, a->ai_next ? std::min(deadline_, Clock::now() + address_wait) : deadline_)) {
					::close(s);
					continue;
				}
				socklen_t length = sizeof code;
				rc = getsockopt(s, SOL_SOCKET, SO_ERROR, &code, &length) == 0 && code == 0 ? 0 : -1;
			}
			if (rc != 0) {
				error = "cannot connect to " + host + " port " + port + ": " + oserr::errno_text(code);
				::close(s);
				continue;
			}
			fd_ = s;
			error.clear();
		}
		return fd_ >= 0;
	}

	bool trust(const Settings &s)
	{
		if (s.ca.empty()) return SSL_CTX_load_verify_locations(context_, ca_bundle, nullptr) == 1;
		std::unique_ptr<BIO, decltype(&BIO_free)> bio(BIO_new_mem_buf(s.ca.data(), static_cast<int>(s.ca.size())), BIO_free);
		int count = 0;
		while (bio) {
			std::unique_ptr<X509, decltype(&X509_free)> cert(PEM_read_bio_X509(bio.get(), nullptr, nullptr, nullptr), X509_free);
			if (!cert) break;
			if (X509_STORE_add_cert(SSL_CTX_get_cert_store(context_), cert.get()) == 1) count++;
		}
		ERR_clear_error();
		return count > 0;
	}

	bool encrypt(const Settings &s)
	{
		ERR_clear_error();
		context_ = SSL_CTX_new(TLS_client_method());
		if (!context_ || SSL_CTX_set_min_proto_version(context_, TLS1_2_VERSION) != 1) return error = ssl_error_text(), false;
		if (!s.skipVerify && !trust(s)) return error = "the certificates to trust cannot be read", false;
		ssl_ = SSL_new(context_);
		if (!ssl_) return error = ssl_error_text(), false;
		unsigned char ip[16];
		bool address = inet_pton(AF_INET, s.server.c_str(), ip) == 1 || inet_pton(AF_INET6, s.server.c_str(), ip) == 1;
		if (!s.skipVerify) {
			SSL_set_verify(ssl_, SSL_VERIFY_PEER, nullptr);
			X509_VERIFY_PARAM *param = SSL_get0_param(ssl_);
			// A certificate given here may be the server's own instead of its authority's.
			if (!s.ca.empty()) X509_VERIFY_PARAM_set_flags(param, X509_V_FLAG_PARTIAL_CHAIN);
			if ((address ? X509_VERIFY_PARAM_set1_ip_asc(param, s.server.c_str()) : X509_VERIFY_PARAM_set1_host(param, s.server.c_str(), 0)) != 1)
				return error = ssl_error_text(), false;
		}
		if (!address) SSL_set_tlsext_host_name(ssl_, s.server.c_str());
		SSL_set_fd(ssl_, fd_);
		for (;;) {
			int rc = SSL_connect(ssl_);
			if (rc == 1) return true;
			if (again(rc)) continue;
			if (long verify = SSL_get_verify_result(ssl_); verify != X509_V_OK && !s.skipVerify)
				error = std::string("the server's certificate is not trusted: ") + X509_verify_cert_error_string(verify);
			else if (error.empty())
				error = "TLS: " + ssl_error_text();
			return false;
		}
	}

	// Whether the TLS call that returned rc is to be repeated, once the socket is ready for it.
	bool again(int rc)
	{
		int e = SSL_get_error(ssl_, rc);
		if (e == SSL_ERROR_WANT_READ) return wait(fd_, POLLIN);
		if (e == SSL_ERROR_WANT_WRITE) return wait(fd_, POLLOUT);
		return false;
	}

	// The one message a StartTLS connection sends in the clear, always the same 31 bytes.
	std::optional<Result> ask_for_tls()
	{
		if (!send_plain(tlv(tag_sequence, integer(tag_integer, ++id_) + tlv(op_extended, tlv(0x80, "1.3.6.1.4.1.1466.20037"))))) return std::nullopt;
		return answer_to(id_, op_extended_answer);
	}

	bool send_plain(std::string_view data)
	{
		while (!data.empty()) {
			ssize_t n = ::send(fd_, data.data(), data.size(), MSG_NOSIGNAL);
			if (n < 0) {
				if (errno == EINTR) continue;
				if ((errno == EAGAIN || errno == EWOULDBLOCK) && wait(fd_, POLLOUT)) continue;
				if (error.empty()) error = oserr::errno_text(errno);
				return false;
			}
			data.remove_prefix(static_cast<std::size_t>(n));
		}
		return true;
	}

	bool write(std::string_view data)
	{
		if (plain_) return send_plain(data);
		if (!ssl_ || !SSL_is_init_finished(ssl_)) return error = "the connection is not encrypted", false;
		while (!data.empty()) {
			ERR_clear_error();
			int n = SSL_write(ssl_, data.data(), static_cast<int>(data.size()));
			if (n <= 0) {
				if (again(n)) continue;
				if (error.empty()) error = "TLS: " + ssl_error_text();
				return false;
			}
			data.remove_prefix(static_cast<std::size_t>(n));
		}
		return true;
	}

	bool read_more()
	{
		char buffer[8192];
		for (;;) {
			ssize_t n;
			if (ssl_) {
				ERR_clear_error();
				n = SSL_read(ssl_, buffer, sizeof buffer);
				if (n <= 0) {
					if (again(static_cast<int>(n))) continue;
					if (error.empty()) error = "TLS: " + ssl_error_text();
					return false;
				}
			} else {
				n = ::recv(fd_, buffer, sizeof buffer, 0);
				if (n < 0) {
					if (errno == EINTR) continue;
					if ((errno == EAGAIN || errno == EWOULDBLOCK) && wait(fd_, POLLIN)) continue;
					if (error.empty()) error = oserr::errno_text(errno);
					return false;
				}
				if (n == 0) return error = "the server closed the connection", false;
			}
			in_.append(buffer, static_cast<std::size_t>(n));
			return true;
		}
	}

	// Sends an operation and reads its answer.
	std::optional<Result> request(const std::string &op, unsigned char final, std::vector<Entry> *entries = nullptr, std::uint32_t limit = 0)
	{
		error.clear();
		std::uint32_t id = ++id_;
		if (!write(tlv(tag_sequence, integer(tag_integer, id) + op))) return std::nullopt;
		return answer_to(id, final, entries, limit);
	}

	// Reads up to the final answer to message id; the entries of a search on the way.
	std::optional<Result> answer_to(std::uint32_t id, unsigned char final, std::vector<Entry> *entries = nullptr, std::uint32_t limit = 0)
	{
		std::size_t total = 0;
		for (;;) {
			std::size_t header = 0, size;
			while ((size = element_size(in_, header)) == 0 || (size != std::string::npos && size > in_.size()))
				if (!read_more()) return std::nullopt;
			total += size;
			if (size == std::string::npos || total > max_message || in_[0] != tag_sequence) return bad();
			std::string message = in_.substr(header, size - header);
			in_.erase(0, size);
			std::string_view rest = message;
			auto got = number(take(rest), tag_integer);
			auto answer = take(rest);
			if (!got || !answer) return bad();
			// Message 0: the server's notice that it is about to disconnect.
			if (*got == 0) return error = "the server ended the connection", std::nullopt;
			if (*got != id) continue;
			std::string_view body = answer->content;
			if (answer->tag == final) {
				auto code = number(take(body), tag_enumerated);
				auto matched = take(body), text = take(body);
				if (!code || !matched || !text) return bad();
				return Result{*code, std::string(text->content)};
			}
			if (answer->tag != op_entry || !entries) continue;  // a referral to another server is not followed
			auto dn = take(body), attributes = take(body);
			if (!dn || dn->tag != tag_octets || !attributes) return bad();
			if (entries->size() >= limit) return Result{4, ""};
			Entry entry{std::string(dn->content), {}};
			while (!attributes->content.empty()) {
				auto attribute = take(attributes->content);
				if (!attribute) return bad();
				auto name = take(attribute->content), values = take(attribute->content);
				if (!name || !values) return bad();
				while (!values->content.empty()) {
					auto value = take(values->content);
					if (!value) return bad();
					if (entry.values.size() < max_groups) entry.values.emplace_back(value->content);
				}
			}
			entries->push_back(std::move(entry));
		}
	}

	std::nullopt_t bad()
	{
		error = "the answer is not LDAP";
		return std::nullopt;
	}
};

} // namespace

std::optional<std::string> encode_filter(std::string_view text)
{
	FilterParser parser{trimmed(text)};
	auto out = parser.filter(0);
	return out && parser.at == parser.text.size() ? out : std::nullopt;
}

std::string escape_filter(std::string_view value)
{
	static constexpr char digits[] = "0123456789abcdef";
	std::string out;
	for (unsigned char c : value) {
		if (c == '*' || c == '(' || c == ')' || c == '\\' || c == 0) {
			out += '\\';
			out += digits[c >> 4];
			out += digits[c & 15];
		} else {
			out += static_cast<char>(c);
		}
	}
	return out;
}

bool same_group(std::string_view group, std::string_view wanted)
{
	wanted = trimmed(wanted);
	if (wanted.empty()) return false;
	if (equal_text(trimmed(group), wanted)) return true;
	if (group.find('=') == std::string_view::npos) return false;
	if (wanted.find('=') != std::string_view::npos) return comparable(group) == comparable(wanted);
	return equal_text(trimmed(first_value(group)), wanted);
}

Answer check(const Settings &s, const std::string &username, const std::string &password, std::chrono::milliseconds timeout)
{
	Answer answer;
	auto failed = [&](std::string why) {
		answer.kind = Answer::Kind::failed;
		answer.detail = std::move(why);
		return answer;
	};
	auto wrong = [&](std::string why) {
		answer.kind = Answer::Kind::wrong;
		answer.detail = std::move(why);
		return answer;
	};
	// A bind with a name and no password succeeds as an anonymous one (RFC 4513, 5.1.2).
	if (password.empty()) return wrong("no password");
	auto user_filter = encode_filter(replaced(s.userFilter, "{username}", username));
	if (!user_filter) return failed("the filter for the person is not valid");
	// The codes with which a server refuses the password, a locked or an expired account.
	auto refuses = [](std::uint32_t code) { return code == 49 || code == 19 || code == 50 || code == 53; };

	Connection connection(Clock::now() + timeout);
	if (!connection.open(s)) return failed(connection.error);
	const bool own = s.bindDn.find("{username}") != std::string::npos;
	if (own || !s.bindDn.empty()) {
		if (!own && s.bindPassword.empty()) return failed("the lookup account has no password");
		auto bound = connection.bind(replaced(s.bindDn, "{username}", username), own ? password : s.bindPassword);
		if (!bound) return failed(connection.error);
		if (own && refuses(bound->code)) return wrong(describe(*bound));
		if (bound->code != 0) return failed((own ? "sign-in: " : "sign-in of the lookup account: ") + describe(*bound));
	}
	std::vector<Entry> people;
	auto found = connection.search(s.baseDn, *user_filter, s.groupAttribute, 2, people);
	if (!found) return failed(connection.error);
	if (people.size() > 1 || found->code == 4) return failed("the filter finds more than one person");
	if (found->code != 0) return failed("search for the person: " + describe(*found));
	if (people.empty()) return own ? failed("the person signed in, but the filter does not find them") : wrong("no such person in the directory");
	answer.dn = people[0].dn;
	answer.groups = std::move(people[0].values);
	if (!s.groupFilter.empty()) {
		auto filter = encode_filter(replaced(replaced(s.groupFilter, "{username}", username), "{dn}", escape_filter(answer.dn)));
		if (!filter) return failed("the filter for groups is not valid");
		std::vector<Entry> groups;
		auto listed = connection.search(s.groupBase.empty() ? s.baseDn : s.groupBase, *filter, "", 1000, groups);
		if (!listed) return failed(connection.error);
		if (listed->code != 0) return failed("search for groups: " + describe(*listed));
		for (auto &group : groups) answer.groups.push_back(std::move(group.dn));
	}
	if (answer.dn.empty()) return failed("the person's entry has no name");
	answer.kind = Answer::Kind::ok;
	// Also after a sign-in with the own name: the directory may take that name for somebody else than the filter does.
	// Not when it was this very entry: a password with a one-time code in it is taken once.
	if (own && comparable(replaced(s.bindDn, "{username}", username)) == comparable(answer.dn)) return answer;
	auto bound = connection.bind(answer.dn, password);
	if (!bound) return failed(connection.error);
	if (refuses(bound->code)) return wrong(describe(*bound));
	if (bound->code != 0) return failed("sign-in: " + describe(*bound));
	return answer;
}

} // namespace nkos::auth::ldap
