#include "usb/agent.hpp"

#include "usb/agent_session.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/base64.hpp"
#include "common/fs.hpp"
#include "common/json_read.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"
#include "http/server.hpp"
#include "http/websocket.hpp"
#include "storage/go.hpp"
#include "system/journal.hpp"

#include <openssl/rand.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstring>
#include <deque>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <utility>

namespace nkos::usb::agent {

namespace {

using namespace std::chrono_literals;

constexpr const char *settings_file = "/etc/nkos/computer-agent.json";
constexpr const char *socket_path = "/run/nanokvm-agent/link";
constexpr const char *function_link = "/sys/kernel/config/usb_gadget/g0/configs/c.1/ffs.agent";
constexpr std::chrono::milliseconds tick_period = 250ms, retry_period = 1s;
// The computer takes a write within this, or the session is over (PROTOCOL.md: the KVM allows 2 s).
constexpr Session::Millis write_ms = 2500;
// Nor may more wait for it. The agent grants a file's bytes 512 KiB at a time, and what else is sent is small.
constexpr std::size_t max_out_bytes = 4 << 20, message_overhead = 64;
constexpr int ended_code = 4411;

struct Stored {
	bool clipboard = true, files = true, terminal = false;
	std::string key;
};

Settings settings;
std::function<void(std::string_view)> sensors_report = [](auto) {}, logs_batch = [](auto) {};
std::optional<std::string> logs_request;
std::atomic<Logs> logs_able = Logs::absent;
std::optional<Key> key;
bool stopping = false;

Session::Millis now_ms()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string save(const Settings &s, const std::string &seed)
{
	Stored stored{s.clipboard, s.files, s.terminal, base64::encode(seed)};
	std::string json;
	if (glz::write<glz::opts{.prettify = true}>(stored, json)) return "encode";
	return config::atomic_write(settings_file, json + "\n", 0600) ? "" : std::string("write ") + settings_file;
}

std::string seed_of(const Stored &stored)
{
	auto seed = base64::decode(stored.key);
	return seed && seed->size() == seed_size ? *seed : std::string();
}

// A file that cannot be read is replaced: the computer's user approves the new key.
void load()
{
	Stored stored;
	std::string seed;
	if (auto text = fs::read_file(settings_file)) {
		Stored read;
		if (json::read(read, *text)) stored = read;
		else log::error("computer agent: cannot read {}", settings_file);
		seed = seed_of(stored);
	}
	settings.clipboard = stored.clipboard;
	settings.files = stored.files;
	settings.terminal = stored.terminal;
	if (seed.empty()) {
		seed.resize(seed_size);
		if (RAND_bytes(reinterpret_cast<unsigned char *>(seed.data()), static_cast<int>(seed.size())) != 1) {
			log::error("computer agent: no random key");
			return;
		}
		if (auto e = save(settings, seed); !e.empty()) log::error("computer agent: {}", e);
	}
	key = Key::from_seed(seed);
}

// --- the pages ---

struct TerminalPage;
struct FilesPage;
std::map<std::uint32_t, TerminalPage *> terminal_pages;
std::map<std::uint32_t, FilesPage *> file_pages;

void terminal_output(std::uint32_t id, std::string_view data);
void terminal_ended(std::uint32_t id, std::string_view reason);
void file_credit(std::uint32_t id, std::uint64_t bytes);
void file_done(std::uint32_t id, FileStatus status, std::string_view path);
void file_resumed(std::uint32_t id, std::uint64_t offset);
void files_placed(std::uint32_t id, Placed status);
void files_lost();
void computer_copied();
void content_started(std::uint32_t id, std::uint64_t offset, std::uint64_t size, std::uint64_t version);
void content_data(std::uint32_t id, std::string_view data);
void content_ended(std::uint32_t id, bool whole);

// --- the connection to nkos-agent: one carries one session ---

struct Link : std::enable_shared_from_this<Link> {
	http::FdWatch watch = 0;
	int fd = -1;
	std::string token;
	std::unique_ptr<Session> session;
	std::deque<std::string> out;
	std::size_t out_bytes = 0;  // of out, with what each message takes besides its text
	std::size_t sent = 0;
	Session::Millis moved = 0;  // when the computer last took something

	void readable()
	{
		auto self = shared_from_this();
		char buf[16384];
		ssize_t n = ::recv(fd, buf, sizeof buf, MSG_DONTWAIT);
		if (n < 0 && (errno == EAGAIN || errno == EINTR)) return;
		if (n <= 0) return close("the USB link ended");
		std::string_view data(buf, static_cast<std::size_t>(n));
		if (!session) {
			auto part = data.substr(0, token_size - token.size());
			token += part;
			data.remove_prefix(part.size());
			if (token.size() < token_size) return;
			begin();
		}
		if (!data.empty() && !session->receive(data, now_ms())) return close();
		if (out_bytes > max_out_bytes) close("the computer does not read");
	}

