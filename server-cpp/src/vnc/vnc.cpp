#include "vnc/vnc.hpp"

#include "api/response.hpp"
#include "auth/brute_force.hpp"
#include "auth/session.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"
#include "input/keyboard_routes.hpp"
#include "notify/notify.hpp"
#include "system/tls.hpp"
#include "vnc/link.hpp"
#include "vnc/rfb.hpp"
#include "vnc/viewer.hpp"

#include <glaze/glaze.hpp>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cstring>
#include <deque>
#include <format>
#include <fstream>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace nkos::vnc {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

const std::string settings_file = "/etc/nkos/vnc.json";
constexpr int default_port = 5900;
constexpr const char *username = "vnc";  // what a viewer signs in with; also in the login limit and the notifications
constexpr std::size_t password_size = 16;
constexpr std::size_t max_connections = 16;
// Of these, from one address and not signed in.
constexpr std::ptrdiff_t max_unsigned_per_address = 4;
// From the connection to the right password: the viewer asks the person for it in between.
constexpr auto login_timeout = 120s;
// A connection that takes nothing for this long is closed.
constexpr auto write_timeout = 20s;
// The last words of a refused connection.
constexpr auto closing_timeout = 2s;
// Less than this still in the connection: the next picture may follow. Also what the kernel keeps unsent, so that
// a slow connection shows here and not as seconds of delay in the socket.
constexpr std::size_t backlog_bytes = 64 << 10;
constexpr std::size_t max_input_bytes = 64 << 10;
// One connection's share of a turn.
constexpr std::size_t max_turn_bytes = 256 << 10;
// A client that never reads would let the answers to its messages grow; the tiles of a picture are far fewer.
constexpr std::size_t max_queued_chunks = 4096;
constexpr std::size_t tls_record = 16 << 10;

constexpr std::uint8_t security_vencrypt = 19;
constexpr std::uint32_t vencrypt_x509_plain = 262;
constexpr std::uint32_t fence_request = 1u << 31, fence_flags = 7;

// ---------------------------------------------------------------------------------------------------------------
// Settings

struct Settings {
	bool enabled = false;
	int port = default_port;
	std::string password;
	std::string layout = "en";
};

bool valid_password(const std::string &p)
{
	return p.size() == password_size && std::ranges::all_of(p, [](unsigned char c) { return std::isalnum(c) != 0; });
}

Settings load_settings()
{
	Settings s;
	std::ifstream in(settings_file);
	if (!in) return s;
	std::stringstream text;
	text << in.rdbuf();
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(s, text.str())) {
		log::error("vnc: {} is not valid; the server stays off", settings_file);
		return Settings{};
	}
	if (s.port < 1 || s.port > 65535) s.port = default_port;
	if (!input::layout_known(s.layout)) s.layout = "en";
	return s;
}

bool save_settings(const Settings &s)
{
	std::string json;
	(void)glz::write_json(s, json);
	return config::atomic_write(settings_file, json, 0600);
}

// Letters and digits that cannot be taken for each other: about 93 bits.
std::string new_password()
{
	static constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
	constexpr unsigned n = sizeof alphabet - 1;
	std::string out;
	while (out.size() < password_size) {
		unsigned char b[32];
		if (RAND_bytes(b, sizeof b) != 1) return {};
		for (unsigned char c : b)
			if (c < 256 / n * n && out.size() < password_size) out += alphabet[c % n];
	}
	return out;
}

std::string address_of(const sockaddr_storage &a)
{
	char buf[INET6_ADDRSTRLEN] = {};
	if (a.ss_family == AF_INET) {
		inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in &>(a).sin_addr, buf, sizeof buf);
	} else if (a.ss_family == AF_INET6) {
		auto &in6 = reinterpret_cast<const sockaddr_in6 &>(a).sin6_addr;
		if (IN6_IS_ADDR_V4MAPPED(&in6)) inet_ntop(AF_INET, &in6.s6_addr[12], buf, sizeof buf);
		else inet_ntop(AF_INET6, &in6, buf, sizeof buf);
	}
	return buf;
}

// ---------------------------------------------------------------------------------------------------------------
// TLS

struct ContextFree {
	void operator()(SSL_CTX *c) const { SSL_CTX_free(c); }
};
using Context = std::unique_ptr<SSL_CTX, ContextFree>;

// The certificate the web interface shows; with HTTPS off, the device's generated one.
std::shared_ptr<const system::tls::Parsed> certificate(std::string &error)
{
	if (auto pair = system::tls::server_certificate().current().pair) return pair;
	const system::tls::Paths paths;
	error = system::tls::ensure_server_certificate(paths.default_crt, paths.default_key, paths, system::tls::now());
	if (!error.empty()) return nullptr;
	auto pair = system::tls::load_certificate_pair(paths.default_crt, paths.default_key);
	if (pair) return std::make_shared<const system::tls::Parsed>(std::move(*pair));
	error = pair.error();
	return nullptr;
}

