#pragma once

// The log of the managed computer (docs/COMPUTER-LOG.md): what it sends read into records, and the records kept in RAM.
// The computer is not trusted: its text is cleaned here, before anything keeps or shows it.

#include "system/log_store.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nkos::system::computer_log {

using Clock = std::chrono::steady_clock;

inline constexpr std::size_t log_bytes = 2 * 1024 * 1024;
inline constexpr std::size_t max_text = 8 * 1024;

struct Record {
	std::int64_t received = 0;  // ms, the NanoKVM's clock
	int level = -1;             // 0 (emergency) to 7 (debug) as in syslog; -1: the sender did not say
	std::string via;            // "syslog", "netconsole" or "agent"
	std::string from;           // the sender's address; the agent has none
	std::string time;           // the computer's time as it was sent: a date, or the kernel's seconds since its start
	std::string host, source;   // the computer's name and the program, as sent
	std::string code;           // the event's number in Windows
	std::string text;
	bool cut = false;           // the text was longer
	std::uint32_t skipped = 0;  // no text: so many messages of this sender were dropped here
	bool is_new = false;        // of the agent: written after the first question to it; not kept in the log
};

// A datagram: syslog (RFC 5424, RFC 3164 and what rsyslog, journald's forwarders and BusyBox make of it), netconsole's
// extended format, or plain text, which is what netconsole sends otherwise. None when there is no text in it.
std::optional<Record> parse(std::string_view datagram);

// What the agent on the computer sends for one request. Its cursor is the place in the computer's own log after which it
// goes on; only the agent can read it.
struct Batch {
	std::string after, cursor;  // of the request that it answers, and for the next one; the same when there is nothing new
	std::string state;          // "", "limited": the user may not read the whole log, or "unavailable"
	std::uint32_t skipped = 0;  // the computer wrote more than could be sent: so many older ones were left out
	std::vector<Record> entries;
};
inline constexpr std::size_t max_batch = 300;
// {"after","cursor","state","skipped","entries":[{"t","l","s","h","c","m","x","n"}]} of NanoKVM OS Agent and of the sensors
// agent for Windows.
std::optional<Batch> parse_batch(std::string_view json);
// The same as the sensors agent for Linux sends it, which is a shell script: a line with {"after","state","skipped"}, then
// lines of "journalctl -o json".
std::optional<Batch> parse_journal(std::string_view lines);
bool valid_cursor(std::string_view cursor);

// Netconsole sends a long message in several datagrams ("ncfrag=offset/total" in the header).
class Fragments {
public:
	// The messages that are whole now: the datagram itself when it is no fragment.
	std::vector<std::string> add(const std::string &from, std::string_view datagram, Clock::time_point now);
	// What waited two seconds for the rest: a computer that crashed sends no more.
	std::vector<std::pair<std::string, std::string>> expired(Clock::time_point now);
	bool waiting() const { return !pending.empty(); }

private:
	struct Message {
		std::string head, body;  // the header without the fragment's place
		std::size_t total = 0;
		Clock::time_point at;
	};
	std::map<std::string, Message> pending;
};

// 200 messages a second from each sender, and 2000 at once: a crash writes much in a moment.
class Limiter {
public:
	// Whether the message may pass; skipped: how many before it did not.
	bool pass(const std::string &from, Clock::time_point now, std::uint32_t &skipped);
	// The senders with dropped messages that no later one has reported, once they are quiet.
	std::vector<std::pair<std::string, std::uint32_t>> dropped(Clock::time_point now);
	bool waiting() const;

private:
	struct Sender {
		double tokens = 0;
		std::uint32_t skipped = 0;
		Clock::time_point at;
	};
	std::map<std::string, Sender> senders;
};

// One record as a line of the log.
std::string to_line(const Record &record);
std::optional<Record> from_line(std::string_view line);

struct Query {
	std::optional<std::uint64_t> before, after;  // positions in the log; neither: its end
	std::size_t limit = 500;
	int level = 7;  // records up to this level, and those without one
	std::string source, text;
	bool masked = false;  // what masked_text hides is not searched: an answer would tell of it
};
struct Entry {
	std::uint64_t position = 0;
	Record record;
};
struct Page {
	std::uint64_t begin = 0, end = 0;  // ask for what is older with before=begin, newer with after=end
	bool more = false;                 // there is more in the asked direction
	std::vector<Entry> entries;        // oldest first
};
// The newest records before or after a position that match.
Page select(const logs::Store &store, const Query &query);
// The same of lines, the first of which is at the position from.
Page select(std::string_view lines, std::uint64_t from, const Query &query);
// The position of the first of these lines that came after a time.
std::uint64_t position_after(std::string_view lines, std::uint64_t from, std::int64_t ms);

// A record as a line of text for a file.
std::string to_text(const Record &record);
const char *level_name(int level);
// The newest entries of a page that fit into so many bytes, with those hidden that may hold a secret. The page then begins
// with the first of them.
std::string masked_text(Page &page, std::size_t most);

// Case folded for a search: Latin, Greek and Cyrillic letters.
std::string folded(std::string_view text);

struct Settings {
	// Or "agent": the computer's own log through the agent there; "network": syslog and netconsole; "both".
	std::string mode = "off";
	int level = 4;             // the least important level that is kept
	int port = 514;
	std::vector<std::string> senders;  // addresses and networks; nobody else is heard
	bool usb = false;          // the computer on the USB network, whatever its address
	bool save = false;         // the log is saved when the computer crashes
};
bool listens(const Settings &settings);
bool asks_agent(const Settings &settings);
// "" or what is wrong.
std::string check(const Settings &settings);
bool allowed(const Settings &settings, const std::string &address, bool usb);

} // namespace nkos::system::computer_log
