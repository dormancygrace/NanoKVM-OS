// The log of the managed computer (system/computer_log_core): what an untrusted computer sends by syslog and
// netconsole, the senders that are heard, the limit of a flood, and the port in the USB network's input filter.

#include "check.hpp"
#include "system/computer_log_core.hpp"
#include "system/computer_log_saved.hpp"
#include "usb/usbinternet.hpp"

#include <filesystem>
#include <fstream>
#include <stdlib.h>

using namespace nkos::system;
using namespace nkos::system::computer_log;
using namespace std::chrono_literals;

// The record's fields in one line.
static std::string show(std::string_view datagram)
{
	auto r = parse(datagram);
	if (!r) return "none";
	return r->via + "|" + std::to_string(r->level) + "|" + r->time + "|" + r->host + "|" + r->source + "|" + r->text + (r->cut ? "|cut" : "");
}

static void same(std::string_view datagram, const std::string &want) { CHECK(show(datagram) == want, show(datagram) + " for " + want); }

// Which records tell of a crash, which signs are one crash, and the file of it.
static void crash_files()
{
	auto sign = [](const char *via, const char *source, const char *code, int level, const char *text) {
		Record r;
		r.via = via, r.source = source, r.code = code, r.level = level, r.text = text;
		bool restarted = false;
		std::string kind(crash_sign(r, restarted));
		return kind + (restarted ? "+" : "");
	};
	CHECK(sign("agent", "Microsoft-Windows-Kernel-Power", "41", 2, "") == "restart+" && sign("agent", "EventLog", "6008", 3, "") == "restart+");
	CHECK(sign("agent", "kernel", "", 2, "Kernel panic: why") == "panic+" && sign("agent", "kernel", "", 3, "Kernel panic: why") == "+");
	CHECK(sign("netconsole", "kernel", "", 0, "Kernel panic - not syncing: why") == "panic");
	CHECK(sign("syslog", "app", "", 0, "Kernel panic - not syncing").empty() && sign("syslog", "EventLog", "6008", 3, "").empty());

	const Clock::time_point t{};
	Crashes crashes;
	CHECK(!crashes.heard(t) && !crashes.heard(t + 50s));
	// An agent that had been quiet for long was there at the crash.
	auto one = crashes.sign("bsod", false, 1000, t + 60s);
	CHECK(one.first && one.id == "1000-bsod");
	CHECK(!crashes.heard(t + 90s) && !crashes.sign("silent", false, 2000, t + 5min).first);
	// The computer runs again after an hour and tells of it.
	CHECK(crashes.heard(t + 1h) && !crashes.heard(t + 2h));
	CHECK(crashes.sign("restart", true, 3000, t + 2h).id == one.id);
	crashes.done(one.id);
	auto two = crashes.sign("restart", true, 4000, t + 3h);
	CHECK(two.first && two.id == "4000-restart" && !crashes.heard(t + 4h));

	CHECK(crash_time("1000-bsod") == 1000 && !crash_time("1000-other") && !crash_time("-bsod") && !crash_time("../1-bsod") && !crash_time("1000"));
	char dir[] = "/tmp/nkos-computer-log-XXXXXX";
	CHECK(::mkdtemp(dir) != nullptr);
	const Files files(std::string(dir) + "/files");
	CHECK(files.list().empty() && !files.read("1-bsod"));
	for (int i = 1; i <= 6; i++) CHECK(files.save(std::to_string(i) + "-bsod", "a\n").empty());
	CHECK(files.list().size() == Files::kept && files.list()[0].id == "6-bsod" && files.list()[4].time == 2);
	CHECK(files.add("6-bsod", "b\n").empty() && files.read("6-bsod") == "a\nb\n");
	std::string much;
	while (much.size() <= Files::max_more) much += std::string(999, 'x') + "\n";
	CHECK(files.add("5-bsod", much).empty() && files.read("5-bsod")->size() == 2 + Files::max_more / 1000 * 1000);
	CHECK(!files.add("1-bsod", "b\n").empty() && files.list().size() == Files::kept);
	CHECK(files.remove("6-bsod") && files.remove("6-bsod") && !files.remove("../x"));
	std::filesystem::create_directory(std::string(dir) + "/files/8-bsod.gz");
	CHECK(!files.remove("8-bsod"));
	std::ofstream(std::string(dir) + "/files/9-bsod.gz") << "broken";
	CHECK(!files.read("9-bsod"));
	std::filesystem::remove_all(dir);

	// What the assistant reads.
	std::string lines;
	for (const char *text : {"first", "password=hunter2", "last\none"}) {
		Record r;
		r.received = static_cast<std::int64_t>(lines.size()) + 1, r.level = 3, r.via = "agent", r.source = "app", r.text = text;
		lines += to_line(r);
	}
	auto page = select(lines, 100, {});
	CHECK(page.begin == 100 && page.end == 100 + lines.size() && page.entries.size() == 3);
	CHECK(position_after(lines, 100, 1) == page.entries[1].position && position_after(lines, 100, 1 << 20) == page.end);
	const auto last = page.entries[2].position;
	CHECK(select(lines, 100, {.after = last}).entries.size() == 1 && select(lines, 100, {.after = page.end}).entries.empty());
	auto text = masked_text(page, 1000);
	CHECK(text.contains("first") && !text.contains("hunter2") && text.ends_with("last\n    one\n") && !page.more, text);
	text = masked_text(page, 70);
	CHECK(text.ends_with("one\n") && !text.contains("first") && page.more && page.begin == last, text);
	// What is hidden cannot be found out by searching for it either.
	Record mixed;
	mixed.received = 9, mixed.level = 3, mixed.via = "agent", mixed.source = "app", mixed.text = "visible\ntoken: abcdef\nAfter";
	lines += to_line(mixed);
	auto found = [&](const char *words, bool masked) { return select(lines, 0, {.text = words, .masked = masked}).entries.size(); };
	CHECK(found("hunter", false) == 1 && found("abcdef", false) == 1 && found("app", false) == 4);
	CHECK(found("hunter", true) == 0 && found("password", true) == 0 && found("token", true) == 0 && found("abcdef", true) == 0);
	CHECK(found("visible", true) == 1 && found("after", true) == 1 && found("FIRST", true) == 1 && found("app", true) == 3 && found("", true) == 4);
	auto from = [&](const char *words, bool masked) { return select(lines, 0, {.source = "app", .text = words, .masked = masked}).entries.size(); };
	CHECK(from("", false) == 4 && from("", true) == 3 && from("visible", true) == 1 && from("token", true) == 0);
}

