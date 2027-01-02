#include "usb/agent_session.hpp"

#include "common/json_read.hpp"
#include "common/text.hpp"

#include <openssl/evp.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <utility>

namespace nkos::usb::agent {

namespace {

constexpr std::size_t envelope_size = 8, hello_size = 52, max_clipboard_requests = 8;
constexpr std::size_t terminal_window = 128 << 10, credit_step = 16 << 10, max_chunk = max_payload - 12;
// Bytes left from the session before may precede session.hello.
constexpr std::size_t max_search = 8 << 20;
constexpr std::uint64_t max_video_frame = 8 << 20;
constexpr std::uint16_t video_frame = 5;
constexpr Session::Millis handshake_ms = 15000, silence_ms = 15000, clipboard_ms = 2000, open_ms = 5000,
                          transfer_ms = 30000, look_ms = 10000;
constexpr std::size_t content_window = 512 << 10;

std::uint64_t number(std::string_view p, std::size_t at, std::size_t size)
{
	std::uint64_t v = 0;
	for (std::size_t i = size; i-- > 0;) v = v << 8 | static_cast<unsigned char>(p[at + i]);
	return v;
}
std::uint32_t u32(std::string_view p, std::size_t at) { return static_cast<std::uint32_t>(number(p, at, 4)); }
std::uint8_t u8(std::string_view p, std::size_t at) { return static_cast<std::uint8_t>(p[at]); }

void put(std::string &out, std::uint64_t v, std::size_t size)
{
	for (std::size_t i = 0; i < size; i++) out += static_cast<char>(v >> 8 * i);
}

std::string id_payload(std::uint32_t id)
{
	std::string p;
	put(p, id, 4);
	return p;
}

using Pkey = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;

Pkey private_key(std::string_view seed)
{
	return {EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, nullptr, reinterpret_cast<const unsigned char *>(seed.data()),
	                                     seed.size()),
	        EVP_PKEY_free};
}

struct Info {
	std::string version;
	std::vector<std::string> displays;
	bool nanokvm_agent = false, nanokvm_remove = false, nanokvm_exchange = false, nanokvm_logs = false;
};

// As the agent writes it (services/exchange.rs).
struct Described {
	int status = -1;
	std::string kind, text, name, access;
	std::uint32_t offer = 0;
	std::optional<std::uint64_t> size, total;
	std::uint64_t count = 0;
	std::vector<std::string> names;
	bool truncated = false;
};

} // namespace

// ---------------------------------------------------------------------------------------------------------------
// The key

std::optional<Key> Key::from_seed(std::string_view seed)
{
	if (seed.size() != seed_size) return std::nullopt;
	auto pkey = private_key(seed);
	Key key;
	key.seed_ = seed;
	key.public_.resize(32);
	std::size_t n = key.public_.size();
	if (!pkey || EVP_PKEY_get_raw_public_key(pkey.get(), reinterpret_cast<unsigned char *>(key.public_.data()), &n) != 1 ||
	    n != 32)
		return std::nullopt;
	return key;
}

std::string Key::sign(std::string_view message) const
{
	auto pkey = private_key(seed_);
	std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
	std::string out(64, '\0');
	std::size_t n = out.size();
	if (!pkey || !ctx || EVP_DigestSignInit(ctx.get(), nullptr, nullptr, nullptr, pkey.get()) != 1 ||
	    EVP_DigestSign(ctx.get(), reinterpret_cast<unsigned char *>(out.data()), &n,
	                   reinterpret_cast<const unsigned char *>(message.data()), message.size()) != 1 ||
	    n != 64)
		return {};
	return out;
}

std::string Key::fingerprint() const
{
	unsigned char digest[32];
	EVP_Digest(public_.data(), public_.size(), digest, nullptr, EVP_sha256(), nullptr);
	static constexpr char hex[] = "0123456789ABCDEF";
	std::string out;
	for (int i = 0; i < 8; i++) {
		if (i) out += ':';
		out += hex[digest[i] >> 4];
		out += hex[digest[i] & 15];
	}
	return out;
}

bool valid_file_name(std::string_view name)
{
	if (name.empty() || name.size() > 1024 || name == "." || name == ".." || !text::valid_utf8(name)) return false;
	return std::ranges::none_of(name, [](char c) {
		auto u = static_cast<unsigned char>(c);
		return c == '/' || c == '\\' || u < 0x20 || u == 0x7f;
	});
}