	void begin()
	{
		std::weak_ptr<Link> weak = weak_from_this();
		Session::Hooks hooks;
		hooks.send = [weak](std::string message) {
			if (auto self = weak.lock()) self->send(std::move(message));
		};
		hooks.terminal_output = terminal_output;
		hooks.terminal_ended = terminal_ended;
		hooks.file_credit = file_credit;
		hooks.file_done = file_done;
		hooks.file_resumed = file_resumed;
		hooks.files_placed = files_placed;
		hooks.copied = computer_copied;
		hooks.content_started = content_started;
		hooks.content_data = content_data;
		hooks.content_ended = content_ended;
		hooks.sensors_report = [](std::string_view json) { sensors_report(json); };
		hooks.logs_batch = [](std::string_view json) { logs_batch(json); };
		session = std::make_unique<Session>(token, *key, settings, std::move(hooks), now_ms());
		session->read_logs(logs_request);
	}

	void send(std::string message)
	{
		if (out.empty()) moved = now_ms();
		out_bytes += message.size() + message_overhead;
		out.push_back(std::move(message));
		flush();
	}

	void flush()
	{
		while (watch && !out.empty()) {
			auto &m = out.front();
			ssize_t n = ::send(fd, m.data() + sent, m.size() - sent, MSG_DONTWAIT | MSG_NOSIGNAL);
			if (n < 0) {
				// an error shows as the connection's end too
				http::want_writable_fd(watch);
				return;
			}
			moved = now_ms();
			sent += static_cast<std::size_t>(n);
			if (sent < m.size()) continue;
			out_bytes -= m.size() + message_overhead;
			out.pop_front();
			sent = 0;
		}
	}

	void tick()
	{
		auto self = shared_from_this();
		if (!session) return;
		auto now = now_ms();
		// The size is looked at here and in readable(): send() runs inside the session's functions.
		if (out_bytes > max_out_bytes || (!out.empty() && now - moved > write_ms)) return close("the computer does not read");
		if (!session->tick(now)) close();
	}

