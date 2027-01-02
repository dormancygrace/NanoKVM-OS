// The computer agent's protocol against messages of an untrusted computer: the search for the new session, the
// signature, the limits, and what a bad message of a service costs.

#include "check.hpp"
#include "usb/agent_session.hpp"

#include <openssl/evp.h>

#include <algorithm>
#include <deque>
#include <memory>

using namespace nkos::usb::agent;

namespace {

void put(std::string &out, std::uint64_t v, int size)
{
	for (int i = 0; i < size; i++) out += static_cast<char>(v >> 8 * i);
}
std::string num(std::uint64_t v, int size)
{
	std::string s;
	put(s, v, size);
	return s;
}
std::uint64_t get(std::string_view p, std::size_t at, int size)
{
	std::uint64_t v = 0;
	for (int i = size; i-- > 0;) v = v << 8 | static_cast<unsigned char>(p[at + i]);
	return v;
}
std::string message(unsigned service, unsigned kind, std::string_view payload)
{
	return num(service, 2) + num(kind, 2) + num(payload.size(), 4) + std::string(payload);
}

const std::string token = "0123456789abcdef", nonce(32, 'n');
std::string hello(const std::string &t = token) { return message(0, 1, num(5, 2) + num(3, 2) + t + nonce); }

struct Computer {
	std::deque<std::string> sent;
	std::string output, ended, path, report, batch;
	std::uint64_t credit = 0;
	std::vector<std::pair<std::uint32_t, FileStatus>> done;
	std::uint64_t resumed = 0;
	std::vector<std::pair<std::uint32_t, Placed>> placed;
	int copied = 0;
	std::string content;
	std::optional<std::pair<std::uint64_t, std::uint64_t>> started;
	std::optional<bool> content_whole;
	std::int64_t now = 1000;
	std::unique_ptr<Session> s;

	explicit Computer(Settings settings = {true, true, true})
	{
		Session::Hooks hooks;
		hooks.send = [this](std::string m) { sent.push_back(std::move(m)); };
		hooks.terminal_output = [this](std::uint32_t, std::string_view d) { output += d; };
		hooks.terminal_ended = [this](std::uint32_t, std::string_view r) { ended = r; };
		hooks.file_credit = [this](std::uint32_t, std::uint64_t n) { credit += n; };
		hooks.file_done = [this](std::uint32_t id, FileStatus status, std::string_view p) { done.emplace_back(id, status), path = p; };
		hooks.file_resumed = [this](std::uint32_t, std::uint64_t offset) { resumed = offset; };
		hooks.files_placed = [this](std::uint32_t id, Placed p) { placed.emplace_back(id, p); };
		hooks.copied = [this] { copied++; };
		hooks.content_started = [this](std::uint32_t, std::uint64_t offset, std::uint64_t, std::uint64_t version) { started = {offset, version}; };
		hooks.content_data = [this](std::uint32_t, std::string_view d) { content += d; };
		hooks.content_ended = [this](std::uint32_t, bool whole) { content_whole = whole; };
		hooks.sensors_report = [this](std::string_view json) { report = json; };
		hooks.logs_batch = [this](std::string_view json) { batch = json; };
		s = std::make_unique<Session>(token, *Key::from_seed(std::string(32, 'k')), settings, hooks, now);
	}
	bool give(const std::string &data) { return s->receive(data, now); }
	bool give(unsigned service, unsigned kind, std::string_view payload) { return give(message(service, kind, payload)); }
	// The payload of the next message; "?" when it is another one.
	std::string next(unsigned service, unsigned kind)
	{
		if (sent.empty()) return "?none";
		std::string m = std::move(sent.front());
		sent.pop_front();
		if (get(m, 0, 2) != service || get(m, 2, 2) != kind || get(m, 4, 4) != m.size() - 8)
			return "?" + std::to_string(get(m, 0, 2)) + "." + std::to_string(get(m, 2, 2));
		return m.substr(8);
	}
	void open()
	{
		give(hello());
		give(2, 1, num(7, 4) + num(3, 4));
		give(3, 1, num(1, 4));
		give(4, 1, num(1, 4));
		sent.clear();
	}
};

void handshake()
{
	Computer c;
	// Leftovers of the session before, a hello of another token, and the message in pieces.
	std::string stream = "rubbish" + hello("fedcba9876543210") + message(3, 5, num(9, 4) + "x") + hello();
	for (char b : stream) CHECK(c.give(std::string(1, b)));
	CHECK(!c.s->connected());
	std::string ready = c.next(0, 2);
	CHECK(ready.size() == 116);
	CHECK(ready.substr(0, 20) == num(5, 2) + num(0, 2) + token);
	// The signature, checked with OpenSSL as the computer does.
	std::string signed_text = "IP-KVM OS Services session.ready v5" + hello().substr(8) + ready.substr(0, 52);
	std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> pub(
		EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, reinterpret_cast<const unsigned char *>(ready.data()) + 20, 32),
		EVP_PKEY_free);
	std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
	CHECK(EVP_DigestVerifyInit(ctx.get(), nullptr, nullptr, nullptr, pub.get()) == 1);
	CHECK(EVP_DigestVerify(ctx.get(), reinterpret_cast<const unsigned char *>(ready.data()) + 52, 64,
	                       reinterpret_cast<const unsigned char *>(signed_text.data()), signed_text.size()) == 1);
	CHECK(c.next(0, 5) == R"({"terminal_enabled":true,"files_enabled":true,"nanokvm_sensors":false,"capture_display":"","clipboard_primary":true})");
	CHECK(c.sent.empty());
	auto print = Key::from_seed(std::string(32, 'k'))->fingerprint();
	CHECK(print.size() == 23 && std::ranges::count(print, ':') == 7, print);
	CHECK(!Key::from_seed("short"));