bool valid_batch_key(std::string_view key)
{
	return key.size() >= 8 && key.size() <= 64 && std::ranges::all_of(key, [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
	});
}

// ---------------------------------------------------------------------------------------------------------------
// The session

Session::Session(std::string token, Key key, Settings settings, Hooks hooks, Millis now)
    : token_(std::move(token)), key_(std::move(key)), settings_(settings), hooks_(std::move(hooks)), started_(now),
      heard_(now), now_(now), progress_(now)
{
}

void Session::send(std::uint16_t service, std::uint16_t kind, std::string_view payload)
{
	if (over_) return;
	std::string message;
	message.reserve(envelope_size + payload.size());
	put(message, service, 2);
	put(message, kind, 2);
	put(message, payload.size(), 4);
	message += payload;
	hooks_.send(std::move(message));
}

void Session::end(std::string reason)
{
	if (over_) return;
	over_ = true;
	open_ = connected_ = false;
	if (removal_ == Removal::started) removal_ = Removal::unconfirmed;
	reason_ = std::move(reason);
	input_.clear();
	drop_clipboard();
	drop_terminals();
	drop_files(FileStatus::lost);
	drop_exchange();
	hooks_.changed();
}

// The computer may still send what it had for the session before: the new one starts at a whole session.hello with
// this session's token.
bool Session::find_hello(Millis now)
{
	std::string start;
	put(start, session, 2);
	put(start, 1, 2);
	put(start, hello_size, 4);
	put(start, 5, 2);
	auto at = input_.find(start);
	while (at != std::string::npos) {
		if (input_.size() - at < envelope_size + hello_size) break;
		if (input_.compare(at + envelope_size + 4, token_size, token_) == 0) {
			std::string hello = input_.substr(at + envelope_size, hello_size);
			input_.erase(0, at + envelope_size + hello_size);
			std::string ready;
			put(ready, 5, 2);
			put(ready, 0, 2);
			ready += token_ + key_.public_key();
			std::string signature = key_.sign("IP-KVM OS Services session.ready v5" + hello + ready);
			if (signature.empty()) {
				end("cannot sign");
				return false;
			}
			send(session, 2, ready + signature);
			open_ = true;
			heard_ = now;
			send_config();
			return true;
		}
		at = input_.find(start, at + 1);
	}
	// Keep what may be the beginning of the message.
	std::size_t keep = at != std::string::npos ? input_.size() - at : std::min(input_.size(), start.size() - 1);
	searched_ += input_.size() - keep;
	input_.erase(0, input_.size() - keep);
	if (searched_ > max_search) end("no session.hello");
	return false;
}

bool Session::receive(std::string_view data, Millis now)
{
	now_ = now;
	while (!data.empty() && !over_) {
		if (skip_) {
			auto n = std::min<std::uint64_t>(skip_, data.size());
			skip_ -= n;
			data.remove_prefix(n);
			heard_ = now;
			continue;
		}
		input_ += data;
		data = {};
		if (!open_ && !find_hello(now)) return !over_;
		std::size_t at = 0;
		while (!over_ && input_.size() - at >= envelope_size) {
			std::string_view rest = std::string_view(input_).substr(at);
			auto service = static_cast<std::uint16_t>(number(rest, 0, 2)), kind = static_cast<std::uint16_t>(number(rest, 2, 2));
			std::uint64_t size = number(rest, 4, 4);
			bool frame = service == video && kind == video_frame;
			if (size > (frame ? max_video_frame : max_payload)) {
				end("a message is too long");
				break;
			}
			// Nothing asked for a picture; and a service or kind of a later version is passed over.
			if (frame || (service > file && service != sensors && service != program && service != exchange && service != logs)) {
				at += envelope_size;
				auto here = std::min<std::uint64_t>(size, input_.size() - at);
				at += here;
				skip_ = size - here;
				heard_ = now;
				continue;
			}
			if (rest.size() < envelope_size + size) break;
			heard_ = now;
			std::string payload(rest.substr(envelope_size, size));
			at += envelope_size + size;
			if (!message(service, kind, payload, now) && !over_) {
				if (service == session) end("a bad session message");
				else if (service == clipboard) clipboard_flags_ = 0, drop_clipboard();
				else if (service == terminal) terminal_registered_ = false, drop_terminals();
				else if (service == file) files_registered_ = false, drop_files();
				else if (service == exchange) exchange_ = false, drop_exchange();
				hooks_.changed();
			}
		}
		if (!over_) input_.erase(0, at);
	}
	return !over_;
}

