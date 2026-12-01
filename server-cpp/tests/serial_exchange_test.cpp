// The serial console's exchange (system/serial_exchange.cpp) against a pseudo-terminal that plays the host: what is
// sent, what comes back as text, when the read ends, and what happens to more output than is kept. The AI tools'
// serial_console types into a host's console through this.
#include "check.hpp"
#include "system/serial_exchange.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fcntl.h>
#include <functional>
#include <poll.h>
#include <thread>
#include <unistd.h>

using namespace nkos::system;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace {

// The host's side of the line: a pseudo-terminal's master, with a thread that reads what is typed and answers.
struct Host {
	int master = -1;
	std::string port;      // the device the exchange opens
	std::string received;  // what the NanoKVM's side wrote (read by the thread)
	std::atomic<bool> stop{false};
	std::thread thread;

	// answer: called with everything received so far whenever more arrives; returns what the host prints then.
	explicit Host(std::function<std::string(const std::string &received)> answer)
	{
		master = ::posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
		::grantpt(master);
		::unlockpt(master);
		port = ::ptsname(master);
		thread = std::thread([this, answer = std::move(answer)] {
			char buf[1024];
			while (!stop) {
				pollfd p{master, POLLIN, 0};
				if (::poll(&p, 1, 20) <= 0) continue;
				ssize_t n = ::read(master, buf, sizeof buf);
				if (n <= 0) continue;
				received.append(buf, static_cast<std::size_t>(n));
				print(answer(received));
			}
		});
	}
	void print(const std::string &text)
	{
		for (std::size_t off = 0; off < text.size();) {
			ssize_t n = ::write(master, text.data() + off, text.size() - off);
			if (n > 0) off += static_cast<std::size_t>(n);
			else std::this_thread::sleep_for(1ms);
		}
	}
	~Host()
	{
		stop = true;
		thread.join();
		::close(master);
	}
};

long long ms_since(Clock::time_point t) { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t).count(); }

} // namespace

