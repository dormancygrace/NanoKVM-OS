#include "system/computer_log_core.hpp"

#include "common/json_read.hpp"
#include "common/text.hpp"
#include "network/util.hpp"
#include "system/log_sanitize.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <ctime>
#include <format>

namespace nkos::system::computer_log {

namespace {

constexpr std::size_t max_name = 128;
constexpr std::size_t max_answer = 1024 * 1024;
constexpr std::size_t max_senders = 16;

bool digit(char c) { return c >= '0' && c <= '9'; }

// The number at the start of s, which is moved past it.
std::optional<std::uint64_t> take_number(std::string_view &s)
{
	std::uint64_t n = 0;
	auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), n);
	if (error != std::errc{}) return std::nullopt;
	s.remove_prefix(static_cast<std::size_t>(end - s.data()));
	return n;
}

bool take(std::string_view &s, char c)
{
	if (s.empty() || s.front() != c) return false;
	s.remove_prefix(1);
	return true;
}

// The word up to the next space, which is taken too.
std::string_view take_word(std::string_view &s)
{
	auto word = s.substr(0, s.find(' '));
	s.remove_prefix(std::min(s.size(), word.size() + 1));
	return word;
}

// At most size bytes, without half a character at the end.
std::string_view head(std::string_view s, std::size_t size)
{
	if (s.size() <= size) return s;
	while (size > 0 && (static_cast<unsigned char>(s[size]) & 0xC0) == 0x80) size--;
	return s.substr(0, size);
}

std::string name(std::string_view s) { return s == "-" ? "" : std::string(head(s, max_name)); }

// "Jan  2 03:04:05 "
bool bsd_time(std::string_view s)
{
	static constexpr std::string_view months = "JanFebMarAprMayJunJulAugSepOctNovDec";
	if (s.size() < 16 || s[3] != ' ' || s[6] != ' ' || s[9] != ':' || s[12] != ':' || s[15] != ' ') return false;
	if (auto month = months.find(s.substr(0, 3)); month == std::string_view::npos || month % 3 != 0) return false;
	for (std::size_t i : {5, 7, 8, 10, 11, 13, 14})
		if (!digit(s[i])) return false;
	return digit(s[4]) || s[4] == ' ';
}

// "2027-01-02T03:04:05..."
bool iso_time(std::string_view s)
{
	static constexpr std::string_view form = "0000-00-00T00:00:00";
	if (s.size() < form.size()) return false;
	for (std::size_t i = 0; i < form.size(); i++)
		if (form[i] == '0' ? !digit(s[i]) : s[i] != form[i]) return false;
	return true;
}

// The kernel's "[   12.345678] " before a message, also with the caller that CONFIG_PRINTK_CALLER adds.
bool take_kernel_time(std::string_view &s, std::string &time)
{
	std::string_view at = s;
	if (!take(at, '[')) return false;
	while (take(at, ' ')) {}
	std::string_view number = at;
	if (!take_number(at) || !take(at, '.') || !take_number(at)) return false;
	number = number.substr(0, number.size() - at.size());
	if (!take(at, ']')) return false;
	if (at.starts_with("[ ") || at.starts_with("[T") || at.starts_with("[C"))
		if (auto end = at.find(']'); end != std::string_view::npos && end < 12) at.remove_prefix(end + 1);
	take(at, ' ');
	time = number;
	s = at;
	return true;
}

// "program[123]: ", "program: "; a tag has no spaces.
bool take_tag(std::string_view &s, std::string &source)
{
	std::size_t end = 0;
	while (end < s.size() && end <= max_name && s[end] != ' ' && s[end] != ':' && s[end] != '[') end++;
	if (end == 0 || end > max_name || end == s.size() || s[end] == ' ') return false;
	std::string_view rest = s.substr(end);
	if (rest.front() == '[') {
		auto close = rest.find(']');
		if (close == std::string_view::npos || close > 32) return false;
		rest.remove_prefix(close + 1);
	}
	if (!take(rest, ':')) return false;
	source = s.substr(0, end);
	take(rest, ' ');
	s = rest;
	return true;
}