	void close(std::string_view why = {});
};

std::shared_ptr<Link> link;
// The computer's user has not let this NanoKVM in: its program said so, and no session came since.
bool approval = false;
// The last session ended while the agent removed itself, and none came since.
bool removal_unconfirmed = false;
std::string last_end;
std::string last_version;
// The connection is in the log.
bool logged_connection = false;

// The computer's clipboard, as far as this session knows it.
struct Clipboard {
	Session::Millis copied = 0;  // when somebody at the computer last copied something
	std::string placed;          // the key of the files or the long text from a page that are in it now
	// What the pages can still read, by the agent's number of it. The agent keeps the last four.
	struct Offer {
		std::uint32_t id = 0;
		bool files = false;
		std::string name;
	};
	std::deque<Offer> offers;
	// Before that number in a page's address: the numbers start again with every session.
	std::string tag;
} clipboard;

Session *session()
{
	return link && link->session && link->session->connected() ? link->session.get() : nullptr;
}

void Link::close(std::string_view why)
{
	auto self = shared_from_this();
	if (std::exchange(fd, -1) < 0) return;
	if (auto w = std::exchange(watch, 0)) http::unwatch_fd(w);
	if (link == self) link.reset();
	if (!session) return;
	// Not session->connected(): a session that the computer closed is over by now.
	bool was_connected = logged_connection || session->connected();
	session->end(std::string(why));
	files_lost();
	clipboard = {};
	if (session->refused()) approval = true;
	if (session->removal() == Removal::unconfirmed) removal_unconfirmed = true;
	if (was_connected) log::info("computer agent: disconnected: {}", session->reason());
	else if (session->reason() != last_end) log::info("computer agent: no session: {}", session->reason());
	last_end = session->reason();
	logged_connection = false;
}

bool in_composition()
{
	struct stat st{};
	return ::lstat(function_link, &st) == 0;
}

void connect()
{
	if (stopping || link || !key) return;
	sockaddr_un addr{};
	addr.sun_family = AF_UNIX;
	std::strncpy(addr.sun_path, socket_path, sizeof addr.sun_path - 1);
	if (::access(socket_path, F_OK) != 0) {
		approval = false;
		return;
	}
	int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (fd < 0) return;
	if (::connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof addr) != 0) {
		::close(fd);
		return;
	}
	auto l = std::make_shared<Link>();
	std::weak_ptr<Link> weak = l;
	auto with = [weak](auto fn) {
		return [weak, fn] {
			if (auto self = weak.lock()) fn(*self);
		};
	};
	l->fd = fd;
	l->watch = http::watch_fd(fd, http::FdCallbacks{with([](Link &x) { x.readable(); }), with([](Link &x) { x.flush(); }),
	                                                with([](Link &x) {
		                                                x.watch = 0;
		                                                x.close("the USB link ended");
	                                                })});
	if (!l->watch) {
		::close(fd);
		return;
	}
	link = std::move(l);
}

void tick()
{
	static auto retry = std::chrono::steady_clock::time_point{};
	if (stopping) return;
	loop::after(tick_period, tick);
	auto now = std::chrono::steady_clock::now();
	if (!link && now >= retry) {
		retry = now + retry_period;
		connect();
	}
	if (link) link->tick();
	auto *s = session();
	logs_able = !s || s->version().empty() ? Logs::absent : s->can_read_logs() ? Logs::able : Logs::old;
	if (s) {
		approval = removal_unconfirmed = false;
		last_end.clear();
		if (!logged_connection && !s->version().empty()) {
			logged_connection = true;
			last_version = s->version();
			log::info("computer agent: connected, version {}", last_version);
		}
	}
}

const char *system_name(System s)
{
	switch (s) {
	case System::windows: return "windows";
	case System::macos: return "macos";
	case System::linux_os: return "linux";
	case System::unknown: break;
	}
	return "";
}

// --- the clipboard ---

const char *clipboard_problem(ClipboardStatus s)
{
	switch (s) {
	case ClipboardStatus::ok: return "";
	case ClipboardStatus::empty: return "empty";
	case ClipboardStatus::denied: return "denied";
	case ClipboardStatus::failed: return "failed";
	case ClipboardStatus::unsupported: break;
	}
	return "unavailable";
}

void read_clipboard(http::Request &req, http::Response &res)
{
	auto *s = session();
	if (!s) return api::err(res, -1, "unavailable");
	res.pending = true;
	s->read_clipboard([id = req.id](ClipboardStatus status, std::string text, bool truncated) {
		http::Response out;
		if (status == ClipboardStatus::ok)
			api::send(out, 0, "success", std::format(R"({{"text":{},"truncated":{}}})", api::quote(text), truncated));
		else api::err(out, -2, clipboard_problem(status));
		http::complete(id, std::move(out));
	});
}

// A page's clipboard is from this many milliseconds ago. True when somebody at the computer copied something after
// that: a paste is to take the computer's own then.
bool copied_since(std::optional<std::int64_t> ago)
{
	return ago && clipboard.copied && *ago >= 0 && clipboard.copied > now_ms() - *ago;
}

void write_clipboard(http::Request &req, http::Response &res)
{
	struct Body {
		std::string text;
		std::optional<std::int64_t> since;
	} body;
	if (!json::read_bounded(body, req.body) || body.text.empty()) return api::err(res, -1, "invalid parameters");
	if (body.text.size() > max_clipboard_text) return api::err(res, -3, "too long");
	auto *s = session();
	if (!s) return api::err(res, -1, "unavailable");
	if (copied_since(body.since)) return api::send(res, 0, "success", R"({"kept":true})");
	res.pending = true;
	s->write_clipboard(body.text, [id = req.id](ClipboardStatus status) {
		http::Response out;
		if (status == ClipboardStatus::ok) {
			clipboard.placed.clear();
			api::send(out, 0, "success", R"({"kept":false})");
		} else api::err(out, -2, clipboard_problem(status));
		http::complete(id, std::move(out));
	});
}

// A page pressed the computer's copy keys and waits for what they copy.
struct Copying {
	std::uint64_t request = 0;
	Session::Millis since = 0, until = 0;
	bool looking = false;
};
std::vector<Copying> copying;
// A program changes the clipboard in steps: the look waits for the last one.
constexpr std::chrono::milliseconds settle_period = 60ms;
constexpr Session::Millis max_copy_wait = 5000;

std::string content_json(Content c)
{
	std::string offer;
	if (c.offer) {
		if (clipboard.tag.empty()) {
			unsigned char raw[6];
			RAND_bytes(raw, sizeof raw);
			for (unsigned char byte : raw) clipboard.tag += std::format("{:02x}", byte);
		}
		offer = std::format("{}-{}", clipboard.tag, c.offer);
		clipboard.offers.push_back({c.offer, c.files, c.name});
		if (clipboard.offers.size() > 4) clipboard.offers.pop_front();
	}
	if (!c.files)
		return std::format(R"({{"kind":"text","text":{},"offer":"{}","size":{},"truncated":{}}})", api::quote(c.text), offer,
		                   c.size.value_or(c.text.size()), c.truncated);
	std::string names;
	for (auto &name : c.names) names += (names.empty() ? "" : ",") + api::quote(name);
	return std::format(R"({{"kind":"files","name":{},"offer":"{}","size":{},"count":{},"names":[{}],"access":"{}"}})", api::quote(c.name), offer,
	                   c.total ? std::to_string(*c.total) : "null", c.count, names, c.access);
}

void answer_copy(std::uint64_t request, const Content &content)
{
	std::erase_if(copying, [&](const Copying &c) { return c.request == request; });
	http::Response out;
	if (content.status == ClipboardStatus::ok) api::send(out, 0, "success", content_json(content));
	else api::err(out, -2, clipboard_problem(content.status));
	http::complete(request, std::move(out));
}

void look_for_copies()
{
	auto *s = session();
	auto now = now_ms();
	std::vector<std::uint64_t> ready, late;
	for (auto &c : copying) {
		if (c.looking) continue;
		if (clipboard.copied >= c.since && now - clipboard.copied >= settle_period.count()) {
			c.looking = true;
			ready.push_back(c.request);
		} else if (now > c.until || !s) {
			late.push_back(c.request);
		}
	}
	for (auto request : late) {
		std::erase_if(copying, [&](const Copying &c) { return c.request == request; });
		http::Response out;
		if (s) api::send(out, 0, "success", R"({"kind":""})");
		else api::err(out, -1, "unavailable");
		http::complete(request, std::move(out));
	}
	for (auto request : ready) {
		if (!s) break;
		s->look([request](Content content) {
			auto it = std::ranges::find(copying, request, &Copying::request);
			// Cleared, and the new content is still to come.
			if (it != copying.end() && content.status == ClipboardStatus::empty && now_ms() < it->until) {
				it->looking = false;
				it->since = now_ms();
				return;
			}
			answer_copy(request, content);
		});
	}
}

void computer_copied()
{
	clipboard.copied = now_ms();
	clipboard.placed.clear();
	if (!copying.empty()) loop::after(settle_period + 5ms, look_for_copies);
}

// What the computer's clipboard holds: at once, or once the copy keys that the page pressed have filled it.
void copy_clipboard(http::Request &req, http::Response &res)
{
	struct Body {
		std::int64_t wait = 0;
	} body;
	if (!json::read_bounded(body, req.body) || body.wait < 0 || body.wait > max_copy_wait)
		return api::err(res, -1, "invalid parameters");
	auto *s = session();
	if (!s || !s->can_exchange() || !s->can_read_clipboard()) return api::err(res, -1, "unavailable");
	res.pending = true;
	if (!body.wait) return s->look([id = req.id](Content content) { answer_copy(id, content); });
	// The keys were pressed before this request came.
	auto now = now_ms();
	copying.push_back({req.id, now - 500, now + body.wait});
	loop::after(settle_period + 5ms, look_for_copies);
	loop::after(std::chrono::milliseconds(body.wait + 10), look_for_copies);
}

// --- reading what was copied at the computer ---

struct Download {
	std::uint64_t request = 0, session = 0;
	std::uint32_t id = 0;
	std::string offer;
	std::shared_ptr<http::Stream> stream = std::make_shared<http::Stream>();
	http::Response response;  // until the first bytes are here
	bool answered = false;
	std::optional<std::uint64_t> left;
	std::size_t taken = 0;
};
// Those that the computer still sends, by its session's number for them.
std::map<std::uint32_t, std::shared_ptr<Download>> downloads;
// All until the browser has them or is gone, which is later than the computer's end.
std::set<std::shared_ptr<Download>> open_downloads;

// The computer has ended it, or is told to. A later session can use the number again.
void stop_sending(const std::shared_ptr<Download> &d)
{
	auto it = downloads.find(d->id);
	if (it == downloads.end() || it->second != d) return;
	downloads.erase(it);
	if (auto *s = session()) s->close_content(d->id);
}

// The one end of a download, however it comes to it.
void end_download(std::shared_ptr<Download> d)
{
	if (!open_downloads.erase(d)) return;
	stop_sending(d);
	auth::leave_session(d->session);
}

void answer_download(const std::shared_ptr<Download> &d)
{
	if (std::exchange(d->answered, true)) return;
	d->response.stream = d->stream;
	http::complete(d->request, std::move(d->response));
	// The client left first: the stream never closes by itself.
	loop::post([d] {
		if (!d->stream->wsi_) end_download(d);
	});
}

void content_started(std::uint32_t id, std::uint64_t offset, std::uint64_t size, std::uint64_t version)
{
	auto it = downloads.find(id);
	if (it == downloads.end()) return;
	auto &d = *it->second;
	d.left = size - offset;
	d.response.set_header("Content-Length", std::to_string(*d.left));
	if (version) {
		d.response.set_header("Accept-Ranges", "bytes");
		d.response.set_header("ETag", std::format("\"{}-{:x}\"", d.offer, version));
	}
	if (!offset) return;
	d.response.status = 206;
	d.response.set_header("Content-Range", std::format("bytes {}-{}/{}", offset, size - 1, size));
}

void content_data(std::uint32_t id, std::string_view data)
{
	auto it = downloads.find(id);
	if (it == downloads.end()) return;
	auto d = it->second;
	answer_download(d);
	d->taken += data.size();
	// A file that grew meanwhile: the response has the length that it was said to have.
	if (d->left) {
		data = data.substr(0, static_cast<std::size_t>(std::min<std::uint64_t>(data.size(), *d->left)));
		*d->left -= data.size();
	}
	if (data.empty()) {
		if (auto *s = session()) s->content_taken(id, std::exchange(d->taken, 0));
	} else {
		d->stream->write(std::string(data));
	}
}

void content_ended(std::uint32_t id, bool whole)
{
	auto it = downloads.find(id);
	if (it == downloads.end()) return;
	auto d = it->second;
	stop_sending(d);
	if (!whole && !d->answered) {
		d->answered = true;
		http::Response out;
		api::err(out, -2, "failed");
		out.status = 502;
		http::complete(d->request, std::move(out));
		return end_download(d);
	}
	answer_download(d);
	if (whole && !d->left.value_or(0)) d->stream->end();
	else d->stream->abort();
}

// Where a browser goes on with a download: the first byte of "bytes=N-", and the version that its ETag has. Without the
// ETag nothing says that both parts are of the same file, so all of it is sent.
std::pair<std::uint64_t, std::uint64_t> resumed_from(http::Request &req, std::string_view offer)
{
	auto parse = [](std::string_view text, std::string_view before, std::string_view after, int base) -> std::uint64_t {
		std::uint64_t value = 0;
		if (!text.starts_with(before) || !text.ends_with(after) || text.size() <= before.size() + after.size()) return 0;
		text = text.substr(before.size(), text.size() - before.size() - after.size());
		auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, base);
		return error == std::errc{} && end == text.data() + text.size() ? value : 0;
	};
	auto version = parse(req.header("if-range"), std::format("\"{}-", offer), "\"", 16);
	return {version ? parse(req.header("range"), "bytes=", "-", 10) : 0, version};
}