bool Session::tick(Millis now)
{
	now_ = now;
	if (over_) return false;
	if (!open_) {
		if (now - started_ > handshake_ms) end("no session.hello");
		return !over_;
	}
	if (now - heard_ > silence_ms) {
		end("silent");
		return false;
	}
	std::vector<std::uint32_t> late;
	for (auto &[id, r] : requests_)
		if (now - r.asked > clipboard_ms) late.push_back(id);
	for (auto id : late) {
		auto r = std::move(requests_.at(id));
		requests_.erase(id);
		if (r.read) r.read(ClipboardStatus::failed, {}, false);
		if (r.write) r.write(ClipboardStatus::failed);
	}
	late.clear();
	for (auto &[id, l] : looks_)
		if (now - l.asked > look_ms) late.push_back(id);
	for (auto id : late) {
		auto done = std::move(looks_.at(id).done);
		looks_.erase(id);
		done({});
	}
	late.clear();
	for (auto &[id, t] : terminals_)
		if (!t.opened && now - t.asked > open_ms) late.push_back(id);
	for (auto id : late) {
		send(terminal, 7, id_payload(id));
		end_terminal(id, "failed");
	}
	if (!transfers_.empty() && now - progress_ > transfer_ms) {
		late.clear();
		for (auto &[id, t] : transfers_) late.push_back(id);
		for (auto id : late) cancel_file(id);
		drop_files();
	}
	return !over_;
}

bool Session::message(std::uint16_t service, std::uint16_t kind, std::string_view p, Millis)
{
	switch (service) {
	case session: return session_message(kind, p);
	case clipboard: return clipboard_message(kind, p);
	case terminal: return terminal_message(kind, p);
	case file: return file_message(kind, p);
	case sensors:
		if (kind == 1 && settings_.sensors) hooks_.sensors_report(p);
		return true;
	case exchange: return exchange_message(kind, p);
	case logs:
		// One answer for a question.
		if (kind == 2 && std::exchange(logs_asked_, false)) hooks_.logs_batch(p);
		return true;
	case program:
		if (kind != 2) return true;
		if (p.size() != 1 || u8(p, 0) < 1 || u8(p, 0) > 4) return false;
		if (removal_ == Removal::none) return true;  // nobody asked for it
		removal_ = static_cast<Removal>(u8(p, 0));
		hooks_.changed();
		return true;
	case video:
		// The computer waits for the wanted state: off, with a size, which the message needs all the same.
		if (kind == 1 && p != std::string(16, '\0')) {
			std::string config(4, '\0');
			put(config, 1920, 4);
			put(config, 1080, 4);
			put(config, 0, 8);
			send(video, 3, config);
		}
		registered();
		return true;
	}
	return true;
}

// Only a computer whose user approved the KVM gets as far as registering a service.
void Session::registered()
{
	if (connected_) return;
	connected_ = true;
	hooks_.changed();
}

bool Session::session_message(std::uint16_t kind, std::string_view p)
{
	switch (kind) {
	case 1: return false;  // a second session.hello
	case 3: return p.empty();
	case 4:
		if (p.size() != 1 || u8(p, 0) > 3 || u8(p, 0) == 1) return false;
		refused_ = u8(p, 0) == 3;
		end(refused_ ? "not approved" : "closed");
		return true;
	case 6: {
		Info info;
		if (!json::read_bounded(info, p) || info.version.empty() || info.version.size() > 64 ||
		    !text::valid_utf8(info.version) || info.displays.size() > 64)
			return false;
		registered();
		if (info.version != version_ || info.nanokvm_agent != ours_ || info.nanokvm_remove != removable_ ||
		    info.nanokvm_exchange != exchange_ || info.nanokvm_logs != logs_) {
			version_ = info.version;
			ours_ = info.nanokvm_agent;
			removable_ = info.nanokvm_remove;
			exchange_ = info.nanokvm_exchange;
			const bool could = std::exchange(logs_, info.nanokvm_logs);
			if (logs_ && !could && logs_request_) read_logs(logs_request_);
			hooks_.changed();
		}
		return true;
	}
	default: return true;
	}
}