// RFC 5424 after the version: TIME HOST APP PROCID MSGID DATA [MESSAGE].
void parse_5424(std::string_view s, Record &r)
{
	auto time = take_word(s), host = take_word(s), app = take_word(s);
	take_word(s);  // the process
	take_word(s);  // the kind of message
	r.time = name(time), r.host = name(host), r.source = name(app);
	std::string_view data = s;
	if (!take(s, '-')) {
		while (take(s, '[')) {
			bool quoted = false;
			for (; !s.empty() && (quoted || s.front() != ']'); s.remove_prefix(1)) {
				if (s.front() == '\\' && quoted && s.size() > 1) s.remove_prefix(1);
				else if (s.front() == '"') quoted = !quoted;
			}
			if (!take(s, ']')) s = {};
		}
	}
	data = data.substr(0, data.size() - s.size());
	take(s, ' ');
	if (s.starts_with("\xEF\xBB\xBF")) s.remove_prefix(3);
	// rsyslog keeps the space that stood after the tag; the kernel's messages keep their own time.
	take(s, ' ');
	std::string uptime;
	if (r.source == "kernel") take_kernel_time(s, uptime);
	// Some send the whole message as data.
	r.text = s.empty() && data != "-" ? data : s;
}

void parse_3164(std::string_view s, Record &r)
{
	if (bsd_time(s)) {
		r.time = s.substr(0, 15);
		s.remove_prefix(16);
	} else if (iso_time(s)) {
		r.time = name(take_word(s));
	} else {
		// A kernel console that says its levels (console_msg_format=syslog), or only a message.
		if (take_kernel_time(s, r.time)) r.source = "kernel";
		r.text = s;
		return;
	}
	// The host may be missing (BusyBox): then the tag is next.
	if (!take_tag(s, r.source)) {
		std::string_view after = s;
		auto host = take_word(after);
		std::string source;
		if (take_tag(after, source)) r.host = name(host), r.source = source, s = after;
	}
	if (r.source == "kernel") {
		std::string uptime;
		take_kernel_time(s, uptime);
	}
	r.text = s;
}

// Netconsole's extended header, that of /dev/kmsg: "[release,]level,sequence,microseconds,flag[,name=value...];".
struct Header {
	std::uint64_t level = 0, microseconds = 0;
	std::string_view fields, fragment;  // the header without the ";", and its ",ncfrag=..."
	std::size_t offset = 0, total = 0;
};
std::optional<Header> header(std::string_view s)
{
	Header h;
	h.fields = s.substr(0, s.find(';'));
	if (h.fields.size() == s.size() || h.fields.size() > 256) return std::nullopt;
	std::string_view at = h.fields;
	// The release is a word with a dot, such as 6.12.0-1-amd64.
	if (auto first = at.substr(0, at.find(',')); first.find('.') != std::string_view::npos)
		at.remove_prefix(std::min(at.size(), first.size() + 1));
	auto level = take_number(at);
	if (!level || !take(at, ',') || !take_number(at) || !take(at, ',')) return std::nullopt;
	auto microseconds = take_number(at);
	if (!microseconds || !take(at, ',') || at.empty()) return std::nullopt;
	h.level = *level, h.microseconds = *microseconds;
	if (auto place = at.find(",ncfrag="); place != std::string_view::npos) {
		std::string_view fragment = at.substr(place);
		fragment = fragment.substr(0, fragment.find(',', 1));
		std::string_view numbers = fragment.substr(8);
		auto offset = take_number(numbers);
		if (offset && take(numbers, '/'))
			if (auto total = take_number(numbers)) h.fragment = fragment, h.offset = *offset, h.total = *total;
	}
	return h;
}

