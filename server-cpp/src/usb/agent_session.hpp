#pragma once

// One session with NanoKVM OS Agent on the computer: its clipboard, terminal, files and sensors. Bytes in, messages out;
// no files, sockets or clock of its own (usb/agent.cpp has those). The protocol is version 5 of the open IP-KVM OS
// Services protocol (PROTOCOL.md of https://github.com/jetkvm/os-services) with services of ours, such as the sensors:
// docs/COMPUTER-AGENT.md. Another program that speaks it works too, without them.
//
// The computer is not trusted: whatever breaks the framing or the session service ends the session, and a bad
// message of another service switches off that service until it registers again. Video is refused (the picture is
// the capture's); updates and the screen's elements are not asked for.

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::usb::agent {

inline constexpr std::size_t token_size = 16, seed_size = 32;
inline constexpr std::size_t max_payload = 64 << 10;
// What clipboard.set and clipboard.content hold beside their own fields.
inline constexpr std::size_t max_clipboard_text = 65528;
inline constexpr std::size_t max_terminals = 4, max_files = 256;
// A text that goes to the clipboard as a file does.
inline constexpr std::size_t max_long_text = 16 << 20;
inline constexpr std::size_t max_contents = 4;

// The KVM's key pair, from its Ed25519 seed. The computer's user approves the fingerprint.
class Key {
public:
	// Empty when the seed is not seed_size bytes.
	static std::optional<Key> from_seed(std::string_view seed);
	std::string sign(std::string_view message) const;
	const std::string &public_key() const { return public_; }
	std::string fingerprint() const;  // "01:23:45:67:89:AB:CD:EF"

private:
	std::string seed_, public_;
};

struct Settings {
	bool clipboard = true, files = true, terminal = false;
	bool sensors = false;  // the computer's sensors come through the agent
	bool operator==(const Settings &) const = default;
};

enum class System { unknown = 0, windows = 1, macos = 2, linux_os = 3 };
enum class ClipboardStatus { ok = 0, unsupported = 1, empty = 2, denied = 3, failed = 4 };
// lost: the connection ended. The computer keeps what it has of a file with a key.
enum class FileStatus { ok = 0, failed = 1, cancelled = 2, lost = 3 };
// Whether files for the clipboard are in it. no_space: the computer's disk has no room for them.
enum class Placed { ok = 0, failed = 1, no_space = 2 };
// How far the agent's removal from the computer is. unconfirmed: it had started when the session ended. The removal
// stops the agent before it is done, and a cable that is pulled out ends the session too, so nothing says that it is.
enum class Removal { none = 0, started = 1, asked = 2, declined = 3, failed = 4, unconfirmed = 5 };

struct File {
	std::string name;
	std::uint64_t size = 0;
};

// What files are for, and the key under which the computer finds what it has of them: after a break of the
// connection it takes only the rest.
struct Batch {
	enum class Target { downloads, files, text } target = Target::downloads;
	std::string key;
};

// Whether the key is one that the agent takes: 8 to 64 letters, digits and hyphens.
bool valid_batch_key(std::string_view key);

// What the computer's clipboard holds. A file, an archive of several, or a long text is read as the offer.
struct Content {
	ClipboardStatus status = ClipboardStatus::failed;
	bool files = false, truncated = false;
	std::uint32_t offer = 0;              // 0: the text is here
	std::string text, name;
	std::optional<std::uint64_t> size;    // the offer's bytes, unless it is an archive
	std::optional<std::uint64_t> total;   // the files' bytes, unless they are too many to count
	std::uint64_t count = 0;
	std::vector<std::string> names;       // the first of them
	std::string access;                   // asked or refused: what keeps the agent from reading them
};

// Whether a file may be sent under this name: one path component without control characters, valid UTF-8.
bool valid_file_name(std::string_view name);

class Session {
public:
	using Millis = std::int64_t;  // a monotonic clock

	struct Hooks {
		std::function<void(std::string)> send;
		// The state below changed.
		std::function<void()> changed = [] {};
		std::function<void(std::uint32_t id, std::string_view data)> terminal_output = [](auto, auto) {};
		// The terminal is gone; reason: closed, exited, busy, unsupported, failed or lost.
		std::function<void(std::uint32_t id, std::string_view reason)> terminal_ended = [](auto, auto) {};
		// The computer takes this many more bytes of the file.
		std::function<void(std::uint32_t id, std::uint64_t bytes)> file_credit = [](auto, auto) {};
		std::function<void(std::uint32_t id, FileStatus, std::string_view path)> file_done = [](auto, auto, auto) {};
		// The computer has this much of the file from before; file_data goes on there.
		std::function<void(std::uint32_t id, std::uint64_t offset)> file_resumed = [](auto, auto) {};
		// The files whose first is id are in the clipboard, or not.
		std::function<void(std::uint32_t id, Placed)> files_placed = [](auto, auto) {};
		// Somebody at the computer copied something.
		std::function<void()> copied = [] {};
		// What an open offer gives: from this byte, 0 when it is not the version that was asked for any more. Not for an
		// archive, whose length nobody knows. version 0: it cannot go on after a break.
		std::function<void(std::uint32_t id, std::uint64_t offset, std::uint64_t size, std::uint64_t version)> content_started =
			[](auto, auto, auto, auto) {};
		// The next bytes of an open offer; it gets more once content_taken returned them.
		std::function<void(std::uint32_t id, std::string_view data)> content_data = [](auto, auto) {};
		std::function<void(std::uint32_t id, bool whole)> content_ended = [](auto, auto) {};
		// A report of the computer's sensors (usb/host_sensors_core.hpp).
		std::function<void(std::string_view json)> sensors_report = [](auto) {};
		// The answer to the last read_logs (system/computer_log_core.hpp).
		std::function<void(std::string_view json)> logs_batch = [](auto) {};
	};

	Session(std::string token, Key key, Settings settings, Hooks hooks, Millis now);

	// Bytes from the computer. False once the session is over: the connection is to be closed.
	bool receive(std::string_view data, Millis now);
	// Call a few times a second. False once the session is over.
	bool tick(Millis now);
	// Fails everything that is open (the connection is gone). Nothing is sent after it.
	void end(std::string reason);
	bool over() const { return over_; }
	const std::string &reason() const { return reason_; }

	void apply(const Settings &settings);

	// The user of the computer let this KVM in: a service is registered.
	bool connected() const { return connected_; }
	// The user has not approved this KVM.
	bool refused() const { return refused_; }
	const std::string &version() const { return version_; }
	// NanoKVM OS Agent, not another program that speaks the protocol.
	bool ours() const { return ours_; }
	// The agent can remove itself from the computer.
	bool removable() const { return removable_; }
	// False when it cannot.
	bool remove_agent();
	Removal removal() const { return removal_; }
	// The agent can read the computer's own log.
	bool can_read_logs() const { return logs_; }
	// Asks for the next part of it, as {"level","after"}; the agent answers once there is some, or after half a minute.
	// None ends the reading. Kept until the agent has said that it can.
	void read_logs(std::optional<std::string> request);
	System system() const { return system_; }
	bool can_read_clipboard() const { return clipboard_flags_ & 1 && settings_.clipboard; }
	bool can_write_clipboard() const { return clipboard_flags_ & 2 && settings_.clipboard; }
	// clipboard.set also fills the primary selection: Shift+Insert pastes it everywhere, a terminal too.
	bool primary_selection() const { return clipboard_flags_ & 4; }
	bool can_open_terminal() const { return terminal_registered_ && settings_.terminal; }
	bool can_receive_files() const { return files_registered_ && settings_.files; }

	using ClipboardRead = std::function<void(ClipboardStatus, std::string text, bool truncated)>;
	using ClipboardWrite = std::function<void(ClipboardStatus)>;
	void read_clipboard(ClipboardRead done);
	void write_clipboard(std::string_view text, ClipboardWrite done);

	// 0 when there can be no terminal now.
	std::uint32_t open_terminal();
	void terminal_input(std::uint32_t id, std::string_view data);
	void resize_terminal(std::uint32_t id, unsigned rows, unsigned cols);
	// The page took this many bytes of the output.
	void terminal_taken(std::uint32_t id, std::size_t bytes);
	void close_terminal(std::uint32_t id);

	// The agent takes files and long texts into the clipboard, and gives what is copied there.
	bool can_exchange() const { return exchange_ && settings_.clipboard; }
	using Looked = std::function<void(Content)>;
	void look(Looked done);
	// Reads an offer, from this byte if it still is this version. 0 when it cannot be read now.
	std::uint32_t open_content(std::uint32_t offer, std::uint64_t offset, std::uint64_t version);
	void content_taken(std::uint32_t id, std::size_t bytes);
	void close_content(std::uint32_t id);

	// The transfer ids of the files, in order; empty when they cannot be sent now.
	std::vector<std::uint32_t> send_files(const std::vector<File> &files, const std::optional<Batch> &batch = {});
	// The next bytes of a file. False when the computer has not offered the room or the file has no such bytes: the
	// transfer is cancelled.
	bool file_data(std::uint32_t id, std::string_view data);
	// keep: the page is gone and may come back, so the computer keeps what it has of a file with a key.
	void cancel_file(std::uint32_t id, bool keep = false);

private:
	enum Service : std::uint16_t { session = 0, video = 1, clipboard = 2, terminal = 3, file = 4, sensors = 0x4e01, program = 0x4e02, exchange = 0x4e03, logs = 0x4e04 };
	struct Terminal {
		Millis asked = 0;
		bool opened = false, closing = false;
		unsigned rows = 0, cols = 0;
		std::size_t unreturned = 0;  // taken by the page, not yet credited
		std::uint32_t outstanding = 0;  // received and not credited: at most the window
	};
	struct Transfer {
		std::uint64_t size = 0, sent = 0, allowed = 0;
		bool ready = false, cancelled = false;
	};
	struct Request {
		Millis asked = 0;
		ClipboardRead read;
		ClipboardWrite write;
	};

	struct Reading {
		std::size_t window = 0;  // bytes the computer may still send
		std::uint64_t offset = 0;
		bool started = false;
	};
	struct Looking {
		Millis asked = 0;
		Looked done;
	};

	bool find_hello(Millis now);
	bool message(std::uint16_t service, std::uint16_t kind, std::string_view p, Millis now);
	bool session_message(std::uint16_t kind, std::string_view p);
	bool clipboard_message(std::uint16_t kind, std::string_view p);
	bool terminal_message(std::uint16_t kind, std::string_view p);
	bool file_message(std::uint16_t kind, std::string_view p);
	bool exchange_message(std::uint16_t kind, std::string_view p);
	bool read_content(std::string_view p);
	void send(std::uint16_t service, std::uint16_t kind, std::string_view payload);
	void send_config();
	void registered();
	void drop_clipboard();
	void drop_terminals();
	void drop_files(FileStatus status = FileStatus::failed);
	void drop_exchange();
	void end_terminal(std::uint32_t id, std::string_view reason);
	void end_file(std::uint32_t id, FileStatus status, std::string_view path);
	std::uint32_t next_id() { return ++last_id_; }

	std::string token_;
	Key key_;
	Settings settings_;
	Hooks hooks_;
	Millis started_, heard_, now_, progress_;
	std::string input_;
	std::size_t searched_ = 0;
	std::uint64_t skip_ = 0;  // the rest of a message nobody wants
	bool open_ = false, over_ = false, connected_ = false, refused_ = false, ours_ = false, removable_ = false, exchange_ = false,
	     logs_ = false, logs_asked_ = false;
	std::optional<std::string> logs_request_;
	Removal removal_ = Removal::none;
	std::string reason_, version_;
	System system_ = System::unknown;
	std::uint32_t clipboard_flags_ = 0, last_id_ = 0;
	bool terminal_registered_ = false, files_registered_ = false;
	std::map<std::uint32_t, Request> requests_;
	std::map<std::uint32_t, Terminal> terminals_;
	std::map<std::uint32_t, Transfer> transfers_;
	std::map<std::uint32_t, Looking> looks_;
	std::map<std::uint32_t, Reading> contents_;
};

} // namespace nkos::usb::agent