Context make_context(const system::tls::Parsed &pair)
{
	Context context(SSL_CTX_new(TLS_server_method()));
	std::unique_ptr<BIO, decltype(&BIO_free)> certs(BIO_new_mem_buf(pair.cert_out.data(), static_cast<int>(pair.cert_out.size())), BIO_free);
	std::unique_ptr<BIO, decltype(&BIO_free)> secret(BIO_new_mem_buf(pair.key_out.data(), static_cast<int>(pair.key_out.size())), BIO_free);
	if (!context || !certs || !secret) return nullptr;
	SSL_CTX_set_min_proto_version(context.get(), TLS1_2_VERSION);
	SSL_CTX_set_mode(context.get(), SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER | SSL_MODE_RELEASE_BUFFERS);
	SSL_CTX_set_options(context.get(), SSL_OP_NO_RENEGOTIATION | SSL_OP_IGNORE_UNEXPECTED_EOF);
	std::unique_ptr<X509, decltype(&X509_free)> leaf(PEM_read_bio_X509(certs.get(), nullptr, nullptr, nullptr), X509_free);
	std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(PEM_read_bio_PrivateKey(secret.get(), nullptr, nullptr, nullptr), EVP_PKEY_free);
	bool ok = leaf && key && SSL_CTX_use_certificate(context.get(), leaf.get()) == 1 &&
	          SSL_CTX_use_PrivateKey(context.get(), key.get()) == 1;
	while (ok) {
		X509 *next = PEM_read_bio_X509(certs.get(), nullptr, nullptr, nullptr);
		if (!next) break;
		if (SSL_CTX_add0_chain_cert(context.get(), next) == 1) continue;
		X509_free(next);
		ok = false;
	}
	ERR_clear_error();  // the end of the PEM text
	return ok ? std::move(context) : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// The VNC thread

// Why the last program that could not be served left, for the settings page.
struct Problem {
	std::string code;  // "encryption": it left at the choice of the sign-in; "encoding": it takes no picture we have;
	                   // "resize": the picture changed its size and it cannot follow
	std::string address;
};

class Server;

enum class State {
	version,           // the client's protocol version
	security,          // its choice of the security type
	vencrypt_version,
	vencrypt_subtype,
	tls,               // the handshake
	login,             // the name and the password, through TLS
	checking,          // the loop thread decides on the login
	client_init,
	normal,
	closing,           // what is queued goes out, then the connection closes
};

struct Connection {
	std::uint64_t id = 0;
	int fd = -1;
	SSL *ssl = nullptr;
	std::string address;
	State state = State::version;
	int minor = 8;  // the protocol version 3.minor
	Clock::time_point deadline{};
	bool dead = false;

	std::string in;
	std::size_t skip = 0;  // bytes of a message that is not used
	struct Chunk {
		std::shared_ptr<const void> keep;
		const char *data = nullptr;
		std::size_t size = 0;
	};
	std::deque<Chunk> out;
	std::size_t out_bytes = 0;
	Clock::time_point progress{};
	bool shut = false;

	std::shared_ptr<Link> link;
	bool viewer = false;  // the loop thread has a viewer for it
	rfb::Encodings encodings;
	bool encodings_known = false;
	bool served = false;  // it got a picture
	bool requested = false, continuous = false;
	bool keys_announced = false, buttons_announced = false, fence_announced = false, continuous_announced = false;
	int leds = -1;
	std::uint16_t width = 0, height = 0;  // the picture's, as the client knows it
	std::vector<viewer::Input> input;
	bool posted = false;  // the loop thread has something to do for it

	~Connection()
	{
		if (ssl) SSL_free(ssl);
		if (fd >= 0) ::close(fd);
	}
	void send(std::string text)
	{
		if (text.empty()) return;
		auto keep = std::make_shared<const std::string>(std::move(text));
		send(keep, keep->data(), keep->size());
	}
	void send(std::shared_ptr<const void> keep, const char *data, std::size_t size)
	{
		if (size == 0) return;
		if (out.empty()) progress = Clock::now();
		out.push_back({std::move(keep), data, size});
		out_bytes += size;
	}
};

class Server : public std::enable_shared_from_this<Server> {
public:
	// Loop thread: an error message when it cannot listen.
	std::string start(const Settings &s)
	{
		settings_ = s;
		if (wake_->fd() < 0) return std::format("eventfd: {}", std::strerror(errno));
		if (auto error = listen(); !error.empty()) return error;
		log::info("vnc: listening on port {}", s.port);
		thread_ = std::thread([this] { run(); });
		return {};
	}
	// Loop thread; the thread never waits for the loop.
	void stop()
	{
		if (!thread_.joinable()) return;
		command([this] { stopping_ = true; });
		thread_.join();
		log::info("vnc: stopped");
	}
	Problem problem() const
	{
		std::lock_guard lock(mutex_);
		return problem_;
	}

private:
	std::string listen();
	void run();
	void accept();
	void read(Connection &c);
	void write(Connection &c);
	void flush(Connection &c);
	void parse(Connection &c);
	bool step(Connection &c);
	bool normal_message(Connection &c);
	void handshake(Connection &c);
	void login(Connection &c, const rfb::Login &typed);
	void login_decided(Connection &c, bool ok, const std::string &reason);
	void refuse(Connection &c, const std::string &reason);
	void close_after(Connection &c);
	void fail(Connection &c, const std::string &why);
	void encodings_changed(Connection &c);
	void update(Connection &c);
	void end(Connection &c);
	void note(const char *code, const Connection &c)
	{
		std::lock_guard lock(mutex_);
		problem_ = {code, c.address};
	}
	void command(std::function<void()> fn)
	{
		{
			std::lock_guard lock(mutex_);
			commands_.push_back(std::move(fn));
		}
		wake_->signal();
	}
	SSL_CTX *context();

	Settings settings_;
	std::thread thread_;
	std::shared_ptr<Wake> wake_ = std::make_shared<Wake>();
	int listener_ = -1;
	bool stopping_ = false;
	std::map<std::uint64_t, std::unique_ptr<Connection>> connections_;
	Context context_;
	std::string context_certificate_;  // its fingerprint

	mutable std::mutex mutex_;
	std::deque<std::function<void()>> commands_;
	Problem problem_;
};

// Connection numbers, unique over restarts of the server: the viewers of an old one may still be going.
std::uint64_t next_id = 0;

std::string Server::listen()
{
	// One socket for both address families; a kernel without IPv6 gets IPv4 alone.
	int saved = 0;
	for (int family : {AF_INET6, AF_INET}) {
		int fd = ::socket(family, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
		if (fd < 0) {
			saved = errno;
			continue;
		}
		int one = 1, zero = 0;
		setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
		sockaddr_storage a{};
		socklen_t size;
		if (family == AF_INET6) {
			setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &zero, sizeof zero);
			auto &in6 = reinterpret_cast<sockaddr_in6 &>(a);
			in6.sin6_family = AF_INET6;
			in6.sin6_port = htons(static_cast<std::uint16_t>(settings_.port));
			size = sizeof in6;
		} else {
			auto &in4 = reinterpret_cast<sockaddr_in &>(a);
			in4.sin_family = AF_INET;
			in4.sin_port = htons(static_cast<std::uint16_t>(settings_.port));
			size = sizeof in4;
		}
		if (::bind(fd, reinterpret_cast<sockaddr *>(&a), size) == 0 && ::listen(fd, 8) == 0) {
			listener_ = fd;
			return {};
		}
		saved = errno;
		::close(fd);
		if (saved == EADDRINUSE) break;
	}
	return std::format("port {} cannot be used: {}", settings_.port, std::strerror(saved));
}

void Server::run()
{
	std::vector<pollfd> fds;
	std::vector<Connection *> polled;
	while (!stopping_) {
		fds.assign({{wake_->fd(), POLLIN, 0}, {listener_, static_cast<short>(connections_.size() < max_connections ? POLLIN : 0), 0}});
		polled.clear();
		for (auto &[id, c] : connections_) {
			// What came before is handled first, or it would pile up on the loop thread.
			short events = c->link->busy ? 0 : POLLIN;
			if (!c->out.empty() || c->state == State::tls) events |= POLLOUT;
			// A handshake waits for the client only, once its own part is out.
			if (c->state == State::tls && c->ssl && !SSL_want_write(c->ssl)) events = POLLIN;
			fds.push_back({c->fd, events, 0});
			polled.push_back(c.get());
		}
		int n = ::poll(fds.data(), fds.size(), connections_.empty() ? -1 : 1000);
		if (n < 0 && errno != EINTR) {
			log::error("vnc: poll: {}", std::strerror(errno));
			break;
		}
		if (n > 0 && fds[0].revents) wake_->clear();
		std::deque<std::function<void()>> todo;
		{
			std::lock_guard lock(mutex_);
			todo.swap(commands_);
		}
		for (auto &fn : todo) fn();
		if (n > 0 && fds[1].revents) accept();
		auto now = Clock::now();
		for (std::size_t i = 0; i < polled.size(); i++) {
			Connection &c = *polled[i];
			short got = n > 0 ? fds[i + 2].revents : 0;
			if (!c.dead && got & (POLLIN | POLLHUP | POLLERR)) read(c);
			if (!c.dead && !c.input.empty()) {
				loop::post([id = c.id, events = std::exchange(c.input, {})] { viewer::input(id, events); });
				c.posted = true;
			}
			if (std::exchange(c.posted, false)) {
				c.link->busy = true;
				loop::post([link = c.link] {
					link->busy = false;
					link->wake->signal();
				});
			}
			if (!c.dead) update(c);
			if (!c.dead) write(c);
			if (!c.dead && c.state != State::normal && now > c.deadline)
				fail(c, c.state == State::closing ? "" : "no sign-in in time");
			if (!c.dead && !c.out.empty() && now - c.progress > write_timeout) fail(c, "it takes no data");
		}
		std::erase_if(connections_, [this](auto &entry) {
			if (!entry.second->dead) return false;
			end(*entry.second);
			return true;
		});
	}
	for (auto &[id, c] : connections_) end(*c);
	connections_.clear();
	::close(std::exchange(listener_, -1));
}

void Server::accept()
{
	sockaddr_storage a{};
	socklen_t size = sizeof a;
	int fd = ::accept4(listener_, reinterpret_cast<sockaddr *>(&a), &size, SOCK_CLOEXEC | SOCK_NONBLOCK);
	if (fd < 0) return;
	const std::string address = address_of(a);
	const auto key = auth::login_key(address);
	if (std::ranges::count_if(connections_, [&](const auto &entry) {
		    const Connection &c = *entry.second;
		    return !c.viewer && auth::login_key(c.address) == key;
	    }) >= max_unsigned_per_address) {
		log::debug("vnc: refused a connection from {}: {} are not signed in", address, max_unsigned_per_address);
		::close(fd);
		return;
	}
	auto c = std::make_unique<Connection>();
	c->id = ++next_id;
	c->fd = fd;
	c->address = address;
	c->link = std::make_shared<Link>(wake_);
	c->deadline = Clock::now() + login_timeout;
	int one = 1, idle = 15, interval = 5, probes = 3, lowat = static_cast<int>(backlog_bytes);
	setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
	setsockopt(fd, IPPROTO_TCP, TCP_NOTSENT_LOWAT, &lowat, sizeof lowat);
	setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof one);
	setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof idle);
	setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof interval);
	setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &probes, sizeof probes);
	c->send("RFB 003.008\n");
	connections_[c->id] = std::move(c);
}