int main()
{
	crash_files();
	same("<11>1 2027-01-01T12:00:00.5+03:00 srv app 12 - [a@1 k=\"]\\\"\"][b] \xEF\xBB\xBFtext [x]", "syslog|3|2027-01-01T12:00:00.5+03:00|srv|app|text [x]");
	same("<3>1 2027-01-01T12:00:00Z srv kernel - - -  [   12.345678]  ? f+0x1", "syslog|3|2027-01-01T12:00:00Z|srv|kernel| ? f+0x1");
	same("<11>1 - - - - - - text", "syslog|3||||text");
	same("<11>1 - srv app - - [a k=\"v\"]", "syslog|3||srv|app|[a k=\"v\"]");
	same("<11>1 - srv app - - [broken", "syslog|3||srv|app|[broken");
	same("<13>Jan  1 12:00:00 srv sshd[42]: closed: bye\n", "syslog|5|Jan  1 12:00:00|srv|sshd|closed: bye");
	same("<13>Jan  1 12:00:00 cron[7]: run", "syslog|5|Jan  1 12:00:00||cron|run");
	same("<4>2027-01-01T12:00:00+00:00 srv kernel: [   12.345678] eth0: down", "syslog|4|2027-01-01T12:00:00+00:00|srv|kernel|eth0: down");
	same("<4>[   12.345678][    T1] eth0: down", "syslog|4|12.345678||kernel|eth0: down");
	same("<999>text", "netconsole|-1|||kernel|<999>text");
	same("<", "netconsole|-1|||kernel|<");
	same("<3>", "none");
	same("\n", "none");
	same("6,339,5140900,-,caller=T1;eth0: a\\x0ab \\x5c \\xd0\\x9f\n SUBSYSTEM=net\n", "netconsole|6|5.140900||kernel|eth0: a\nb \\ \xD0\x9F");
	same("6.12.0-1-amd64,2,1,7,-;panic \\xzz", "netconsole|2|0.000007||kernel|panic \\xzz");
	same("[   12.345678] Kernel panic", "netconsole|-1|12.345678||kernel|Kernel panic");
	same("1,2;text", "netconsole|-1|||kernel|1,2;text");
	// Nothing that a terminal or a page would act on.
	same("<11>1 - a\x1b[31mb - - - - x\x1b]0;t\x07y\x01z\xff\xE2\x80\xAE", "syslog|3||ab||xyz\xEF\xBF\xBD");
	Record lines;
	lines.received = 1, lines.level = 3, lines.via = "syslog", lines.from = "192.0.2.1", lines.source = "app", lines.text = "one\n2027-01-01 two";
	CHECK(to_text(lines) == "1970-01-01T00:00:00.001Z 192.0.2.1 syslog error app: one\n    2027-01-01 two\n");
	same("<11>" + std::string(max_text - 1, 'x') + "\xD0\x9F", "syslog|3||||" + std::string(max_text - 1, 'x') + "|cut");
	// Every beginning of a message is read without reading past it.
	for (std::string_view whole : {"<11>1 2027-01-01T12:00:00Z s a 1 - [a k=\"v\\\"\"] m", "<13>Jan  1 12:00:00 s a[1]: m", "6.1,6,1,2,-,ncfrag=0/9;a\\x41"})
		for (std::size_t n = 0; n <= whole.size(); n++) (void)parse(std::string(whole.substr(0, n)));

	const Clock::time_point t{};
	{
		Fragments f;
		CHECK(f.add("a", "6,1,2,-,ncfrag=0/6;abc", t).empty() && f.waiting());
		CHECK(f.add("b", "<6>x", t) == std::vector<std::string>{"<6>x"});
		CHECK(f.add("a", "6,1,2,-,ncfrag=3/6;def", t) == std::vector<std::string>{"6,1,2,-;abcdef"} && !f.waiting());
		(void)f.add("a", "6,1,2,-,ncfrag=0/6;abc", t);
		CHECK(f.add("a", "6,2,2,-,ncfrag=3/6;def", t) == (std::vector<std::string>{"6,1,2,-;abc", "6,2,2,-;def"}));
		(void)f.add("a", "6,3,2,-,ncfrag=0/6;abc", t);
		CHECK(f.expired(t + 1s).empty() && f.expired(t + 2s).size() == 1 && !f.waiting());
	}
	{
		Limiter limiter;
		std::uint32_t skipped = 0;
		int passed = 0;
		for (int i = 0; i < 3000; i++) passed += limiter.pass("a", t, skipped);
		CHECK(passed == 2000 && limiter.waiting() && limiter.pass("b", t, skipped) && skipped == 0);
		// A steady flood gets its 200 a second, with what was dropped.
		std::uint32_t told = 0;
		passed = 0;
		for (int i = 1; i <= 10000; i++)
			if (limiter.pass("a", t + i * 1ms, skipped)) passed++, told += skipped;
		CHECK(passed >= 1800 && passed <= 2000 && told > 8000, std::to_string(passed));
		CHECK(limiter.dropped(t + 11s).empty() && limiter.dropped(t + 13s).size() == 1 && !limiter.waiting());
	}

	char name[] = "/tmp/computer-log-XXXXXX";
	const std::string root = ::mkdtemp(name);
	{
		logs::Store store(root, "r", log_bytes);
		for (int i = 0; i < 10; i++) {
			Record r{i, i % 2 ? 3 : 6, "syslog", "10.0.0.2", "", "srv", i == 9 ? "b" : "a", "", i == 4 ? "\xD0\x9E\xD1\x88 \"\n" : "line", false, 0};
			store.append(to_line(r));
		}
		auto last = select(store, {.limit = 4});
		CHECK(last.entries.size() == 4 && last.more && last.end == store.end() && last.entries[0].record.received == 6);
		auto older = select(store, {.before = last.begin, .limit = 100});
		CHECK(older.entries.size() == 6 && !older.more && older.entries[5].record.received == 5 && older.begin == 0);
		CHECK(older.entries[4].record.text == "\xD0\x9E\xD1\x88 \"\n");
		CHECK(select(store, {.after = last.end}).entries.empty() && select(store, {.after = store.end() + 99}).entries.size() == 10);
		CHECK(select(store, {.after = last.entries[2].position}).entries.size() == 2);
		CHECK(select(store, {.level = 4}).entries.size() == 5 && select(store, {.source = "b"}).entries.size() == 1);
		CHECK(select(store, {.text = "\xD0\xBE\xD0\xA8"}).entries.size() == 1 && select(store, {.text = "SRV"}).entries.size() == 10);
	}

	Settings s{"network", 4, 514, {"192.168.1.0/24", "fd00::5"}, false};
	CHECK(check(s).empty() && allowed(s, "192.168.1.9", false) && allowed(s, "fd00::5", false));
	CHECK(!allowed(s, "192.168.2.9", false) && !allowed(s, "192.168.1.9", true) && !allowed(s, "", false));
	s.usb = true;
	CHECK(allowed(s, "10.1.1.100", true) && !allowed(s, "10.1.1.100", false));
	CHECK(!allowed(Settings{"network"}, "192.168.1.9", false));
	for (Settings bad : {Settings{"usb"}, Settings{"network", 8}, Settings{"network", 4, 0}, Settings{"network", 4, 514, {"host"}}, Settings{"network", 4, 514, {""}}})
		CHECK(!check(bad).empty());
	Settings agent{"agent"}, both{"both"};
	CHECK(check(agent).empty() && asks_agent(agent) && !listens(agent) && asks_agent(both) && listens(both) && !asks_agent(s));

	// The agent's batches: a cursor that could leave its place in a shell or a request ends the batch.
	auto batch = parse_batch(R"({"after":"","cursor":"S5:A7","state":"limited","skipped":3,"entries":[
		{"t":1798799520500,"l":3,"s":"disk","h":"PC","c":"7","m":"bad\u001b[31m block\r\n"},{"t":-1,"l":9,"m":"no level","x":true},{"m":" "}]})");
	CHECK(batch && batch->cursor == "S5:A7" && batch->state == "limited" && batch->skipped == 3 && batch->entries.size() == 2);
	CHECK(batch->entries[0].time == "2027-01-01T10:32:00.500Z" && batch->entries[0].text == "bad block" && batch->entries[0].code == "7");
	CHECK(batch->entries[1].level == -1 && batch->entries[1].time.empty() && batch->entries[1].cut);
	CHECK(from_line(to_line(batch->entries[0]))->code == "7" && to_text(batch->entries[0]).ends_with("PC disk 7: bad block\n"));
	for (const char *bad : {"", "[]", R"({"cursor":"a b"})", R"({"cursor":"a\nb"})", R"({"state":"<b>"})", R"({"entries":[{"m":1}]})"})
		CHECK(!parse_batch(bad));
	auto journal = parse_journal(R"({"after":"s=1;i=2"}
{"__CURSOR":"s=1;i=3","__REALTIME_TIMESTAMP":"1798799520500000","PRIORITY":"4","SYSLOG_IDENTIFIER":"kernel","_HOSTNAME":"srv","MESSAGE":"text"}
{"__CURSOR":"s=1;i=4","_COMM":"app","MESSAGE":[208,159,10],"EXTRA":{"a":[1]}}
{"__CURSOR":"s=1;i=5","MESSAGE":null}
)");
	CHECK(journal && journal->after == "s=1;i=2" && journal->cursor == "s=1;i=5" && journal->entries.size() == 2);
	CHECK(journal->entries[0].level == 4 && journal->entries[0].source == "kernel" && journal->entries[0].time == "2027-01-01T10:32:00.500Z");
	CHECK(journal->entries[1].level == -1 && journal->entries[1].source == "app" && journal->entries[1].text == "\xD0\x9F");
	CHECK(parse_journal(R"({"after":"s=1","cursor":""})")->cursor == "s=1" && parse_journal(R"({"after":"","cursor":"s=2"})")->cursor == "s=2" && !parse_journal("-- No entries --"));

	// The port opens on the USB network only while the log is on and the computer is chosen.
	nkos::usb::usbinternet::Runtime runtime;
	runtime.computer_log = root + "/settings";
	auto port = [&](const char *json) {
		std::ofstream(runtime.computer_log) << json;
		return nkos::usb::usbinternet::syslog_port(runtime);
	};
	CHECK(nkos::usb::usbinternet::syslog_port(runtime) == 0);
	CHECK(port(R"({"mode":"network","level":4,"port":1514,"senders":["::1"],"usb":true})") == 1514);
	CHECK(port(R"({"mode":"both","port":1514,"usb":true})") == 1514 && port(R"({"mode":"agent","port":1514,"usb":true})") == 0);
	CHECK(port(R"({"mode":"network","port":1514,"usb":false})") == 0 && port(R"({"mode":"off","port":1514,"usb":true})") == 0 && port("{") == 0);
	nkos::usb::usbinternet::HostInput input;
	CHECK(input.chain(false).find("udp") == std::string::npos);
	input.syslog = 514;
	CHECK(input.chain(false).find("iifname \"usb0\" udp dport 514 accept\n") != std::string::npos);

	std::filesystem::remove_all(root);
	return finish("computer_log");
}