void read_content(http::Request &req, http::Response &res)
{
	std::string which = req.param("offer");
	auto gone = [&] {
		api::err(res, -2, "gone");
		res.status = 404;
	};
	auto *s = session();
	auto offer = std::ranges::find_if(clipboard.offers, [&](const auto &o) { return which == std::format("{}-{}", clipboard.tag, o.id); });
	if (!s || offer == clipboard.offers.end()) return gone();
	auto d = std::make_shared<Download>();
	auto [start, version] = resumed_from(req, which);
	d->offer = which;
	d->request = req.id;
	d->response.headers = res.headers;
	d->response.set_header("Cache-Control", "no-store");
	d->response.set_header("X-Content-Type-Options", "nosniff");
	d->response.content_type = "text/plain; charset=utf-8";
	if (offer->files) {
		d->response.content_type = "application/octet-stream";
		d->response.set_header("Content-Disposition", storage::go::format_media_type("attachment", "filename", offer->name));
	}
	d->id = s->open_content(offer->id, start, version);
	if (!d->id) {
		api::err(res, -2, "busy");
		res.status = 503;
		return;
	}
	std::weak_ptr<Download> weak = d;
	d->stream->on_drained = [weak] {
		auto self = weak.lock();
		auto *now = session();
		if (self && now) now->content_taken(self->id, std::exchange(self->taken, 0));
	};
	d->stream->on_close = [weak] {
		if (auto self = weak.lock()) end_download(self);
	};
	// The download ends with the session of who asked for it.
	d->session = auth::join_session(req, [weak] {
		if (auto self = weak.lock()) self->stream->abort();
	});
	downloads[d->id] = d;
	open_downloads.insert(d);
	res.pending = true;
	if (!offer->files || start) return;
	std::string actor = req.auth ? req.auth->username : "";
	loop::blocking([actor, name = offer->name] { system::journal::action("action.computer-files-taken", {{"files", name}}, actor); });
}