void Server::fail(Connection &c, const std::string &why)
{
	if (c.dead) return;
	c.dead = true;
	if (!why.empty()) log::info("vnc: {}: {}", c.address, why);
}

void Server::end(Connection &c)
{
	if (std::exchange(c.viewer, false)) loop::post([id = c.id] { viewer::close(id); });
}

// ---------------------------------------------------------------------------------------------------------------
// Bytes

void Server::read(Connection &c)
{
	if (c.state == State::tls) return handshake(c);
	char buffer[16 << 10];  // a whole TLS record: what is left is in the socket, where poll() sees it
	for (std::size_t taken = 0; taken < max_turn_bytes;) {
		if (c.in.size() >= max_input_bytes) break;  // the rest on the next turn
		ssize_t n;
		if (c.ssl) {
			ERR_clear_error();
			n = SSL_read(c.ssl, buffer, sizeof buffer);
			if (n <= 0) {
				int e = SSL_get_error(c.ssl, static_cast<int>(n));
				if (e == SSL_ERROR_WANT_READ || e == SSL_ERROR_WANT_WRITE) break;
				c.dead = true;
			}
		} else {
			n = ::recv(c.fd, buffer, sizeof buffer, 0);
			if (n < 0 && (errno == EAGAIN || errno == EINTR)) break;
			if (n <= 0) c.dead = true;
		}
		if (c.dead) {
			if (c.state == State::security) note("encryption", c);
			return;
		}
		taken += static_cast<std::size_t>(n);
		if (c.state == State::closing) continue;
		c.in.append(buffer, static_cast<std::size_t>(n));
		parse(c);
		// The bytes after the choice of TLS are the handshake's.
		if (c.dead || c.state == State::tls) break;
	}
}