	CHECK(c.give(0, 6, R"({"version":"0.4.7","displays":["DP-1"],"later":{}})"));
	CHECK(c.s->connected() && c.s->version() == "0.4.7");
	CHECK(!c.give(hello()));  // a second hello

	Computer refused;
	refused.give(hello());
	CHECK(!refused.give(0, 4, num(3, 1)));
	CHECK(refused.s->refused() && !refused.s->connected());

	Computer noise;
	bool alive = true;
	for (int i = 0; i < 200 && alive; i++) alive = noise.give(std::string(64 << 10, '\5'));
	CHECK(!alive);

	Computer late;
	CHECK(late.s->tick(late.now + 14000));
	CHECK(!late.s->tick(late.now + 16000));
}

void framing()
{
	Computer c;
	c.open();
	CHECK(c.give(9, 1, std::string(1000, 'x')));  // a service of a later version
	CHECK(c.give(0, 77, "what"));
	CHECK(c.give(1, 1, num(1, 4) + num(1920, 4) + num(1080, 4) + num(60, 4)));
	std::string video = c.next(1, 3);
	CHECK(video.size() == 20 && video[0] == 0);
	// A frame nobody asked for is passed over in pieces.
	std::string frame = message(1, 5, std::string(3 << 20, 'v'));
	for (std::size_t at = 0; at < frame.size(); at += 50000) CHECK(c.give(frame.substr(at, 50000)));
	CHECK(c.give(0, 3, ""));
	CHECK(c.s->tick(c.now + 14000));
	CHECK(!c.s->tick(c.now + 15001));

	Computer big;
	big.open();
	CHECK(!big.give(num(2, 2) + num(3, 2) + num((64 << 10) + 1, 4)));
	Computer info;
	info.open();
	CHECK(!info.give(0, 6, R"({"version":""})"));
	Computer deep;
	deep.open();
	CHECK(!deep.give(0, 6, R"({"version":"1","x":)" + std::string(5000, '[') + std::string(5000, ']') + "}"));
}