// --- the terminal ---

struct TerminalPage final : http::WsHandler {
	http::WebSocket *ws = nullptr;
	std::uint32_t id = 0;
	std::string pending;

	void opened(http::WebSocket &socket) override
	{
		ws = &socket;
		auto *s = session();
		id = s ? s->open_terminal() : 0;
		if (!id) return ws->close(ended_code, s && s->can_open_terminal() ? "busy" : "unavailable");
		terminal_pages[id] = this;
		std::string actor = ws->request().auth ? ws->request().auth->username : "";
		loop::blocking([actor] { system::journal::action("action.computer-terminal", {}, actor); });
	}

	void received(http::WebSocket &, std::string_view data, bool binary) override
	{
		auto *s = session();
		if (!s || !id) return;
		if (binary) return s->terminal_input(id, data);
		struct Size {
			unsigned rows = 0, cols = 0;
		} size;
		if (json::read_bounded(size, data)) s->resize_terminal(id, size.rows, size.cols);
	}

	bool ready(http::WebSocket &) override { return !pending.empty(); }
	std::optional<http::Message> next(http::WebSocket &) override
	{
		if (pending.empty()) return std::nullopt;
		// The computer sends more once the page took this much.
		if (auto *s = session(); s && id) s->terminal_taken(id, pending.size());
		return http::make_message(std::exchange(pending, {}));
	}