void Session::send_config()
{
	auto b = [](bool v) { return v ? "true" : "false"; };
	send(session, 5, std::string(R"({"terminal_enabled":)") + b(settings_.terminal) + R"(,"files_enabled":)" +
	                     b(settings_.files) + R"(,"nanokvm_sensors":)" + b(settings_.sensors) +
	                     R"(,"capture_display":"","clipboard_primary":true})");
}

void Session::read_logs(std::optional<std::string> request)
{
	// The reader remains active between a batch and the next question.
	const bool reading = logs_request_.has_value();
	logs_request_ = std::move(request);
	if (over_ || !logs_) return;
	if (logs_request_) send(logs, 1, *logs_request_);
	else if (reading) send(logs, 3, {});
	logs_asked_ = logs_request_.has_value();
}

bool Session::remove_agent()
{
	if (over_ || !connected_ || !removable_) return false;
	if (removal_ != Removal::started) removal_ = Removal::asked;
	send(program, 1, {});
	hooks_.changed();
	return true;
}

void Session::apply(const Settings &settings)
{
	if (settings == settings_) return;
	bool clipboard_changed = settings.clipboard != settings_.clipboard;
	settings_ = settings;
	if (!open_) return;
	send_config();
	if (clipboard_changed && clipboard_flags_) send(clipboard, 7, std::string(1, static_cast<char>(settings_.clipboard)));
	if (!settings_.clipboard) drop_clipboard(), drop_exchange();
	// The computer ends its shells and transfers itself and says so; what is open here ends now.
	if (!settings_.terminal) drop_terminals();
	if (!settings_.files) drop_files();
	hooks_.changed();
}

// ---------------------------------------------------------------------------------------------------------------
// Clipboard

bool Session::clipboard_message(std::uint16_t kind, std::string_view p)
{
	switch (kind) {
	case 1: {
		if (p.size() != 8) return false;
		std::uint32_t flags = u32(p, 0);
		if (flags > 7 || (flags & 6) == 4 || u8(p, 4) > 3 || number(p, 5, 3) != 0) return false;
		clipboard_flags_ = flags;
		system_ = static_cast<System>(u8(p, 4));
		if (!flags) drop_clipboard();
		send(clipboard, 7, std::string(1, static_cast<char>(settings_.clipboard)));
		connected_ = true;
		hooks_.changed();
		return true;
	}
	case 3: {
		if (p.size() < 8 || u8(p, 4) > 4 || u8(p, 5) > 1 || number(p, 6, 2) != 0) return false;
		auto status = static_cast<ClipboardStatus>(u8(p, 4));
		auto content = p.substr(8);
		if ((status != ClipboardStatus::ok && !content.empty()) || !text::valid_utf8(content)) return false;
		auto it = requests_.find(u32(p, 0));
		if (it == requests_.end()) return true;  // late
		if (!it->second.read) return false;
		auto done = std::move(it->second.read);
		requests_.erase(it);
		done(status, std::string(content), u8(p, 5) == 1);
		return true;
	}
	case 5: {
		if (p.size() != 5 || u8(p, 4) > 4) return false;
		auto it = requests_.find(u32(p, 0));
		if (it == requests_.end()) return true;
		if (!it->second.write) return false;
		auto done = std::move(it->second.write);
		requests_.erase(it);
		done(static_cast<ClipboardStatus>(u8(p, 4)));
		return true;
	}
	case 2:
	case 4:
	case 7: return false;  // the KVM's own
	default: return true;
	}
}

void Session::read_clipboard(ClipboardRead done)
{
	if (over_ || !can_read_clipboard()) return done(ClipboardStatus::unsupported, {}, false);
	if (requests_.size() >= max_clipboard_requests) return done(ClipboardStatus::failed, {}, false);
	auto id = next_id();
	requests_[id] = {now_, std::move(done), {}};
	send(clipboard, 2, id_payload(id));
}