int main()
{
	// Text of terminal output: colours, the window title and cursor moves go; line ends become \n; a line redrawn
	// in place is a line.
	CHECK(serial_exchange::plain_text("\x1b[1;32muser@pc\x1b[0m:\x1b]0;title\x07~$ ls\r\nfile\tname\r\n\x1b[Kdone\x07") == "user@pc:~$ ls\nfile\tname\ndone");
	CHECK(serial_exchange::plain_text("10%\r20%\r100%\r\n") == "10%\n20%\n100%\n");

	// No such device.
	CHECK(serial_exchange::run("/nonexistent/ttyGS0", "\r", 200ms, 4096).state == "unavailable");

	{
		// Enter on a console that waits at its login: the prompt comes back, and the read ends when the host
		// has gone quiet, well before the wait is over.
		Host host([](const std::string &received) { return received.ends_with("\r") ? std::string("\r\nDebian GNU/Linux 13 pc ttyGS0\r\n\r\npc login: ") : std::string(); });
		auto start = Clock::now();
		auto r = serial_exchange::run(host.port, "\r", 5000ms, 4096);
		CHECK(r.state == "ok" && r.text.ends_with("pc login: ") && !r.truncated, r.text);
		CHECK(ms_since(start) < 2000 && host.received == "\r", std::to_string(ms_since(start)));
	}
	{
		// A command: what is typed arrives as typed, and its output comes back as text.
		Host host([](const std::string &received) {
			return received.ends_with("\r") ? std::string("uname -r\r\n\x1b[1m7.3.6-nanokvm\x1b[0m\r\nroot@pc:~# ") : std::string();
		});
		auto r = serial_exchange::run(host.port, "uname -r\r", 3000ms, 4096);
		CHECK(r.state == "ok" && r.text == "uname -r\n7.3.6-nanokvm\nroot@pc:~# " && host.received == "uname -r\r", r.text);
	}
	{
		// A login program that asks where the cursor is and waits: it gets a terminal's answer, then prints.
		Host host([](const std::string &received) {
			if (received == "\r") return std::string("\x1b[6n");
			return received.ends_with("\x1b[24;80R") ? std::string("login: ") : std::string();
		});
		auto r = serial_exchange::run(host.port, "\r", 3000ms, 4096);
		CHECK(r.state == "ok" && r.text == "login: " && host.received == "\r\x1b[24;80R", r.text);
	}
	{
		// Nothing typed: nothing is written, what the host prints meanwhile is read, and the read lasts the wait.
		Host host([](const std::string &) { return std::string(); });
		std::thread late([&] {
			std::this_thread::sleep_for(150ms);
			host.print("[  12.3] usb 1-1: new device\r\n");
		});
		auto start = Clock::now();
		auto r = serial_exchange::run(host.port, "", 700ms, 4096);
		late.join();
		CHECK(r.state == "ok" && r.text == "[  12.3] usb 1-1: new device\n" && host.received.empty(), r.text);
		CHECK(ms_since(start) >= 650, std::to_string(ms_since(start)));
	}
	{
		// A call that was given up before it could type types nothing.
		Host host([](const std::string &) { return std::string(); });
		auto r = serial_exchange::run(host.port, "rm -rf /\r", 1000ms, 4096, [] { return true; });
		std::this_thread::sleep_for(100ms);
		CHECK(r.state == "cancelled" && r.text.empty() && host.received.empty(), r.state + " " + host.received);
	}
	{
		// A command that prints after a pause: the echo of what was typed is not taken for its answer.
		Host host([](const std::string &received) { return received.ends_with("\r") ? std::string("make\r\n") : std::string(); });
		std::thread late([&] {
			std::this_thread::sleep_for(900ms);
			host.print("built\r\nroot@pc:~# ");
		});
		auto r = serial_exchange::run(host.port, "make\r", 4000ms, 4096);
		late.join();
		CHECK(r.state == "ok" && r.text == "make\nbuilt\nroot@pc:~# ", r.text);
	}
	{
		// One line longer than what is kept: its end stays, not only what follows it.
		std::string line(5000, 'x');
		Host host([&](const std::string &received) { return received.ends_with("\r") ? line + "\r\n$ " : std::string(); });
		auto r = serial_exchange::run(host.port, "cat big\r", 4000ms, 1024);
		CHECK(r.state == "ok" && r.truncated && r.text.size() == 1024 && r.text.ends_with("x\n$ "), std::to_string(r.text.size()));
	}
	{
		// More output than is kept: the end stays, from the start of a line, and the result says it was cut.
		std::string flood;
		for (int i = 0; i < 2000; i++) flood += "line " + std::to_string(i) + " of the output\r\n";
		flood += "root@pc:~# ";
		Host host([&](const std::string &received) { return received.ends_with("\r") ? flood : std::string(); });
		auto r = serial_exchange::run(host.port, "dmesg\r", 4000ms, 1024);
		CHECK(r.state == "ok" && r.truncated && r.text.size() <= 1024 && r.text.ends_with("line 1999 of the output\nroot@pc:~# "), r.text.substr(0, 60));
		CHECK(r.text.starts_with("line "), r.text.substr(0, 40));
	}
	{
		// The caller ends the wait.
		Host host([](const std::string &) { return std::string(); });
		std::atomic<bool> cancel{false};
		std::thread later([&] {
			std::this_thread::sleep_for(200ms);
			cancel = true;
		});
		auto start = Clock::now();
		auto r = serial_exchange::run(host.port, "sleep 60\r", 5000ms, 4096, [&] { return cancel.load(); });
		later.join();
		CHECK(r.state == "ok" && ms_since(start) < 1500, std::to_string(ms_since(start)));
	}
	{
		// What the host wrote before arrives a moment after the port is opened: it is not part of the answer.
		Host host([](const std::string &received) { return received.ends_with("\r") ? std::string("ok\r\n$ ") : std::string(); });
		int asked = 0;
		auto r = serial_exchange::run(host.port, "true\r", 2000ms, 4096, [&] {
			if (++asked == 2) std::thread([&] { std::this_thread::sleep_for(20ms), host.print("old banner\r\nlogin: "); }).detach();
			return false;
		});
		CHECK(r.state == "ok" && r.text == "ok\n$ ", r.text);
	}
	for (int calls : {4, 5}) {
		// Given up while a cursor query arrives: after the wait for the port (the 4th question) it is not read,
		// and before its answer is written (the 5th) the answer is not sent.
		Host host([](const std::string &) { return std::string(); });
		int asked = 0;
		auto r = serial_exchange::run(host.port, "", 2000ms, 4096, [&] {
			if (++asked == 3) host.print("\x1b[6n");  // the port is prepared; the read begins
			return asked >= calls;
		});
		std::this_thread::sleep_for(100ms);
		CHECK(r.state == (calls == 4 ? "ok" : "cancelled") && host.received.empty(), r.state + " " + std::to_string(host.received.size()));
	}
	return finish("serial_exchange");
}