	void closed(http::WebSocket &) override
	{
		if (!id) return;
		terminal_pages.erase(id);
		if (auto *s = session()) s->close_terminal(id);
	}
};

void terminal_output(std::uint32_t id, std::string_view data)
{
	auto it = terminal_pages.find(id);
	if (it == terminal_pages.end()) return;
	it->second->pending += data;
	it->second->ws->wake();
}

void terminal_ended(std::uint32_t id, std::string_view reason)
{
	auto it = terminal_pages.find(id);
	if (it == terminal_pages.end()) return;
	auto *page = it->second;
	terminal_pages.erase(it);
	page->id = 0;
	if (!page->pending.empty()) page->ws->send(http::make_message(std::exchange(page->pending, {})));
	page->ws->close(ended_code, std::string(reason));
}

// --- files ---

std::map<std::uint32_t, FilesPage *> placing_pages;

struct FilesPage final : http::WsHandler {
	http::WebSocket *ws = nullptr;
	std::vector<std::uint32_t> ids;  // 0: that file is done
	std::size_t left = 0;
	std::string key;                 // empty: the files are not gone on with after a break
	std::uint32_t placing = 0;       // the number of the files that go to the clipboard
	bool failed = false;             // one of them did not arrive, so none goes there

	void opened(http::WebSocket &socket) override
	{
		ws = &socket;
		ws->max_message = max_payload + 4;
	}

	void received(http::WebSocket &, std::string_view data, bool binary) override
	{
		if (ws->closing()) return;
		if (!binary) {
			// The second one cancels the transfer.
			if (ids.empty()) return begin(data);
			release(false);
			return ws->close(1000, "cancelled");
		}
		std::uint32_t index = 0;
		if (data.size() < 4) return ws->close(1002, "invalid file data");
		for (int i = 0; i < 4; i++) index |= static_cast<std::uint32_t>(static_cast<unsigned char>(data[i])) << 8 * i;
		if (index >= ids.size()) return ws->close(1002, "invalid file data");
		auto *s = session();
		if (s && ids[index]) s->file_data(ids[index], data.substr(4));
	}

	void begin(std::string_view text)
	{
		struct Item {
			std::string name;
			std::uint64_t size = 0;
		};
		struct List {
			std::vector<Item> files;
			std::string key, target;
			std::optional<std::int64_t> since;
		} list;
		if (!ids.empty() || !json::read_bounded(list, text) || list.files.empty())
			return ws->close(1002, "invalid file list");
		auto *s = session();
		if (!s || !s->can_receive_files()) return ws->close(ended_code, "unavailable");
		std::optional<Batch> batch;
		if (!list.key.empty()) {
			batch.emplace(list.target == "files"  ? Batch::Target::files
			              : list.target == "text" ? Batch::Target::text
			                                      : Batch::Target::downloads,
			              list.key);
			if (!s->can_exchange()) return ws->close(ended_code, "unavailable");
			if (batch->target != Batch::Target::downloads) {
				if (copied_since(list.since)) return finish("kept");
				if (list.key == clipboard.placed) return finish("ok");
			}
			// The page of the connection that broke, when this device has not noticed yet.
			std::vector<FilesPage *> before;
			for (auto &[id, page] : file_pages)
				if (page->key == list.key && !std::ranges::contains(before, page)) before.push_back(page);
			for (auto *page : before) {
				page->release(true);
				page->ws->close(ended_code, "lost");
			}
		}
		std::vector<File> files;
		for (auto &f : list.files) files.push_back({std::move(f.name), f.size});
		ids = s->send_files(files, batch);
		if (ids.empty()) return ws->close(ended_code, "invalid");
		left = ids.size();
		for (auto id : ids) file_pages[id] = this;
		key = list.key;
		if (batch && batch->target != Batch::Target::downloads) {
			placing = ids.front();
			placing_pages[placing] = this;
			if (batch->target == Batch::Target::text) return;
		}
		std::string actor = ws->request().auth ? ws->request().auth->username : "";
		std::string names = files[0].name;
		if (files.size() > 1) names += std::format(" (+{})", files.size() - 1);
		loop::blocking([actor, names] { system::journal::action("action.computer-files", {{"files", names}}, actor); });
	}