void Server::write(Connection &c)
{
	if (c.state == State::tls && c.out.empty()) return handshake(c);
	flush(c);
	if (c.dead || c.state != State::closing || !c.out.empty() || c.shut) return;
	c.shut = true;
	if (c.ssl) SSL_shutdown(c.ssl);
	::shutdown(c.fd, SHUT_WR);
}

void Server::flush(Connection &c)
{
	while (!c.out.empty()) {
		ssize_t n;
		if (c.ssl) {
			// Headers and the pictures after them share a record.
			char record[tls_record];
			std::size_t size = 0;
			for (auto &chunk : c.out) {
				std::size_t part = std::min(chunk.size, sizeof record - size);
				std::memcpy(record + size, chunk.data, part);
				size += part;
				if (size == sizeof record) break;
			}
			ERR_clear_error();
			n = SSL_write(c.ssl, record, static_cast<int>(size));
			if (n <= 0) {
				int e = SSL_get_error(c.ssl, static_cast<int>(n));
				if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) c.dead = true;
				break;
			}
		} else {
			iovec parts[32];
			int count = 0;
			for (auto &chunk : c.out) {
				parts[count++] = {const_cast<char *>(chunk.data), chunk.size};
				if (count == static_cast<int>(std::size(parts))) break;
			}
			n = ::writev(c.fd, parts, count);
			if (n < 0) {
				if (errno != EAGAIN && errno != EINTR) c.dead = true;
				break;
			}
		}
		c.progress = Clock::now();
		c.out_bytes -= static_cast<std::size_t>(n);
		for (auto left = static_cast<std::size_t>(n); left > 0;) {
			auto &chunk = c.out.front();
			std::size_t part = std::min(left, chunk.size);
			chunk.data += part;
			chunk.size -= part;
			left -= part;
			if (chunk.size == 0) c.out.pop_front();
		}
	}
	c.link->behind = c.out_bytes > 0;
	c.link->due = c.state == State::normal && (c.requested || c.continuous) && c.out_bytes == 0 && c.link->waiting() == 0;
}