void Session::write_clipboard(std::string_view content, ClipboardWrite done)
{
	if (over_ || !can_write_clipboard()) return done(ClipboardStatus::unsupported);
	if (requests_.size() >= max_clipboard_requests || content.size() > max_clipboard_text || !text::valid_utf8(content))
		return done(ClipboardStatus::failed);
	auto id = next_id();
	requests_[id] = {now_, {}, std::move(done)};
	send(clipboard, 4, id_payload(id) + std::string(content));
}

void Session::drop_clipboard()
{
	for (auto &[id, r] : std::exchange(requests_, {})) {
		if (r.read) r.read(ClipboardStatus::unsupported, {}, false);
		if (r.write) r.write(ClipboardStatus::unsupported);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Terminal

bool Session::terminal_message(std::uint16_t kind, std::string_view p)
{
	if (kind == 1) {
		if (p.size() != 4 || u32(p, 0) > 1) return false;
		terminal_registered_ = u32(p, 0) == 1;
		if (!terminal_registered_) drop_terminals();
		connected_ = true;
		hooks_.changed();
		return true;
	}
	if (kind == 2 || kind == 4 || kind == 6 || kind == 7 || kind == 9) return false;
	if (kind != 3 && kind != 5 && kind != 8) return true;
	if (p.size() < 5 || u32(p, 0) == 0 || (kind != 5 && p.size() != 5)) return false;
	auto id = u32(p, 0);
	auto it = terminals_.find(id);
	auto status = u8(p, 4);
	if (kind != 5 && status > (kind == 3 ? 3 : 2)) return false;
	if (it == terminals_.end()) return true;  // it ended while the message was on its way
	auto &t = it->second;
	if (kind == 5) {
		auto data = p.substr(4);
		t.outstanding += static_cast<std::uint32_t>(data.size());
		if (t.outstanding > terminal_window) return false;
		hooks_.terminal_output(id, data);
	} else if (kind == 3) {
		static constexpr const char *refusals[] = {"", "unsupported", "busy", "failed"};
		if (status == 0) t.opened = true;
		else end_terminal(id, refusals[status]);
	} else {
		static constexpr const char *reasons[] = {"exited", "closed", "lost"};
		end_terminal(id, reasons[status]);
	}
	return true;
}

std::uint32_t Session::open_terminal()
{
	if (over_ || !can_open_terminal() || terminals_.size() >= max_terminals) return 0;
	auto id = next_id();
	terminals_[id] = {.asked = now_};
	send(terminal, 2, id_payload(id) + std::string(4, '\0'));
	return id;
}

void Session::terminal_input(std::uint32_t id, std::string_view data)
{
	if (!terminals_.contains(id)) return;
	for (; !data.empty(); data.remove_prefix(std::min(data.size(), max_payload - 4)))
		send(terminal, 4, id_payload(id) + std::string(data.substr(0, max_payload - 4)));
}

void Session::resize_terminal(std::uint32_t id, unsigned rows, unsigned cols)
{
	auto it = terminals_.find(id);
	if (it == terminals_.end() || !rows || !cols || rows > 0xffff || cols > 0xffff) return;
	auto &t = it->second;
	if (t.rows == rows && t.cols == cols) return;
	t.rows = rows;
	t.cols = cols;
	std::string p = id_payload(id);
	put(p, rows, 2);
	put(p, cols, 2);
	send(terminal, 6, p);
}

void Session::terminal_taken(std::uint32_t id, std::size_t bytes)
{
	auto it = terminals_.find(id);
	if (it == terminals_.end()) return;
	auto &t = it->second;
	t.unreturned += bytes;
	if (t.unreturned < credit_step) return;
	std::string p = id_payload(id);
	put(p, t.unreturned, 4);
	t.outstanding -= static_cast<std::uint32_t>(std::min<std::size_t>(t.outstanding, t.unreturned));
	t.unreturned = 0;
	send(terminal, 9, p);
}

void Session::close_terminal(std::uint32_t id)
{
	if (!terminals_.erase(id)) return;
	send(terminal, 7, id_payload(id));
}

void Session::end_terminal(std::uint32_t id, std::string_view reason)
{
	if (terminals_.erase(id)) hooks_.terminal_ended(id, reason);
}

void Session::drop_terminals()
{
	for (auto &[id, t] : std::exchange(terminals_, {})) hooks_.terminal_ended(id, "lost");
}

// ---------------------------------------------------------------------------------------------------------------
// Files

bool Session::file_message(std::uint16_t kind, std::string_view p)
{
	if (kind == 1) {
		if (p.size() != 4 || u32(p, 0) > 1) return false;
		files_registered_ = u32(p, 0) == 1;
		if (!files_registered_) drop_files();
		connected_ = true;
		hooks_.changed();
		return true;
	}
	if (kind == 2 || kind == 4 || kind == 7) return false;
	if (kind != 3 && kind != 5 && kind != 6) return true;
	if (kind == 6 ? p.size() < 8 || u8(p, 4) > 2 || number(p, 5, 3) != 0 : p.size() != 8) return false;
	auto id = u32(p, 0);
	auto it = transfers_.find(id);
	if (it == transfers_.end()) return true;
	auto &t = it->second;
	progress_ = now_;
	if (kind == 6) {
		auto status = static_cast<FileStatus>(u8(p, 4));
		auto path = p.substr(8);
		if ((status != FileStatus::ok && !path.empty()) || !text::valid_utf8(path)) return false;
		if (status == FileStatus::ok && t.sent != t.size) return false;
		end_file(id, status, path);
		return true;
	}
	if (t.ready != (kind == 5)) return false;
	t.ready = true;
	t.allowed += u32(p, 4);
	if (!t.cancelled) hooks_.file_credit(id, u32(p, 4));
	return true;
}

std::vector<std::uint32_t> Session::send_files(const std::vector<File> &files, const std::optional<Batch> &batch)
{
	if (over_ || !can_receive_files() || files.empty() || files.size() > max_files) return {};
	if (batch && (!can_exchange() || !valid_batch_key(batch->key))) return {};
	std::string p;
	put(p, files.size(), 4);
	std::vector<std::uint32_t> ids;
	for (auto &f : files) {
		if (!valid_file_name(f.name)) return {};
		ids.push_back(next_id());
		put(p, ids.back(), 4);
		put(p, f.size, 8);
		put(p, f.name.size(), 2);
		p += f.name;
	}
	if (p.size() > max_payload) return {};
	if (batch) {
		static constexpr const char *targets[] = {"downloads", "files", "text"};
		send(exchange, 17, std::string(R"({"id":)") + std::to_string(ids[0]) + R"(,"key":")" + batch->key + R"(","target":")" +
		                       targets[static_cast<int>(batch->target)] + R"("})");
	}
	if (transfers_.empty()) progress_ = now_;
	for (std::size_t i = 0; i < files.size(); i++) transfers_[ids[i]] = {.size = files[i].size};
	send(file, 2, p);
	return ids;
}