void clipboard()
{
	Computer c;
	c.give(hello());
	CHECK(!c.s->can_read_clipboard());
	c.give(2, 1, num(7, 4) + num(3, 4));
	c.next(0, 2), c.next(0, 5);
	CHECK(c.next(2, 7) == num(1, 1));
	CHECK(c.s->can_read_clipboard() && c.s->can_write_clipboard() && c.s->primary_selection());
	CHECK(c.s->system() == System::linux_os);

	std::string got;
	auto status = ClipboardStatus::failed;
	bool cut = false;
	auto read = [&](ClipboardStatus s, std::string text, bool t) { status = s, got = std::move(text), cut = t; };
	c.s->read_clipboard(read);
	std::string id = c.next(2, 2);
	c.give(2, 3, id + num(0, 1) + num(1, 1) + num(0, 2) + "привет");
	CHECK(status == ClipboardStatus::ok && got == "привет" && cut);
	c.give(2, 3, id + num(0, 4) + "again");  // answered already
	CHECK(got == "привет");
	c.s->read_clipboard(read);
	c.give(2, 3, c.next(2, 2) + num(3, 1) + num(0, 3));
	CHECK(status == ClipboardStatus::denied && got.empty());

	c.s->write_clipboard("text", [&](ClipboardStatus s) { status = s; });
	std::string set = c.next(2, 4);
	CHECK(set.substr(4) == "text");
	c.give(2, 5, set.substr(0, 4) + num(0, 1));
	CHECK(status == ClipboardStatus::ok);
	c.s->write_clipboard(std::string(max_clipboard_text + 1, 'x'), [&](ClipboardStatus s) { status = s; });
	CHECK(status == ClipboardStatus::failed && c.sent.empty());
	c.s->write_clipboard("\xff", [&](ClipboardStatus s) { status = s; });
	CHECK(c.sent.empty());

	// No answer in two seconds.
	status = ClipboardStatus::ok;
	c.s->read_clipboard(read);
	c.sent.clear();
	c.s->tick(c.now + 2100);
	CHECK(status == ClipboardStatus::failed);

	// Bad text costs the service, not the session; it comes back when it registers again.
	c.s->read_clipboard(read);
	CHECK(c.give(2, 3, c.next(2, 2) + num(0, 4) + "\xc3"));
	CHECK(status == ClipboardStatus::unsupported && !c.s->can_read_clipboard() && c.s->connected());
	c.give(2, 1, num(1, 4) + num(1, 4));
	CHECK(c.s->can_read_clipboard() && !c.s->can_write_clipboard());
	c.next(2, 7);
	c.s->apply({false, true, true});
	c.next(0, 5);
	CHECK(c.next(2, 7) == num(0, 1));
	CHECK(!c.s->can_read_clipboard());
}

void terminal()
{
	Computer c;
	c.open();
	auto id = c.s->open_terminal();
	CHECK(id != 0 && c.next(3, 2) == num(id, 4) + num(0, 4));
	c.s->resize_terminal(id, 40, 120);
	c.s->resize_terminal(id, 40, 120);
	CHECK(c.next(3, 6) == num(id, 4) + num(40, 2) + num(120, 2));
	c.give(3, 3, num(id, 4) + num(0, 1));
	c.s->terminal_input(id, std::string(70000, 'i'));
	CHECK(c.next(3, 4).size() == 65536);
	CHECK(c.next(3, 4).size() == 4 + 70000 - 65532);
	c.give(3, 5, num(id, 4) + "out");
	CHECK(c.output == "out");
	CHECK(c.sent.empty());
	std::string chunk(20000, 'o');
	c.give(3, 5, num(id, 4) + chunk);
	c.s->terminal_taken(id, 20003);
	CHECK(c.next(3, 9) == num(id, 4) + num(20003, 4));
	c.give(3, 8, num(id, 4) + num(0, 1));
	CHECK(c.ended == "exited");
	c.give(3, 5, num(id, 4) + "late");
	CHECK(c.output.size() == 20003);

	// The window is the most the page has to hold.
	id = c.s->open_terminal();
	c.sent.clear();
	c.give(3, 3, num(id, 4) + num(0, 1));
	for (int i = 0; i < 6; i++) c.give(3, 5, num(id, 4) + chunk);
	CHECK(c.s->can_open_terminal());
	c.give(3, 5, num(id, 4) + chunk);
	CHECK(!c.s->can_open_terminal() && c.ended == "lost" && c.s->connected());

	c.give(3, 1, num(1, 4));
	for (std::size_t i = 0; i < max_terminals; i++) CHECK(c.s->open_terminal() != 0);
	CHECK(c.s->open_terminal() == 0);
	c.ended.clear();
	c.sent.clear();
	c.s->tick(c.now + 5100);
	CHECK(c.ended == "failed" && c.sent.size() == max_terminals);
	c.s->apply({true, true, false});
	CHECK(c.s->open_terminal() == 0);
}