void parse_extended(std::string_view s, const Header &h, Record &r)
{
	s.remove_prefix(h.fields.size() + 1);
	s = s.substr(0, s.find('\n'));  // then the device's properties
	r.via = "netconsole";
	r.source = "kernel";
	r.level = static_cast<int>(h.level & 7);
	r.time = std::format("{}.{:06}", h.microseconds / 1000000, h.microseconds % 1000000);
	// Everything that is not printable ASCII is \xNN.
	for (std::size_t i = 0; i < s.size(); i++) {
		unsigned char byte = 0;
		if (s.substr(i, 2) == "\\x" && i + 4 <= s.size()) {
			auto [end, error] = std::from_chars(s.data() + i + 2, s.data() + i + 4, byte, 16);
			if (error == std::errc{} && end == s.data() + i + 4) {
				r.text += static_cast<char>(byte);
				i += 3;
				continue;
			}
		}
		r.text += s[i];
	}
}

void clean(Record &r)
{
	for (auto *field : {&r.time, &r.host, &r.source, &r.code}) {
		*field = logs::plain_text(*field);
		std::erase_if(*field, [](char c) { return c == '\n' || c == '\t'; });
		*field = head(*field, max_name);
	}
	// What the cleaning takes away is not counted, but it does not have to read 64 KiB for that.
	r.cut = r.text.size() > 4 * max_text;
	std::string text = logs::plain_text(head(r.text, 4 * max_text));
	text.erase(text.find_last_not_of(" \t\n") + 1);
	r.cut = r.cut || text.size() > max_text;
	r.text = head(text, max_text);
}

// A record as it is kept: short names, and nothing for what is not there.
struct Line {
	std::int64_t t = 0;
	std::optional<int> l;
	std::optional<std::string> v, a, c, h, s, e, m;
	std::optional<bool> x;
	std::optional<std::uint32_t> n;
};

} // namespace

std::optional<Record> parse(std::string_view datagram)
{
	while (!datagram.empty() && (datagram.back() == '\0' || datagram.back() == '\n' || datagram.back() == '\r')) datagram.remove_suffix(1);
	Record r;
	std::string_view rest = datagram;
	std::optional<std::uint64_t> priority;
	if (take(rest, '<') && !rest.empty() && digit(rest.front())) priority = take_number(rest);
	if (priority && *priority <= 191 && take(rest, '>')) {
		r.via = "syslog";
		r.level = static_cast<int>(*priority & 7);
		if (rest.starts_with("1 ") && (iso_time(rest.substr(2)) || rest.substr(2).starts_with("- "))) parse_5424(rest.substr(2), r);
		else parse_3164(rest, r);
	} else if (auto h = header(datagram)) {
		parse_extended(datagram, *h, r);
	} else {
		r.via = "netconsole";
		r.source = "kernel";
		take_kernel_time(datagram, r.time);
		r.text = datagram;
	}
	clean(r);
	if (r.text.empty()) return std::nullopt;
	return r;
}

namespace {

// A date in ms as text, in UTC; "" for one that no computer means.
std::string date(std::int64_t ms)
{
	if (ms <= 0 || ms > 253402300799999) return {};
	std::time_t seconds = static_cast<std::time_t>(ms / 1000);
	std::tm t{};
	::gmtime_r(&seconds, &t);
	return std::format("{:04}-{:02}-{:02}T{:02}:{:02}:{:02}.{:03}Z", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min,
	                   t.tm_sec, ms % 1000);
}

struct AgentEntry {
	std::int64_t t = 0;
	int l = -1;
	std::string s, h, c, m;
	bool x = false, n = false;
};
struct AgentBatch {
	std::string after, cursor, state;
	std::uint32_t skipped = 0;
	std::vector<AgentEntry> entries;
};

bool usable(const Batch &batch)
{
	return valid_cursor(batch.after) && valid_cursor(batch.cursor) && batch.entries.size() <= max_batch &&
	       (batch.state.empty() || batch.state == "limited" || batch.state == "unavailable");
}

void add(Batch &batch, Record &&r)
{
	r.via = "agent";
	bool cut = r.cut;
	clean(r);
	r.cut = r.cut || cut;
	if (!r.text.empty()) batch.entries.push_back(std::move(r));
}

// A field of journald: text, the bytes as numbers when they are no text, or several values, of which the first counts.
std::string journal_field(std::string_view json)
{
	std::string text;
	std::vector<std::uint8_t> bytes;
	std::vector<std::string> several;
	constexpr glz::opts opts{.null_terminated = false};
	if (json.starts_with('"')) return glz::read<opts>(text, json) ? "" : text;
	if (!json.starts_with('[')) return {};
	if (!glz::read<opts>(bytes, json)) return std::string(bytes.begin(), bytes.end());
	return glz::read<opts>(several, json) || several.empty() ? "" : several.front();
}

} // namespace