bool Session::file_data(std::uint32_t id, std::string_view data)
{
	auto it = transfers_.find(id);
	if (it == transfers_.end() || it->second.cancelled) return true;  // it has ended; its last bytes were on their way
	auto &t = it->second;
	if (data.size() > t.allowed - t.sent || data.size() > t.size - t.sent) {
		cancel_file(id);
		return false;
	}
	progress_ = now_;
	while (!data.empty()) {
		auto part = data.substr(0, max_chunk);
		std::string p = id_payload(id);
		put(p, t.sent, 8);
		p += part;
		t.sent += part.size();
		data.remove_prefix(part.size());
		send(file, 4, p);
	}
	return true;
}

// The computer answers with file.done.
void Session::cancel_file(std::uint32_t id, bool keep)
{
	auto it = transfers_.find(id);
	if (it == transfers_.end() || it->second.cancelled) return;
	it->second.cancelled = true;
	if (keep && can_exchange()) send(exchange, 21, id_payload(id));
	else send(file, 7, id_payload(id));
}

void Session::end_file(std::uint32_t id, FileStatus status, std::string_view path)
{
	if (transfers_.erase(id)) hooks_.file_done(id, status, path);
}

void Session::drop_files(FileStatus status)
{
	for (auto &[id, t] : std::exchange(transfers_, {})) hooks_.file_done(id, status, {});
}

// ---------------------------------------------------------------------------------------------------------------
// The exchange: files and long texts for the clipboard, and what is copied there