void files()
{
	Computer c;
	c.open();
	CHECK(c.s->send_files({{"../x", 1}}).empty() && c.s->send_files({{"a\nb", 1}}).empty() && c.s->send_files({{"", 1}}).empty());
	CHECK(valid_file_name("отчёт 1.txt") && !valid_file_name("..") && !valid_file_name("\xff"));
	CHECK(c.s->send_files(std::vector<File>(max_files + 1, {"a", 1})).empty());
	CHECK(c.sent.empty());
	auto ids = c.s->send_files({{"a.bin", 100000}, {"empty", 0}});
	CHECK(ids.size() == 2);
	CHECK(c.next(4, 2) == num(2, 4) + num(ids[0], 4) + num(100000, 8) + num(5, 2) + "a.bin" + num(ids[1], 4) + num(0, 8) + num(5, 2) + "empty");
	c.give(4, 3, num(ids[0], 4) + num(80000, 4));
	CHECK(c.credit == 80000);
	CHECK(c.s->file_data(ids[0], std::string(80000, 'd')));
	std::string first = c.next(4, 4);
	CHECK(first.size() == 65536 && first.substr(0, 12) == num(ids[0], 4) + num(0, 8));
	CHECK(c.next(4, 4).substr(0, 12) == num(ids[0], 4) + num(65524, 8));
	c.give(4, 5, num(ids[0], 4) + num(20000, 4));
	CHECK(c.s->file_data(ids[0], std::string(20000, 'd')));
	c.sent.clear();
	c.give(4, 6, num(ids[0], 4) + num(0, 4) + "/home/u/Downloads/a.bin");
	CHECK(c.done.size() == 1 && c.done[0].second == FileStatus::ok && c.path == "/home/u/Downloads/a.bin");
	c.give(4, 3, num(ids[1], 4) + num(512 << 10, 4));
	c.give(4, 6, num(ids[1], 4) + num(0, 4) + "/home/u/Downloads/empty");
	CHECK(c.done.size() == 2);

	// More than the computer has room for, or than the file has: cancelled, and the computer's answer ends it.
	ids = c.s->send_files({{"b", 10}});
	c.next(4, 2);
	CHECK(!c.s->file_data(ids[0], "x"));
	CHECK(c.next(4, 7) == num(ids[0], 4));
	CHECK(c.s->file_data(ids[0], "x") && c.sent.empty());
	c.give(4, 6, num(ids[0], 4) + num(2, 4));
	CHECK(c.done.back().second == FileStatus::cancelled);

	// A file said to be whole before it was sent.
	ids = c.s->send_files({{"c", 10}});
	c.give(4, 3, num(ids[0], 4) + num(100, 4));
	c.give(4, 6, num(ids[0], 4) + num(0, 4) + "/c");
	CHECK(c.done.back().second == FileStatus::failed && !c.s->can_receive_files());

	c.give(4, 1, num(1, 4));
	ids = c.s->send_files({{"d", 10}});
	c.sent.clear();
	c.now += 29000;
	c.give(0, 3, "");
	CHECK(c.s->tick(c.now) && c.sent.empty());
	c.now += 2000;
	CHECK(c.s->tick(c.now));
	CHECK(c.next(4, 7) == num(ids[0], 4) && c.done.back().first == ids[0]);

	ids = c.s->send_files({{"e", 10}});
	c.s->end("gone");
	CHECK(c.done.back().first == ids[0] && c.done.back().second == FileStatus::lost);
	CHECK(!c.give(0, 3, ""));
}

// The sensors are taken while they are wanted, and no other program than ours is asked for a version of ours.
void sensors()
{
	Computer c;
	c.open();
	CHECK(c.give(0x4e01, 1, "{}") && c.report.empty());
	Settings settings{true, true, true};
	settings.sensors = true;
	c.s->apply(settings);
	CHECK(c.next(0, 5).find(R"("nanokvm_sensors":true)") != std::string::npos);
	std::string wire = message(0x4e01, 1, R"({"v":1})");
	CHECK(c.give(wire.substr(0, 11)) && c.report.empty());
	CHECK(c.give(wire.substr(11)) && c.report == R"({"v":1})");
	CHECK(c.give(0x4e01, 2, "a later kind"));
	CHECK(!c.s->ours());
	CHECK(c.give(0, 6, R"({"version":"1.2.0","displays":[],"nanokvm_agent":true})"));
	CHECK(c.s->ours() && c.s->version() == "1.2.0");
	settings.sensors = false;
	c.s->apply(settings);
	c.report.clear();
	CHECK(c.give(wire) && c.report.empty());
}

// The computer's log is asked for once the agent says that it can read it, and each question has one answer.
void logs()
{
	Computer c;
	c.open();
	c.s->read_logs("one");
	CHECK(c.next(0x4e04, 1) != "one" && !c.s->can_read_logs());
	const std::string info = R"({"version":"1.4.0","displays":[],"nanokvm_agent":true,"nanokvm_logs":true})";
	CHECK(c.give(0, 6, info) && c.s->can_read_logs() && c.next(0x4e04, 1) == "one");
	CHECK(c.give(0, 6, info) && c.next(0x4e04, 1) != "one");
	CHECK(c.give(0x4e04, 2, "{}") && c.batch == "{}");
	CHECK(c.give(0x4e04, 2, "again") && c.batch == "{}");
	c.s->read_logs("two");
	CHECK(c.next(0x4e04, 1) == "two");
	c.s->read_logs({});
	CHECK(c.next(0x4e04, 3).empty());
	CHECK(c.give(0x4e04, 2, "late") && c.batch == "{}");
}