SSL_CTX *Server::context()
{
	std::string error;
	auto pair = certificate(error);
	if (!pair) {
		log::error("vnc: no certificate: {}", error);
		return nullptr;
	}
	if (!context_ || context_certificate_ != pair->pair.fingerprint) {
		context_ = make_context(*pair);
		context_certificate_ = pair->pair.fingerprint;
	}
	return context_.get();
}

void Server::handshake(Connection &c)
{
	if (!c.out.empty()) return;  // the answer to the choice of TLS goes first
	if (!c.ssl) {
		SSL_CTX *with = context();
		if (!with || !(c.ssl = SSL_new(with)) || SSL_set_fd(c.ssl, c.fd) != 1) return fail(c, "TLS cannot start");
	}
	ERR_clear_error();
	int n = SSL_accept(c.ssl);
	if (n == 1) {
		c.state = State::login;
		return read(c);  // the sign-in may have come with the end of the handshake
	}
	int e = SSL_get_error(c.ssl, n);
	if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) fail(c, "the TLS handshake failed");
}

// ---------------------------------------------------------------------------------------------------------------
// Sign-in

void Server::close_after(Connection &c)
{
	c.state = State::closing;
	c.deadline = Clock::now() + closing_timeout;
	c.in.clear();
}

// After the security type is settled: SecurityResult "failed" with its reason.
void Server::refuse(Connection &c, const std::string &reason)
{
	std::string m;
	rfb::put32(m, 1);
	if (c.minor >= 8) {
		rfb::put32(m, static_cast<std::uint32_t>(reason.size()));
		m += reason;
	}
	c.send(std::move(m));
	close_after(c);
}

// The loop thread decides: the login limit counts there, one login after the other, so that many connections at
// once try no more passwords than one.
void Server::login(Connection &c, const rfb::Login &typed)
{
	const bool right = rfb::same_login(typed, {username, settings_.password});
	c.state = State::checking;
	loop::post([weak = weak_from_this(), id = c.id, address = c.address, link = c.link, right] {
		auto self = weak.lock();
		if (!self) return;
		const auto key = auth::login_key(address);
		std::string reason;
		if (auto refusal = auth::check_login_attempt(key)) {
			reason = refusal->message;
		} else if (right) {
			auth::clear_login_attempt(key, username);
			notify::login_succeeded(username, address);
			viewer::open(id, link, address);
		} else {
			log::info("vnc: wrong user name or password from {}", address);
			(void)auth::record_login_failure(key, username);
			reason = "Wrong user name or password";
		}
		self->command([s = self.get(), id, reason, size = viewer::expected_size()] {
			auto it = s->connections_.find(id);
			if (it != s->connections_.end()) {
				it->second->width = size.first;
				it->second->height = size.second;
				s->login_decided(*it->second, reason.empty(), reason);
			}
			else if (reason.empty()) loop::post([id] { viewer::close(id); });
		});
	});
}

void Server::login_decided(Connection &c, bool ok, const std::string &reason)
{
	if (!ok) return refuse(c, reason);
	c.viewer = true;
	std::string m;
	rfb::put32(m, 0);
	c.send(std::move(m));
	c.state = State::client_init;
	parse(c);
}

// ---------------------------------------------------------------------------------------------------------------
// Messages

void Server::parse(Connection &c)
{
	while (!c.dead && c.state != State::closing) {
		if (c.skip > 0) {
			std::size_t n = std::min(c.skip, c.in.size());
			c.in.erase(0, n);
			c.skip -= n;
			if (c.skip > 0) return;
		}
		if (!step(c)) return;
	}
}