bool Session::exchange_message(std::uint16_t kind, std::string_view p)
{
	if (!can_exchange()) return true;
	switch (kind) {
	case 1:
		if (!p.empty()) return false;
		hooks_.copied();
		return true;
	case 2: return read_content(p);
	case 3: {
		if (p.size() != 12) return false;
		auto it = transfers_.find(u32(p, 0));
		if (it == transfers_.end()) return true;
		auto &t = it->second;
		auto offset = number(p, 4, 8);
		if (t.ready || offset > t.size) return false;
		progress_ = now_;
		t.sent = t.allowed = offset;
		if (!t.cancelled) hooks_.file_resumed(it->first, offset);
		return true;
	}
	case 4:
		if (p.size() != 5 || u8(p, 4) > 2) return false;
		hooks_.files_placed(u32(p, 0), static_cast<Placed>(u8(p, 4)));
		return true;
	case 5: {
		if (p.size() < 5) return false;
		auto it = contents_.find(u32(p, 0));
		if (it == contents_.end()) return true;  // closed while the message was on its way
		auto data = p.substr(4);
		if (data.size() > it->second.window) return false;
		it->second.window -= data.size();
		it->second.started = true;
		hooks_.content_data(it->first, data);
		return true;
	}
	case 6:
		if (p.size() != 5 || u8(p, 4) > 1) return false;
		if (contents_.erase(u32(p, 0))) hooks_.content_ended(u32(p, 0), u8(p, 4) == 1);
		return true;
	case 7: {
		if (p.size() != 28) return false;
		auto it = contents_.find(u32(p, 0));
		if (it == contents_.end()) return true;
		auto offset = number(p, 4, 8), size = number(p, 12, 8);
		if (std::exchange(it->second.started, true) || offset > size || (offset && offset != it->second.offset)) return false;
		hooks_.content_started(it->first, offset, size, number(p, 20, 8));
		return true;
	}
	default: return kind < 16;  // the others are the KVM's own
	}
}

bool Session::read_content(std::string_view p)
{
	Described d;
	if (p.size() < 4 || !text::valid_utf8(p.substr(4)) || !json::read_bounded(d, p.substr(4)) || d.status < 0 || d.status > 4) return false;
	auto it = looks_.find(u32(p, 0));
	if (it == looks_.end()) return true;  // late
	auto done = std::move(it->second.done);
	looks_.erase(it);
	Content c;
	c.status = static_cast<ClipboardStatus>(d.status);
	if (c.status == ClipboardStatus::ok) {
		c.files = d.kind == "files";
		c.truncated = d.truncated;
		c.offer = d.offer;
		c.text = std::move(d.text);
		c.name = std::move(d.name);
		c.size = d.size;
		c.total = d.total;
		c.count = d.count;
		c.names = std::move(d.names);
		if (d.access == "asked" || d.access == "refused") c.access = d.access;
	}
	done(std::move(c));
	return true;
}

void Session::look(Looked done)
{
	Content none;
	none.status = can_exchange() ? ClipboardStatus::failed : ClipboardStatus::unsupported;
	if (over_ || !can_exchange() || looks_.size() >= max_clipboard_requests) return done(none);
	auto id = next_id();
	looks_[id] = {now_, std::move(done)};
	send(exchange, 16, id_payload(id));
}

std::uint32_t Session::open_content(std::uint32_t offer, std::uint64_t offset, std::uint64_t version)
{
	if (over_ || !can_exchange() || contents_.size() >= max_contents) return 0;
	auto id = next_id();
	contents_[id] = {content_window, offset};
	std::string p = id_payload(id);
	put(p, offer, 4);
	put(p, offset, 8);
	put(p, version, 8);
	send(exchange, 18, p);
	send(exchange, 19, id_payload(id) + id_payload(content_window));
	return id;
}

void Session::content_taken(std::uint32_t id, std::size_t bytes)
{
	auto it = contents_.find(id);
	if (it == contents_.end() || !bytes) return;
	it->second.window += bytes;
	send(exchange, 19, id_payload(id) + id_payload(static_cast<std::uint32_t>(bytes)));
}

void Session::close_content(std::uint32_t id)
{
	if (contents_.erase(id)) send(exchange, 20, id_payload(id));
}

void Session::drop_exchange()
{
	for (auto &[id, l] : std::exchange(looks_, {})) {
		Content none;
		none.status = ClipboardStatus::unsupported;
		l.done(std::move(none));
	}
	for (auto &[id, reading] : std::exchange(contents_, {})) hooks_.content_ended(id, false);
}

} // namespace nkos::usb::agent