bool valid_cursor(std::string_view cursor)
{
	return cursor.size() <= 512 && std::ranges::all_of(cursor, [](char c) { return c > ' ' && c < 0x7F && c != '"' && c != '\\'; });
}

std::optional<Batch> parse_batch(std::string_view json)
{
	AgentBatch in;
	if (!json::read_bounded(in, json)) return std::nullopt;
	Batch batch{in.after, in.cursor, in.state, in.skipped, {}};
	if (in.entries.size() > max_batch) return std::nullopt;
	for (auto &e : in.entries) {
		Record r;
		r.level = e.l >= 0 && e.l <= 7 ? e.l : -1;
		r.time = date(e.t);
		r.source = std::move(e.s), r.host = std::move(e.h), r.code = std::move(e.c), r.text = std::move(e.m), r.cut = e.x, r.is_new = e.n;
		add(batch, std::move(r));
	}
	return usable(batch) ? std::optional(std::move(batch)) : std::nullopt;
}

std::optional<Batch> parse_journal(std::string_view lines)
{
	auto next = [&] {
		auto line = lines.substr(0, lines.find('\n'));
		lines.remove_prefix(std::min(lines.size(), line.size() + 1));
		return line;
	};
	AgentBatch head;
	if (!json::read_bounded(head, next())) return std::nullopt;
	// Without entries the next question goes on where the journal ended.
	Batch batch{head.after, head.cursor.empty() ? head.after : head.cursor, head.state, head.skipped, {}};
	for (std::size_t count = 0; !lines.empty(); count++) {
		if (count >= max_batch) return std::nullopt;
		std::map<std::string, glz::raw_json> fields;
		if (!json::read_bounded(fields, next())) return std::nullopt;
		auto field = [&](const char *name) {
			auto it = fields.find(name);
			return it == fields.end() ? std::string() : journal_field(it->second.str);
		};
		batch.cursor = field("__CURSOR");
		Record r;
		if (auto priority = field("PRIORITY"); priority.size() == 1 && priority[0] >= '0' && priority[0] <= '7') r.level = priority[0] - '0';
		std::string at = field("__REALTIME_TIMESTAMP");
		std::int64_t microseconds = 0;
		std::from_chars(at.data(), at.data() + at.size(), microseconds);
		r.time = date(microseconds / 1000);
		r.source = field("SYSLOG_IDENTIFIER");
		if (r.source.empty()) r.source = field("_COMM");
		r.host = field("_HOSTNAME");
		r.text = field("MESSAGE");
		add(batch, std::move(r));
	}
	return usable(batch) ? std::optional(std::move(batch)) : std::nullopt;
}