	std::optional<std::size_t> index_of(std::uint32_t id) const
	{
		auto it = std::ranges::find(ids, id);
		return it == ids.end() ? std::nullopt : std::optional<std::size_t>(it - ids.begin());
	}

	// How the way to the clipboard ended: ok, failed, space, or kept, when the computer's own is newer.
	void finish(const char *status)
	{
		ws->send(http::make_message(std::format(R"({{"type":"placed","status":"{}"}})", status), false));
		ws->close(1000, "done");
	}

	void release(bool keep)
	{
		auto *s = session();
		if (placing) placing_pages.erase(std::exchange(placing, 0));
		for (auto id : std::exchange(ids, {})) {
			if (!id) continue;
			file_pages.erase(id);
			if (s) s->cancel_file(id, keep && !key.empty());
		}
	}

	// A page that cancels the transfer says so first (received).
	void closed(http::WebSocket &) override { release(true); }
};

void file_credit(std::uint32_t id, std::uint64_t bytes)
{
	auto it = file_pages.find(id);
	if (it == file_pages.end()) return;
	if (auto index = it->second->index_of(id))
		it->second->ws->send(http::make_message(std::format(R"({{"type":"credit","file":{},"bytes":{}}})", *index, bytes), false));
}

void file_done(std::uint32_t id, FileStatus status, std::string_view path)
{
	auto it = file_pages.find(id);
	if (it == file_pages.end()) return;
	auto *page = it->second;
	file_pages.erase(it);
	auto index = page->index_of(id);
	if (!index) return;
	page->ids[*index] = 0;
	// The page asks again, and goes on where the computer is.
	if (status == FileStatus::lost) {
		page->release(true);
		return page->ws->close(ended_code, "lost");
	}
	if (status != FileStatus::ok) page->failed = true;
	const char *name = status == FileStatus::ok ? "ok" : status == FileStatus::cancelled ? "cancelled" : "failed";
	page->ws->send(http::make_message(std::format(R"({{"type":"done","file":{},"status":"{}","path":{}}})", *index, name,
	                                              api::quote(path)), false));
	if (--page->left == 0 && (!page->placing || page->failed)) page->ws->close(1000, "done");
}

void file_resumed(std::uint32_t id, std::uint64_t offset)
{
	auto it = file_pages.find(id);
	if (it == file_pages.end()) return;
	if (auto index = it->second->index_of(id))
		it->second->ws->send(http::make_message(std::format(R"({{"type":"resume","file":{},"sent":{}}})", *index, offset), false));
}

void files_placed(std::uint32_t id, Placed status)
{
	// Files for the folder say only that there is no room for them.
	auto it = placing_pages.find(id);
	auto *page = it != placing_pages.end() ? it->second : nullptr;
	if (auto file = file_pages.find(id); !page && file != file_pages.end()) page = file->second;
	if (!page) return;
	if (status == Placed::ok) clipboard.placed = page->key;
	page->finish(status == Placed::ok ? "ok" : status == Placed::no_space ? "space" : "failed");
}

// The files are there, and the computer was gone before it said that they are in the clipboard.
void files_lost()
{
	for (auto [id, page] : std::exchange(placing_pages, {})) {
		page->placing = 0;
		page->ws->close(ended_code, "lost");
	}
}

// --- the agent's removal ---

const char *removal_name(Removal r)
{
	switch (r) {
	case Removal::started: return "started";
	case Removal::asked: return "asked";
	case Removal::declined: return "declined";
	case Removal::failed: return "failed";
	case Removal::unconfirmed: return "unconfirmed";
	case Removal::none: break;
	}
	return "";
}

std::string state_json();

void remove_agent(http::Request &req, http::Response &res)
{
	auto *s = session();
	if (!s || !s->remove_agent()) return api::err(res, -1, "unavailable");
	std::string actor = req.auth ? req.auth->username : "";
	log::info("computer agent: {} removes it from the computer", actor);
	loop::blocking([actor] { system::journal::action("action.computer-agent-remove", {}, actor); });
	api::send(res, 0, "success", state_json());
}