// One message of the client; false when it is not complete.
bool Server::step(Connection &c)
{
	std::string &in = c.in;
	switch (c.state) {
	case State::version: {
		if (in.size() < 12) return false;
		if (!in.starts_with("RFB ") || in[7] != '.' || in[11] != '\n') {
			fail(c, "it does not speak VNC");
			return false;
		}
		int major = std::atoi(in.substr(4, 3).c_str()), minor = std::atoi(in.substr(8, 3).c_str());
		in.erase(0, 12);
		c.minor = major > 3 || minor >= 8 ? 8 : minor == 7 ? 7 : 3;
		if (c.minor == 3) {
			// The server would choose, and this version has no way to choose TLS.
			std::string m;
			const std::string reason = "This server needs encryption (VeNCrypt), which this viewer does not have";
			rfb::put32(m, 0);
			rfb::put32(m, static_cast<std::uint32_t>(reason.size()));
			c.send(m + reason);
			note("encryption", c);
			close_after(c);
			return false;
		}
		c.send(std::string{1, static_cast<char>(security_vencrypt)});
		c.state = State::security;
		return true;
	}
	case State::security: {
		if (in.empty()) return false;
		auto type = static_cast<std::uint8_t>(in[0]);
		in.erase(0, 1);
		if (type == security_vencrypt) {
			c.send(std::string{0, 2});
			c.state = State::vencrypt_version;
			return true;
		}
		note("encryption", c);
		refuse(c, "This sign-in is not allowed");
		return false;
	}
	case State::vencrypt_version: {
		if (in.size() < 2) return false;
		const bool known = in[0] == 0 && in[1] == 2;
		in.erase(0, 2);
		if (!known) {
			c.send(std::string{1});
			note("encryption", c);
			close_after(c);
			return false;
		}
		std::string m{0, 1};
		rfb::put32(m, vencrypt_x509_plain);
		c.send(std::move(m));
		c.state = State::vencrypt_subtype;
		return true;
	}
	case State::vencrypt_subtype: {
		if (in.size() < 4) return false;
		const bool known = rfb::get32(in.data()) == vencrypt_x509_plain;
		in.erase(0, 4);
		if (!known || !in.empty()) {
			c.send(std::string{0});
			note("encryption", c);
			close_after(c);
			return false;
		}
		c.send(std::string{1});
		c.state = State::tls;
		return false;
	}
	case State::login: {
		rfb::Login typed;
		switch (rfb::take_login(in, typed)) {
		case rfb::LoginRead::more: return false;
		case rfb::LoginRead::invalid: fail(c, "the sign-in is not valid"); return false;
		case rfb::LoginRead::done: login(c, typed); return false;
		}
		return false;
	}
	case State::client_init: {
		if (in.empty()) return false;
		in.erase(0, 1);  // shared: the others stay connected either way
		// The size is the expected one until the first picture comes.
		std::string m, name = "NanoKVM";
		rfb::put16(m, c.width);
		rfb::put16(m, c.height);
		m += std::string{32, 24, 0, 1};  // bits per pixel, depth, little-endian, true colour
		for (int i = 0; i < 3; i++) rfb::put16(m, 255);
		m += std::string{16, 8, 0, 0, 0, 0};
		rfb::put32(m, static_cast<std::uint32_t>(name.size()));
		c.send(m + name);
		c.state = State::normal;
		return true;
	}
	case State::normal:
		return normal_message(c);
	default:
		return false;
	}
}

bool Server::normal_message(Connection &c)
{
	std::string &in = c.in;
	if (in.empty()) return false;
	const auto type = static_cast<std::uint8_t>(in[0]);
	std::size_t size = 0;
	switch (type) {
	case 0: {  // SetPixelFormat
		if (in.size() < (size = 20)) return false;
		// A JPEG is decoded into whatever colours the viewer has, except a palette.
		const int bits = in[4];
		if ((bits != 16 && bits != 32) || in[7] == 0) {
			note("encoding", c);
			fail(c, std::format("the viewer wants {} bits per pixel; the picture needs its full-colour mode", bits));
			return false;
		}
		break;
	}
	case 2: {  // SetEncodings
		if (in.size() < 4) return false;
		std::size_t count = rfb::get16(in.data() + 2);
		if (count > 1024) {
			fail(c, "too many encodings");
			return false;
		}
		if (in.size() < (size = 4 + 4 * count)) return false;
		auto encodings = rfb::parse_encodings(std::string_view(in).substr(4, 4 * count));
		if (!encodings.picture()) {
			note("encoding", c);
			fail(c, "the viewer has neither Tight nor H.264, so there is no picture for it");
			return false;
		}
		if (!c.encodings_known || encodings != c.encodings) {
			c.encodings = encodings;
			c.encodings_known = true;
			encodings_changed(c);
		}
		break;
	}
	case 3:  // FramebufferUpdateRequest
		if (in.size() < (size = 10)) return false;
		c.requested = true;
		if (c.link->paused || (in[1] == 0 && !c.link->starts())) {
			loop::post([id = c.id] { viewer::refresh(id); });
			c.posted = true;
		}
		break;
	case 4: {  // KeyEvent
		if (in.size() < (size = 8)) return false;
		viewer::Input e;
		e.down = in[1] != 0;
		e.keysym = rfb::get32(in.data() + 4);
		c.input.push_back(e);
		break;
	}
	case 5: {  // PointerEvent
		if (in.size() < 6) return false;
		auto buttons = static_cast<std::uint8_t>(in[1]);
		const bool extended = c.buttons_announced && buttons & 0x80;
		if (in.size() < (size = extended ? 7 : 6)) return false;
		viewer::Input e;
		e.kind = viewer::Input::Kind::pointer;
		e.buttons = buttons;
		if (extended) e.buttons = static_cast<std::uint16_t>((buttons & 0x7f) | (static_cast<std::uint8_t>(in[6]) & 3) << 7);
		e.x = rfb::get16(in.data() + 2);
		e.y = rfb::get16(in.data() + 4);
		e.width = c.width;
		e.height = c.height;
		// Of moves that came together only the last one counts.
		if (!c.input.empty() && c.input.back().kind == e.kind && c.input.back().buttons == e.buttons) c.input.back() = e;
		else c.input.push_back(e);
		break;
	}
	case 6: {  // ClientCutText: the computer has no clipboard to put it in
		if (in.size() < (size = 8)) return false;
		auto length = static_cast<std::int32_t>(rfb::get32(in.data() + 4));
		if (length == INT_MIN) {
			fail(c, "a message that is not valid");
			return false;
		}
		c.skip = static_cast<std::size_t>(length < 0 ? -length : length);
		break;
	}
	case 150:  // EnableContinuousUpdates
		if (in.size() < (size = 10)) return false;
		c.continuous = in[1] != 0;
		if (!c.continuous) c.send(std::string{static_cast<char>(150)});  // EndOfContinuousUpdates
		break;
	case 248: {  // ClientFence
		if (in.size() < 9) return false;
		const std::size_t length = static_cast<std::uint8_t>(in[8]);
		if (length > 64) {
			fail(c, "a message that is not valid");
			return false;
		}
		if (in.size() < (size = 9 + length)) return false;
		// Messages are handled and answered in order, which is all that a fence asks for.
		const std::uint32_t flags = rfb::get32(in.data() + 4);
		if (flags & fence_request) {
			std::string m{static_cast<char>(248), 0, 0, 0};
			rfb::put32(m, flags & fence_flags);
			m += in.substr(8, 1 + length);
			c.send(std::move(m));
		}
		break;
	}
	case 255: {  // QEMU: the extended key event
		if (in.size() < (size = 12)) return false;
		if (in[1] != 0) {
			fail(c, "a message that is not known");
			return false;
		}
		viewer::Input e;
		e.down = rfb::get16(in.data() + 2) != 0;
		e.keysym = rfb::get32(in.data() + 4);
		e.scancode = rfb::get32(in.data() + 8);
		c.input.push_back(e);
		break;
	}
	default:
		fail(c, std::format("message {} is not known", type));
		return false;
	}
	in.erase(0, size);
	if (c.out.size() > max_queued_chunks) {
		fail(c, "it does not read the answers to its messages");
		return false;
	}
	return true;
}