std::vector<std::string> Fragments::add(const std::string &from, std::string_view datagram, Clock::time_point now)
{
	auto h = datagram.starts_with('<') ? std::nullopt : header(datagram);
	if (!h || h->fragment.empty()) return {std::string(datagram)};
	std::string_view body = datagram.substr(h->fields.size() + 1);
	std::string fields(h->fields);
	fields.erase(static_cast<std::size_t>(h->fragment.data() - h->fields.data()), h->fragment.size());
	std::vector<std::string> out;
	auto it = pending.find(from);
	// Another message has begun, or a part was lost: what there is of the one before is shown.
	if (it != pending.end() && (it->second.head != fields || h->offset != it->second.body.size())) {
		out.push_back(it->second.head + ";" + it->second.body);
		pending.erase(it);
		it = pending.end();
	}
	if (it == pending.end()) {
		// Without its beginning a part is shown as it is.
		if (h->offset != 0 || h->total > 64 * 1024 || pending.size() >= max_senders) {
			out.push_back(fields + ";" + std::string(body));
			return out;
		}
		it = pending.emplace(from, Message{fields, {}, h->total, now}).first;
	}
	it->second.body += body;
	it->second.at = now;
	if (it->second.body.size() >= it->second.total) {
		out.push_back(it->second.head + ";" + it->second.body);
		pending.erase(it);
	}
	return out;
}

std::vector<std::pair<std::string, std::string>> Fragments::expired(Clock::time_point now)
{
	std::vector<std::pair<std::string, std::string>> out;
	std::erase_if(pending, [&](const auto &entry) {
		const auto &[from, message] = entry;
		if (now - message.at < std::chrono::seconds(2)) return false;
		out.emplace_back(from, message.head + ";" + message.body);
		return true;
	});
	return out;
}

bool Limiter::pass(const std::string &from, Clock::time_point now, std::uint32_t &skipped)
{
	constexpr double rate = 200, burst = 2000;
	auto it = senders.find(from);
	if (it == senders.end()) {
		// A network in the list may hold many: the one quiet for the longest goes.
		if (senders.size() >= 64)
			senders.erase(std::min_element(senders.begin(), senders.end(),
			                               [](const auto &a, const auto &b) { return a.second.at < b.second.at; }));
		it = senders.emplace(from, Sender{burst, 0, now}).first;
	}
	Sender &s = it->second;
	s.tokens = std::min(burst, s.tokens + rate * std::chrono::duration<double>(now - s.at).count());
	s.at = now;
	skipped = 0;
	// After a drop the next ones pass together once a second, so that a flood is not half notes about what was dropped.
	if (s.tokens < (s.skipped > 0 ? rate : 1)) {
		s.skipped++;
		return false;
	}
	s.tokens--;
	std::swap(skipped, s.skipped);
	return true;
}

std::vector<std::pair<std::string, std::uint32_t>> Limiter::dropped(Clock::time_point now)
{
	std::vector<std::pair<std::string, std::uint32_t>> out;
	for (auto &[from, sender] : senders)
		if (sender.skipped > 0 && now - sender.at >= std::chrono::seconds(2)) out.emplace_back(from, std::exchange(sender.skipped, 0));
	return out;
}

bool Limiter::waiting() const
{
	return std::ranges::any_of(senders, [](const auto &entry) { return entry.second.skipped > 0; });
}

std::string to_line(const Record &r)
{
	auto text = [](const std::string &s) { return s.empty() ? std::nullopt : std::optional(s); };
	Line line{r.received, r.level < 0 ? std::nullopt : std::optional(r.level), text(r.via), text(r.from), text(r.time), text(r.host),
	          text(r.source), text(r.code), text(r.text), r.cut ? std::optional(true) : std::nullopt,
	          r.skipped ? std::optional(r.skipped) : std::nullopt};
	std::string json;
	(void)glz::write<glz::opts{.skip_null_members = true}>(line, json);
	return json + "\n";
}

std::optional<Record> from_line(std::string_view text)
{
	Line line;
	if (glz::read<glz::opts{.null_terminated = false, .error_on_unknown_keys = false}>(line, text)) return std::nullopt;
	return Record{line.t, line.l.value_or(-1), line.v.value_or(""), line.a.value_or(""), line.c.value_or(""), line.h.value_or(""),
	              line.s.value_or(""), line.e.value_or(""), line.m.value_or(""), line.x.value_or(false), line.n.value_or(0)};
}