// The agent removes itself only when it can and is asked to. Whatever ends the session then does not say that it is gone.
void removal()
{
	const std::string info = R"({"version":"1.3.0","displays":[],"nanokvm_agent":true,"nanokvm_remove":true})";
	Computer c;
	c.open();
	CHECK(!c.s->removable() && !c.s->remove_agent() && c.sent.empty());
	CHECK(c.give(0, 6, info) && c.s->removable());
	CHECK(c.give(0x4e02, 2, "\x01") && c.s->removal() == Removal::none);
	CHECK(c.s->remove_agent() && c.next(0x4e02, 1).empty() && c.s->removal() == Removal::asked);
	CHECK(c.give(0x4e02, 2, "\x03") && c.s->removal() == Removal::declined);
	CHECK(c.give(0x4e02, 2, "\x07") && c.s->removal() == Removal::declined);
	CHECK(c.s->remove_agent() && c.give(0x4e02, 2, "\x01") && c.s->removal() == Removal::started);
	CHECK(!c.give(0, 4, std::string(1, '\0')) && c.s->removal() == Removal::unconfirmed);
	CHECK(!c.s->remove_agent());

	// A cable that is pulled out while the computer asks removes nothing.
	Computer d;
	d.open();
	d.give(0, 6, info);
	d.s->remove_agent();
	d.s->end("gone");
	CHECK(d.s->removal() == Removal::asked);

	// Nor does one that is pulled out right after it started.
	Computer e;
	e.open();
	e.give(0, 6, info);
	CHECK(e.s->remove_agent() && e.give(0x4e02, 2, "\x01"));
	e.s->end("the USB link ended");
	CHECK(e.s->removal() == Removal::unconfirmed);
}

const std::string exchange_info = R"({"version":"1.3.0","displays":[],"nanokvm_agent":true,"nanokvm_exchange":true})";

// Files with a key: announced before they are named, gone on with after a break, and put into the clipboard.
void batches()
{
	Computer c;
	c.open();
	const Batch batch{Batch::Target::files, "0123abcd-1"};
	CHECK(!c.s->can_exchange() && c.s->send_files({{"a", 10}}, batch).empty() && c.sent.empty());
	CHECK(c.give(0, 6, exchange_info) && c.s->can_exchange());
	CHECK(c.s->send_files({{"a", 10}}, Batch{Batch::Target::files, "short"}).empty());
	CHECK(c.s->send_files({{"a", 10}}, Batch{Batch::Target::files, "0123abcd\"}"}).empty() && c.sent.empty());
	auto ids = c.s->send_files({{"a", 10}, {"b", 5}}, batch);
	auto first = std::to_string(ids[0]);
	CHECK(c.next(0x4e03, 17) == R"({"id":)" + first + R"(,"key":"0123abcd-1","target":"files"})");
	CHECK(c.next(4, 2).size() == 4 + 2 * 15);
	// The first has six bytes there, the second all of its five.
	c.give(0x4e03, 3, num(ids[0], 4) + num(6, 8));
	c.give(4, 3, num(ids[0], 4) + num(4, 4));
	CHECK(c.resumed == 6 && c.credit == 4);
	CHECK(c.s->file_data(ids[0], "ghij") && c.next(4, 4) == num(ids[0], 4) + num(6, 8) + "ghij");
	c.give(4, 6, num(ids[0], 4) + num(0, 4) + "/a");
	c.give(0x4e03, 3, num(ids[1], 4) + num(5, 8));
	c.give(4, 6, num(ids[1], 4) + num(0, 4) + "/b");
	CHECK(c.done.size() == 2 && c.done[1].second == FileStatus::ok && c.s->can_receive_files());
	c.give(0x4e03, 4, num(ids[0], 4) + num(0, 1));
	CHECK(c.placed.size() == 1 && c.placed[0].first == ids[0] && c.placed[0].second == Placed::ok);

	// A page that is gone keeps the file, a cancelled transfer does not.
	ids = c.s->send_files({{"a", 10}, {"b", 5}}, batch);
	c.sent.clear();
	c.s->cancel_file(ids[0], true);
	c.s->cancel_file(ids[1]);
	CHECK(c.next(0x4e03, 21) == num(ids[0], 4) && c.next(4, 7) == num(ids[1], 4));
	// More than the file has: the exchange is off until the agent says otherwise.
	c.give(0x4e03, 3, num(ids[1], 4) + num(6, 8));
	CHECK(!c.s->can_exchange() && c.s->can_receive_files() && !c.s->over());
}