void Server::encodings_changed(Connection &c)
{
	const auto &e = c.encodings;
	std::string m;
	std::uint32_t rectangles = 0;
	std::string announced;
	if (e.qemu_keys && !std::exchange(c.keys_announced, true)) {
		rfb::put_rectangle(announced, 0, 0, 0, 0, rfb::encoding_qemu_keys);
		rectangles++;
	}
	if (e.mouse_buttons && !std::exchange(c.buttons_announced, true)) {
		rfb::put_rectangle(announced, 0, 0, 0, 0, rfb::encoding_mouse_buttons);
		rectangles++;
	}
	if (rectangles) {
		rfb::put_update(m, rectangles);
		m += announced;
	}
	if (e.fence && !std::exchange(c.fence_announced, true)) {
		m += std::string{static_cast<char>(248), 0, 0, 0};
		rfb::put32(m, fence_request);
		m += '\0';
	}
	if (e.continuous_updates && !std::exchange(c.continuous_announced, true)) m += static_cast<char>(150);
	c.send(std::move(m));
	loop::post([id = c.id, e] { viewer::set_encodings(id, e); });
	c.posted = true;
}

// Sends what waits, when the client asked for it and the connection has room.
void Server::update(Connection &c)
{
	if (c.state != State::normal || !c.encodings_known) return;
	if (int leds = c.link->leds; c.encodings.leds && leds >= 0 && leds != c.leds) {
		c.leds = leds;
		std::string m;
		rfb::put_update(m, 1);
		rfb::put_rectangle(m, 0, 0, 0, 0, rfb::encoding_led_state);
		m += static_cast<char>(leds);
		c.send(std::move(m));
	}
	if ((!c.requested && !c.continuous) || c.out_bytes >= backlog_bytes) return;
	auto pictures = c.link->take();
	if (pictures.empty()) return;
	if (!std::exchange(c.served, true)) {
		// What was wrong there is over.
		std::lock_guard lock(mutex_);
		if (problem_.address == c.address) problem_ = {};
	}
	const auto &first = pictures.front();
	if (first.width != c.width || first.height != c.height) {
		if (!c.encodings.desktop_size) {
			note("resize", c);
			return fail(c, std::format("the picture is {}x{} now, and the viewer cannot change its size", first.width, first.height));
		}
		c.width = first.width;
		c.height = first.height;
		std::string m;
		rfb::put_update(m, 1);
		rfb::put_rectangle(m, 0, 0, c.width, c.height, rfb::encoding_desktop_size);
		c.send(std::move(m));
	}
	if (first.h264) {
		// All that waits as one rectangle: the client decodes every picture and shows the last.
		std::size_t bytes = 0;
		for (auto &p : pictures) bytes += p.size;
		std::string m;
		rfb::put_update(m, 1);
		rfb::put_rectangle(m, 0, 0, c.width, c.height, rfb::encoding_h264);
		rfb::put32(m, static_cast<std::uint32_t>(bytes));
		rfb::put32(m, first.start ? 3 : 0);  // reset this decoder and all others
		c.send(std::move(m));
		for (auto &p : pictures) c.send(p.keep, reinterpret_cast<const char *>(p.data), p.size);
		c.requested = false;
		return;
	}
	struct Part {
		const Picture *picture;
		rfb::Tile tile;
	};
	std::vector<Part> parts;
	for (auto &p : pictures) {
		std::vector<rfb::Tile> tiles;
		std::uint16_t w, h;
		if (!rfb::parse_tiles({reinterpret_cast<const char *>(p.data), p.size}, w, h, tiles)) continue;
		for (auto &t : tiles) parts.push_back({&p, t});
	}
	if (parts.empty()) return;
	std::string m;
	rfb::put_update(m, static_cast<std::uint32_t>(parts.size()));
	for (auto &part : parts) {
		const auto &t = part.tile;
		rfb::put_rectangle(m, t.x, t.y, t.w, t.h, c.encodings.tight ? rfb::encoding_tight : rfb::encoding_jpeg);
		if (c.encodings.tight) rfb::put_tight_jpeg(m, t.jpeg.size());
		c.send(std::exchange(m, {}));
		c.send(part.picture->keep, t.jpeg.data(), t.jpeg.size());
	}
	c.requested = false;
}