namespace {

// words: folded.
bool has(const Record &record, std::string_view words)
{
	return folded(record.text).contains(words) || folded(record.host + "\n" + record.source + "\n" + record.from).contains(words);
}

// The record without the lines that masked_text hides.
Record unmasked(const Record &record)
{
	const std::string text = to_text(record), masked = logs::sanitize_tail(text, false).content;
	Record out;
	std::string_view before = text, after = masked;
	auto next = [](std::string_view &rest) {
		auto line = rest.substr(0, rest.find('\n'));
		rest.remove_prefix(std::min(rest.size(), line.size() + 1));
		return line;
	};
	// It hides whole lines, and of a long text leaves out the first ones.
	if (std::ranges::count(before.substr(0, before.size() - 1), '\n') !=
	    std::ranges::count(after.ends_with('\n') ? after.substr(0, after.size() - 1) : after, '\n'))
		return out;
	std::string_view rest = record.text;
	for (bool first = true; !before.empty(); first = false) {
		const auto line = next(rest);
		if (next(before) != next(after)) continue;
		if (first) out.host = record.host, out.source = record.source, out.from = record.from;
		out.text.append(line) += '\n';
	}
	return out;
}

} // namespace

Page select(const logs::Store &store, const Query &query)
{
	std::uint64_t from = query.after.value_or(0);
	std::string data = store.read(from);
	// A position from before the NanoKVM's start is behind this log's end.
	if (query.after && *query.after > store.end()) {
		from = 0;
		data = store.read(from);
	}
	return select(data, from, query);
}

Page select(std::string_view rest, std::uint64_t from, const Query &query)
{
	Page page;
	page.end = from + rest.size();
	// A crash log comes as a whole, unlike a store read from the requested position.
	if (query.after && *query.after > from && *query.after <= page.end) {
		rest.remove_prefix(static_cast<std::size_t>(*query.after - from));
		from = *query.after;
	}
	if (query.before && *query.before < page.end) {
		rest = rest.substr(0, *query.before > from ? static_cast<std::size_t>(*query.before - from) : 0);
		page.end = from + rest.size();
	}
	const std::string words = folded(query.text);
	std::size_t bytes = 0;
	// From the newest on.
	while (!rest.empty()) {
		auto start = rest.size() < 2 ? 0 : rest.rfind('\n', rest.size() - 2) + 1;  // npos + 1 is 0
		std::string_view line = rest.substr(start);
		auto record = from_line(line.substr(0, line.find('\n')));
		auto matches = [&](const Record &r) {
			return (query.source.empty() || r.source == query.source) && (words.empty() || has(r, words));
		};
		bool match = record && record->level <= query.level && matches(*record) &&
		             (!query.masked || (query.source.empty() && words.empty()) || matches(unmasked(*record)));
		if (match) {
			if (page.entries.size() >= query.limit || bytes >= max_answer) {
				page.more = true;
				break;
			}
			bytes += line.size();
			page.entries.push_back({from + start, std::move(*record)});
		}
		rest = rest.substr(0, start);
	}
	page.begin = from + rest.size();
	std::reverse(page.entries.begin(), page.entries.end());
	return page;
}

std::uint64_t position_after(std::string_view lines, std::uint64_t from, std::int64_t ms)
{
	while (!lines.empty()) {
		auto line = lines.substr(0, lines.find('\n'));
		if (auto record = from_line(line); record && record->received > ms) break;
		const auto size = std::min(lines.size(), line.size() + 1);
		lines.remove_prefix(size);
		from += size;
	}
	return from;
}

