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
#include "system/journal.hpp"

#include <openssl/rand.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <deque>
#include <format>
#include <map>
#include <memory>
#include <optional>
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
constexpr int ended_code = 4411;

struct Stored {
	bool clipboard = true, files = true, terminal = false;
	std::string key;
};

Settings settings;
std::function<void(std::string_view)> sensors_report = [](auto) {};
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

// --- the connection to nkos-agent: one carries one session ---

struct Link : std::enable_shared_from_this<Link> {
	http::FdWatch watch = 0;
	int fd = -1;
	std::string token;
	std::unique_ptr<Session> session;
	std::deque<std::string> out;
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
		if (!data.empty() && !session->receive(data, now_ms())) close();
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
		hooks.sensors_report = [](std::string_view json) { sensors_report(json); };
		session = std::make_unique<Session>(token, *key, settings, std::move(hooks), now_ms());
	}

	void send(std::string message)
	{
		if (out.empty()) moved = now_ms();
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
			out.pop_front();
			sent = 0;
		}
	}

	void tick()
	{
		auto self = shared_from_this();
		if (!session) return;
		auto now = now_ms();
		if (!out.empty() && now - moved > write_ms) return close("the computer does not read");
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
	bool was_connected = session->connected();
	session->end(std::string(why));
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
	if (auto *s = session()) {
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

void write_clipboard(http::Request &req, http::Response &res)
{
	struct Body {
		std::string text;
	} body;
	if (!json::read_bounded(body, req.body) || body.text.empty()) return api::err(res, -1, "invalid parameters");
	if (body.text.size() > max_clipboard_text) return api::err(res, -3, "too long");
	auto *s = session();
	if (!s) return api::err(res, -1, "unavailable");
	res.pending = true;
	s->write_clipboard(body.text, [id = req.id](ClipboardStatus status) {
		http::Response out;
		if (status == ClipboardStatus::ok) api::ok(out);
		else api::err(out, -2, clipboard_problem(status));
		http::complete(id, std::move(out));
	});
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

struct FilesPage final : http::WsHandler {
	http::WebSocket *ws = nullptr;
	std::vector<std::uint32_t> ids;  // 0: that file is done
	std::size_t left = 0;

	void opened(http::WebSocket &socket) override
	{
		ws = &socket;
		ws->max_message = max_payload + 4;
	}

	void received(http::WebSocket &, std::string_view data, bool binary) override
	{
		if (ws->closing()) return;
		if (!binary) return begin(data);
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
		} list;
		if (!ids.empty() || !json::read_bounded(list, text) || list.files.empty())
			return ws->close(1002, "invalid file list");
		auto *s = session();
		if (!s || !s->can_receive_files()) return ws->close(ended_code, "unavailable");
		std::vector<File> files;
		for (auto &f : list.files) files.push_back({std::move(f.name), f.size});
		ids = s->send_files(files);
		if (ids.empty()) return ws->close(ended_code, "invalid");
		left = ids.size();
		for (auto id : ids) file_pages[id] = this;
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

	void closed(http::WebSocket &) override
	{
		auto *s = session();
		for (auto id : std::exchange(ids, {})) {
			if (!id) continue;
			file_pages.erase(id);
			if (s) s->cancel_file(id);
		}
	}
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
	const char *name = status == FileStatus::ok ? "ok" : status == FileStatus::cancelled ? "cancelled" : "failed";
	page->ws->send(http::make_message(std::format(R"({{"type":"done","file":{},"status":"{}","path":{}}})", *index, name,
	                                              api::quote(path)), false));
	if (--page->left == 0) page->ws->close(1000, "done");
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

std::string status_json()
{
	auto *s = session();
	const char *paste = "";
	if (s && s->can_write_clipboard())
		paste = s->system() == System::macos ? "meta+v" : s->primary_selection() ? "shift+insert" : "ctrl+v";
	return std::format(R"({{"connected":{},"system":"{}","read":{},"paste":"{}","files":{},"terminal":{}}})", s != nullptr,
	                   system_name(s ? s->system() : System::unknown), s && s->can_read_clipboard(), paste,
	                   s && s->can_receive_files(), s && s->can_open_terminal());
}

void add_routes(http::Router &router)
{
	const std::string base = "/api/vm/computer-agent";
	router.add("GET", base, auth::guarded([](http::Request &, http::Response &res) { api::send(res, 0, "success", state_json()); }));
	router.add("PUT", base, auth::guarded(change_settings, auth::Guard{{"admin"}}));
	router.add("POST", base + "/remove", auth::guarded(remove_agent, auth::Guard{{"admin"}}));
	router.add("POST", base + "/clipboard/read", auth::guarded(read_clipboard));
	router.add("POST", base + "/clipboard/write", auth::guarded(write_clipboard));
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
