// The logs in RAM and their saved copy: positions over file changes and restarts, syslogd's rotation, the kernel's
// records, the slots of three boots, and a secret that two saves cut in half.

#include "check.hpp"
#include "common/log.hpp"
#include "system/log_archive.hpp"
#include "system/log_sanitize.hpp"
#include "system/log_store.hpp"

#include <filesystem>
#include <fstream>
#include <stdlib.h>

using namespace nkos::system::logs;
namespace fs = std::filesystem;

static std::string all(const Store &store, std::uint64_t from = 0) { return store.read(from); }
static void add(const std::string &path, const std::string &text) { std::ofstream(path, std::ios::app) << text; }

int main()
{
	char name[] = "/tmp/log-store-XXXXXX";
	const std::string root = ::mkdtemp(name);
	{
		// Four files of 40 bytes; a line has 10.
		Store store(root, "a", 160);
		std::string text;
		for (int i = 100; i < 130; i++) text += "line " + std::to_string(i) + ".\n";
		store.append(text);
		CHECK(store.end() == 300 && store.begin() == 160 && all(store) == text.substr(160));
		std::uint64_t from = 295;
		CHECK(store.read(from) == text.substr(295) && from == 295);
		from = 0;
		CHECK(store.read(from).size() == 140 && from == 160);
		store.append(std::string(50, 'x') + "\n");
		CHECK(all(store).ends_with(std::string(50, 'x') + "\n"));
		Store again(root, "a", 160);
		CHECK(again.end() == 351 && again.begin() == store.begin() && all(again) == all(store));
		again.append("more\n");
		CHECK(all(again).ends_with("x\nmore\n") && again.end() == 356);
	}
	{
		Store out(root, "s", 4096);
		FileCursor cursor;
		const std::string log = root + "/messages";
		CHECK(!copy_syslog(root, cursor, out));
		add(log + ".0", "old\n");
		add(log, "one\ntw");
		CHECK(copy_syslog(root, cursor, out) && all(out) == "old\none\n");
		add(log, "o\n");
		CHECK(copy_syslog(root, cursor, out) && copy_syslog(root, cursor, out) && all(out) == "old\none\ntwo\n");
		add(log, "three\n");
		fs::rename(log, log + ".0");
		add(log, "four\n");
		CHECK(copy_syslog(root, cursor, out) && all(out) == "old\none\ntwo\nthree\nfour\n");
	}
	std::uint64_t sequence = 0;
	CHECK(kernel_line("6,339,5140900,-,caller=T1;eth0: a\\x0ab \\x5c\n SUBSYSTEM=net\n", sequence) ==
	      "<6>[    5.140900] eth0: a\n<6>[    5.140900] b \\\n" && sequence == 339);
	CHECK(kernel_line("6,x,1,-;text\n", sequence).empty() && kernel_line("6,1", sequence).empty());

	const std::string dir = root + "/boots";
	bool created = false;
	for (std::string boot : {"b1", "b2", "b3", "b4"}) {
		Archive archive(dir, boot);
		CHECK(archive.rotate() && archive.prepare(7, created) && created && archive.write("system", boot + "\n", true));
		add(dir + "/current/.system.log.tmp-abc", "cut off");  // must not keep the slot from going
	}
	{
		// On a memory card: what is not from here stays, and so much stays free.
		const std::string on = root + "/card", mine = on + "/current/mine.txt", note = on + "/current/boot.json";
		for (std::string boot : {"b1", "b2", "b3"}) {
			Archive card(on, boot, 1);
			CHECK(card.prepare(7, created) && created && card.write("system", boot + "\n", true));
		}
		add(on + "/current/.system.log.tmp-abcDE1", "cut off");
		add(on + "/older/mine.txt", "mine");
		Archive card(on, "b4", 1), full(on, "b4", UINT64_MAX / 2);
		CHECK(!card.prepare(7, created) && card.trouble() == Archive::Trouble::foreign && fs::exists(on + "/older/mine.txt"));
		fs::remove(on + "/older/mine.txt");
		for (std::string slot : {"/current", "/previous"}) {
			add(on + slot + "/note.txt", "mine");
			CHECK(!card.prepare(7, created) && card.trouble() == Archive::Trouble::foreign && fs::exists(on + slot + "/note.txt") && fs::exists(on + "/older"));
			fs::remove(on + slot + "/note.txt");
		}
		fs::rename(on + "/previous", on + "/hidden");
		add(on + "/previous", "mine");
		CHECK(!card.prepare(7, created) && card.trouble() == Archive::Trouble::foreign && fs::is_regular_file(on + "/previous"));
		fs::remove(on + "/previous");
		fs::rename(on + "/hidden", on + "/previous");
		fs::rename(on + "/previous/boot.json", on + "/hidden");
		CHECK(!card.prepare(7, created) && card.trouble() == Archive::Trouble::foreign && fs::exists(on + "/previous") && fs::exists(on + "/older"));
		fs::rename(on + "/hidden", on + "/previous/boot.json");
		CHECK(!full.prepare(7, created) && full.trouble() == Archive::Trouble::space);
		CHECK(card.prepare(7, created) && created && card.boots().size() == 3 && card.write("system", "b4\n", true));
		CHECK(!full.write("system", "x\n", false) && full.trouble() == Archive::Trouble::space);
		fs::remove_all(on + "/current");
		fs::create_directory(on + "/current");
		add(on + "/current/.boot.json.tmp-abcDE1", "cut off");
		CHECK(card.prepare(7, created) && created);
		add(mine, "mine");
		fs::remove(note);
		CHECK(!card.prepare(7, created) && card.trouble() == Archive::Trouble::foreign && fs::exists(mine));
	}
	Archive archive(dir, "b4");
	CHECK(archive.rotate() && archive.prepare(7, created) && !created && archive.write("system", "next\n", false));
	CHECK(archive.boots().size() == 3 && archive.boots()[0].started_at == 7);
	CHECK(archive.read("current", "system")->content == "b4\nnext\n" && archive.read("older", "system")->content == "b2\n");
	CHECK(!archive.read("current", "kernel") && !archive.write("kernel", "x\n", false));
	std::string big;
	while (big.size() < Archive::file_limit - 100) big += "0123456789abcdef 0123456789abcdef\n";
	CHECK(archive.write("system", big, true) && archive.write("system", std::string(200, 'z') + "\n", false));
	auto size = fs::file_size(dir + "/current/system.log");
	CHECK(size <= Archive::kept + 201 && size > Archive::kept && archive.read("current", "system")->content.ends_with("z\n"));

	CHECK(lines_after("a\nb\n", "a\nb\nc\n") == "c\n" && lines_after("a\nb\n", "b\n").empty());
	CHECK(lines_after("a\nb\n", "bb\nc\n") == "bb\nc\n" && lines_after("", "a\n") == "a\n");

	bool pem = false;
	CHECK(sanitize_batch("-----BEGIN KEY-----\n", pem).lines == 1 && pem);
	CHECK(sanitize_batch("c2hvcnQ=\n-----END KEY-----\nafter\n", pem).content.find("c2hv") == std::string::npos && !pem);
	std::string burst;
	for (std::size_t i = 0; i <= max_lines; i++) burst += "short\n";
	CHECK(sanitize_batch(burst, pem).content + "\n" == burst);
	auto view = sanitize_tail(burst, false);
	CHECK(view.truncated && view.lines == static_cast<int>(max_lines));

	// A whole block within one entry hides that entry and not those after it.
	pem = false;
	CHECK(sanitize_batch("a -----BEGIN X----- q -----END X----- d\nb\n", pem).content == "[sensitive log entry hidden]\nb" && !pem);

	// An entry is one line whatever its message carries.
	static std::string entry;
	nkos::log::set_sink([](std::string_view line) { entry = line; });
	nkos::log::info("version {}", "1\x1b[2J\"\ntime=\"x\" level=error\r\x7f\xc2\x9b" "2J, Zürich, В порядке");
	nkos::log::set_sink(nullptr);
	CHECK(entry.ends_with("msg=\"version 1 [2J\" time=\"x\" level=error    2J, Zürich, В порядке\"\n") && entry.starts_with("time="));
	CHECK(entry.find('\n') == entry.size() - 1);
	fs::remove_all(root);
	return finish("log_store_test");
}