std::string masked_text(Page &page, std::size_t most)
{
	std::vector<std::string> texts;
	std::size_t size = 0;
	auto entry = page.entries.rbegin();
	for (; entry != page.entries.rend(); ++entry) {
		// Each by itself: one that looks like a secret hides no other.
		auto text = logs::sanitize_tail(to_text(entry->record), false).content;
		if (!text.ends_with('\n')) text += '\n';
		if ((size += text.size()) > most) break;
		texts.push_back(std::move(text));
	}
	if (entry != page.entries.rend()) {
		page.more = true;
		page.begin = entry == page.entries.rbegin() ? page.end : std::prev(entry)->position;
	}
	std::string out;
	for (auto text = texts.rbegin(); text != texts.rend(); ++text) out += *text;
	return out;
}

const char *level_name(int level)
{
	static constexpr std::array names{"emergency", "alert", "critical", "error", "warning", "notice", "info", "debug"};
	return level >= 0 && level < static_cast<int>(names.size()) ? names[static_cast<std::size_t>(level)] : "-";
}

std::string to_text(const Record &r)
{
	std::string out = (r.received > 0 ? date(r.received) : "-") + " " + (r.from.empty() ? "-" : r.from) + " " + r.via + " ";
	if (r.skipped) return out + std::format("- [{} messages skipped]\n", r.skipped);
	out += level_name(r.level);
	if (!r.time.empty()) out += " [" + r.time + "]";
	if (!r.host.empty()) out += " " + r.host;
	if (!r.source.empty()) out += " " + r.source;
	if (!r.code.empty()) out += " " + r.code;
	out += ": ";
	// A message cannot pass a line of its own off as another entry.
	for (char c : r.text) out += c == '\n' ? std::string("\n    ") : std::string(1, c);
	return out + (r.cut ? " [cut]\n" : "\n");
}

std::string folded(std::string_view s)
{
	std::string out;
	out.reserve(s.size());
	for (std::size_t i = 0; i < s.size();) {
		auto c = static_cast<unsigned char>(s[i]);
		if (c < 0x80) {
			out += static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
			i++;
			continue;
		}
		auto [r, size] = text::decode_rune(s, i);
		i += size;
		if ((r >= 0xC0 && r <= 0xDE && r != 0xD7) || (r >= 0x391 && r <= 0x3A9) || (r >= 0x410 && r <= 0x42F)) r += 32;
		else if (r >= 0x400 && r <= 0x40F) r += 80;
		else if (((r >= 0x100 && r <= 0x137) || (r >= 0x14A && r <= 0x177) || (r >= 0x460 && r <= 0x481) || (r >= 0x48A && r <= 0x4BF)) &&
		         r % 2 == 0)
			r += 1;
		text::append_rune(out, r);
	}
	return out;
}

bool listens(const Settings &settings) { return settings.mode == "network" || settings.mode == "both"; }
bool asks_agent(const Settings &settings) { return settings.mode == "agent" || settings.mode == "both"; }

std::string check(const Settings &s)
{
	if (s.mode != "off" && s.mode != "agent" && s.mode != "network" && s.mode != "both") return "unknown mode";
	if (s.level < 0 || s.level > 7) return "unknown level";
	if (s.port < 1 || s.port > 65535) return "the port must be 1-65535";
	if (s.senders.size() > max_senders) return "at most 16 senders";
	for (const auto &sender : s.senders) {
		auto prefix = network::parse_prefix(sender);
		auto address = prefix ? std::nullopt : network::parse_addr(sender);
		if (!prefix && !(address && address->zone.empty())) return "not an address or a network: " + std::string(head(sender, 64));
	}
	return {};
}

bool allowed(const Settings &settings, const std::string &address, bool usb)
{
	// What came over the USB cable is the computer, whoever's address it uses.
	if (usb) return settings.usb;
	auto from = network::parse_addr(address);
	if (!from) return false;
	auto plain = from->unmap();
	plain.zone.clear();
	return std::ranges::any_of(settings.senders, [&](const std::string &sender) {
		if (auto prefix = network::parse_prefix(sender)) return prefix->masked().contains(plain);
		auto one = network::parse_addr(sender);
		return one && one->unmap() == plain;
	});
}

} // namespace nkos::system::computer_log