// ---------------------------------------------------------------------------------------------------------------
// Loop thread

std::shared_ptr<Server> server;
std::string last_error;  // why it does not run

void stop_server()
{
	if (!server) return;
	server->stop();
	server.reset();
	viewer::close_all();
}

void apply_settings(const Settings &s)
{
	stop_server();
	viewer::set_layout(s.layout);
	last_error.clear();
	if (!s.enabled) return;
	auto next = std::make_shared<Server>();
	if (auto error = next->start(s); !error.empty()) {
		last_error = error;
		log::error("vnc: {}", error);
		return;
	}
	server = std::move(next);
}

std::string settings_json(const Settings &s)
{
	std::string layouts;
	for (const auto &name : input::layout_names()) layouts += (layouts.empty() ? "" : ",") + api::quote(name);
	const Problem problem = server ? server->problem() : Problem{};
	return std::format(R"({{"enabled":{},"port":{},"username":{},"password":{},"layout":{},"layouts":[{}],"running":{},"error":{},"problem":{},"problemAddress":{},"viewers":{}}})",
	                   s.enabled, s.port, api::quote(username), api::quote(s.password), api::quote(s.layout), layouts,
	                   server != nullptr, api::quote(last_error), api::quote(problem.code), api::quote(problem.address),
	                   viewer::list_json());
}

struct SettingsBody {
	std::optional<bool> enabled;
	std::optional<int> port;
	std::optional<bool> newPassword;
	std::optional<std::string> layout;
};

void change_settings(http::Request &req, http::Response &res)
{
	SettingsBody body;
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(body, req.body)) return api::err(res, -1, "invalid request");
	const Settings before = load_settings();
	Settings s = before;
	if (body.port) {
		if (*body.port < 1 || *body.port > 65535 || *body.port == 80 || *body.port == 443)
			return api::err(res, -1, "the port must be 1-65535, not 80 or 443");
		s.port = *body.port;
	}
	if (body.layout) {
		if (!input::layout_known(*body.layout)) return api::err(res, -1, "unknown keyboard layout");
		s.layout = body.layout->empty() ? "en" : *body.layout;
	}
	if (body.enabled) s.enabled = *body.enabled;
	if (body.newPassword.value_or(false) || (s.enabled && !valid_password(s.password))) {
		s.password = new_password();
		if (s.password.empty()) return api::err(res, -2, "no random password");
	}
	if (!save_settings(s)) {
		log::error("vnc: cannot write {}", settings_file);
		return api::err(res, -2, "the setting could not be saved");
	}
	viewer::set_layout(s.layout);
	const bool restart = s.enabled != before.enabled || s.port != before.port || s.password != before.password ||
	                     (s.enabled && !server);
	if (restart) apply_settings(s);
	api::send(res, 0, "success", settings_json(s));
}

} // namespace

void start()
{
	Settings s = load_settings();
	if (s.enabled && !valid_password(s.password)) {
		s.password = new_password();
		if (s.password.empty() || !save_settings(s)) {
			last_error = "no valid password could be made and saved";
			log::error("vnc: {}", last_error);
			return;
		}
		log::info("vnc: the stored password was not valid; a new one was saved");
	}
	apply_settings(s);
}

void stop() { stop_server(); }

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	router.add("GET", "/api/vnc", auth::guarded([](http::Request &, http::Response &res) {
		api::send(res, 0, "success", settings_json(load_settings()));
	}, admin));
	router.add("POST", "/api/vnc", auth::guarded(change_settings, admin));
}

} // namespace nkos::vnc