// --- the settings ---

std::string state_json()
{
	auto *s = session();
	return std::format(R"({{"usb":{},"approval":{},"fingerprint":{},"version":{},"ours":{},"removable":{},"removal":"{}","settings":{{"clipboard":{},"files":{},"terminal":{}}},"status":{}}})",
	                   in_composition(), approval, api::quote(key ? key->fingerprint() : ""),
	                   api::quote(s ? s->version() : ""), s && s->ours(), s && s->removable(),
	                   removal_name(s ? s->removal() : removal_unconfirmed ? Removal::unconfirmed : Removal::none),
	                   settings.clipboard, settings.files, settings.terminal, status_json());
}

void change_settings(http::Request &req, http::Response &res)
{
	struct Body {
		std::optional<bool> clipboard, files, terminal;
	} body;
	if (!json::read_bounded(body, req.body)) return api::err(res, -1, "invalid parameters");
	Settings wanted = settings;
	wanted.clipboard = body.clipboard.value_or(wanted.clipboard);
	wanted.files = body.files.value_or(wanted.files);
	wanted.terminal = body.terminal.value_or(wanted.terminal);
	res.pending = true;
	loop::work([id = req.id, wanted] {
		std::string error = "no key";
		Stored stored;
		if (auto text = fs::read_file(settings_file); text && json::read(stored, *text))
			if (auto seed = seed_of(stored); !seed.empty()) error = save(wanted, seed);
		if (!error.empty()) log::error("computer agent: {}", error);
		loop::post([id, wanted, error] {
			http::Response out;
			if (!error.empty()) {
				api::err(out, -2, "failed to save the settings");
			} else {
				// The sensors are not this page's to change, and may have changed meanwhile.
				bool sensors = settings.sensors;
				settings = wanted;
				settings.sensors = sensors;
				if (link && link->session) link->session->apply(settings);
				api::send(out, 0, "success", state_json());
			}
			http::complete(id, std::move(out));
		});
	});
}

} // namespace

void want_sensors(bool wanted)
{
	loop::post([wanted] {
		settings.sensors = wanted;
		if (link && link->session) link->session->apply(settings);
	});
}

void on_sensors(std::function<void(std::string_view)> report)
{
	loop::post([report = std::move(report)] { sensors_report = report; });
}

void read_logs(std::optional<std::string> request)
{
	loop::post([request = std::move(request)] {
		logs_request = request;
		if (link && link->session) link->session->read_logs(logs_request);
	});
}

void on_logs(std::function<void(std::string_view)> batch)
{
	loop::post([batch = std::move(batch)] { logs_batch = batch; });
}

Logs logs_state() { return logs_able; }

std::string status_json()
{
	auto *s = session();
	const char *paste = "";
	if (s && s->can_write_clipboard())
		paste = s->system() == System::macos ? "meta+v" : s->primary_selection() ? "shift+insert" : "ctrl+v";
	return std::format(R"({{"connected":{},"system":"{}","read":{},"paste":"{}","files":{},"terminal":{},"exchange":{}}})", s != nullptr,
	                   system_name(s ? s->system() : System::unknown), s && s->can_read_clipboard(), paste,
	                   s && s->can_receive_files(), s && s->can_open_terminal(), s && s->can_exchange());
}

void add_routes(http::Router &router)
{
	const std::string base = "/api/vm/computer-agent";
	router.add("GET", base, auth::guarded([](http::Request &, http::Response &res) { api::send(res, 0, "success", state_json()); }));
	router.add("PUT", base, auth::guarded(change_settings, auth::Guard{{"admin"}}));
	router.add("POST", base + "/remove", auth::guarded(remove_agent, auth::Guard{{"admin"}}));
	router.add("POST", base + "/clipboard/read", auth::guarded(read_clipboard));
	router.add("POST", base + "/clipboard/write", auth::guarded(write_clipboard));
	router.add("POST", base + "/clipboard/copy", auth::guarded(copy_clipboard));
	router.add("GET", base + "/clipboard/content/:offer", auth::guarded(read_content));
	router.ws(base + "/files", auth::guarded_ws([](http::Request &, http::Response &) { return std::make_shared<FilesPage>(); }));
	router.ws(base + "/terminal", auth::guarded_ws([](http::Request &, http::Response &) { return std::make_shared<TerminalPage>(); },
	                                               auth::Guard{{"admin"}, true}));
}

void start()
{
	load();
	tick();
}

void stop()
{
	stopping = true;
	if (link) link->close("NanoKVM stops");
}

} // namespace nkos::usb::agent