void copied()
{
	Computer c;
	c.open();
	std::vector<Content> seen;
	auto look = [&] { c.s->look([&](Content content) { seen.push_back(std::move(content)); }); };
	look();
	CHECK(seen.back().status == ClipboardStatus::unsupported);
	c.give(0, 6, exchange_info);
	CHECK(c.give(0x4e03, 1, "") && c.copied == 1);
	look();
	auto id = c.next(0x4e03, 16);
	c.give(0x4e03, 2, id + R"({"status":0,"kind":"text","size":2,"truncated":false,"text":"\"я"})");
	CHECK(seen.size() == 2 && seen.back().text == "\"я" && !seen.back().files && !seen.back().offer);
	look();
	id = c.next(0x4e03, 16);
	c.give(0x4e03, 2, id + R"({"status":0,"kind":"files","name":"files.zip","size":null,"total":7,"count":2,"names":["a","b"],"access":"asked","offer":3})");
	CHECK(seen.back().files && seen.back().offer == 3 && !seen.back().size && seen.back().total == 7 && seen.back().names.size() == 2 && seen.back().access == "asked");
	look();
	c.next(0x4e03, 16);
	c.now += 9000;
	c.give(0, 3, "");
	CHECK(c.s->tick(c.now) && seen.size() == 3);
	c.now += 2000;
	CHECK(c.s->tick(c.now) && seen.size() == 4 && seen.back().status == ClipboardStatus::failed);

	auto stream = c.s->open_content(3, 100, 7);
	CHECK(c.next(0x4e03, 18) == num(stream, 4) + num(3, 4) + num(100, 8) + num(7, 8));
	CHECK(c.next(0x4e03, 19) == num(stream, 4) + num(512 << 10, 4));
	c.give(0x4e03, 7, num(stream, 4) + num(100, 8) + num(103, 8) + num(7, 8));
	CHECK(c.started == std::pair(100ul, 7ul));
	c.give(0x4e03, 5, num(stream, 4) + "abc");
	CHECK(c.content == "abc" && !c.content_whole);
	c.s->content_taken(stream, 3);
	CHECK(c.next(0x4e03, 19) == num(stream, 4) + num(3, 4));
	c.give(0x4e03, 6, num(stream, 4) + num(1, 1));
	CHECK(c.content_whole == true);

	// Closed here: what was on its way is passed over. More than the window: the exchange is off.
	stream = c.s->open_content(3, 0, 0);
	c.sent.clear();
	c.s->close_content(stream);
	CHECK(c.next(0x4e03, 20) == num(stream, 4));
	CHECK(c.give(0x4e03, 5, num(stream, 4) + "late") && c.content == "abc" && c.s->can_exchange());
	stream = c.s->open_content(3, 0, 0);
	c.content_whole.reset();
	for (int i = 0; i < 9; i++) c.give(0x4e03, 5, num(stream, 4) + std::string(60 << 10, 'x'));
	CHECK(!c.s->can_exchange() && c.content_whole == false && !c.s->over());
}

// The number of a request is bytes, whatever text comes after it.
void many_looks()
{
	Computer c;
	c.open();
	c.give(0, 6, exchange_info);
	int seen = 0;
	for (int i = 0; i < 300; i++) {
		c.s->look([&](Content content) { seen += content.text == "abc"; });
		c.give(0x4e03, 2, c.next(0x4e03, 16) + R"({"status":0,"kind":"text","size":3,"truncated":false,"text":"abc"})");
	}
	CHECK(seen == 300 && c.s->can_exchange());

	// Neither another start than the one asked for nor a second one.
	auto stream = c.s->open_content(3, 100, 7);
	c.give(0x4e03, 7, num(stream, 4) + num(50, 8) + num(103, 8) + num(7, 8));
	CHECK(!c.s->can_exchange() && !c.started);
}

} // namespace

int main()
{
	handshake();
	framing();
	clipboard();
	terminal();
	files();
	sensors();
	logs();
	removal();
	batches();
	copied();
	many_looks();
	return finish("agent_session_test");
}
