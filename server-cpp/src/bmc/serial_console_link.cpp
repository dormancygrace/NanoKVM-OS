// The console of IPMI's Serial over LAN: a port of the serial terminal (system/serial_terminal.hpp), which belongs to
// the event loop, for the IPMI service's thread.
#include "bmc/service.hpp"
#include "common/loop.hpp"
#include "system/serial_terminal.hpp"

#include <condition_variable>
#include <deque>

namespace nkos::bmc {

namespace {

using system::serial_terminal::Tap;

constexpr auto open_timeout = std::chrono::seconds(2);
constexpr auto retry = std::chrono::milliseconds(100);  // while the terminal's own queue is full
// A break waits this many times for the bytes before it; then it goes ahead of them, since it can be what gets a
// stuck host going.
constexpr int break_retries = 10;
// Written here and not yet by the loop: the terminal bounds its own queue, this bounds what is on the way to it.
constexpr std::size_t max_on_the_way = 4 << 10;

// One opened console, shared by the two threads.
struct Line {
	std::mutex mu;
	std::condition_variable opened;
	bool answered = false, closed = false;
	std::string error;
	std::function<void(std::string_view)> output;
	std::function<void()> ended;
	// For the loop to write, in this order; an empty one is a break, of which there is one at a time.
	std::deque<std::string> input;
	std::size_t waiting = 0;  // bytes in input
	bool breaking = false;    // a break is in input, or on the line
	int break_tries = 0;      // the loop's
	bool scheduled = false; // it will
	std::shared_ptr<Tap> tap;  // the loop's
};

void open_line(const std::shared_ptr<Line> &line, const system::serial_terminal::Settings &settings)
{
	std::lock_guard lock(line->mu);
	line->answered = true;
	if (!line->closed) {
		line->tap = system::serial_terminal::open_tap(settings, "IPMI Serial over LAN", {
			.output = [line](std::string_view data) {
				std::lock_guard lock(line->mu);
				if (!line->closed) line->output(data);
			},
			.ended = [line] {
				std::lock_guard lock(line->mu);
				line->tap = nullptr;
				if (!line->closed) line->ended();
			},
		}, line->error);
	}
	line->opened.notify_all();
}

void write_line(const std::shared_ptr<Line> &line)
{
	// It stays scheduled for as long as it runs or waits: a second one would write into the break.
	std::unique_lock lock(line->mu);
	auto wait = std::chrono::milliseconds(0);
	while (!line->closed && line->tap && !line->input.empty() && !wait.count()) {
		auto tap = line->tap;
		const std::string data = line->input.front();
		// Outside the lock: the device can end in it.
		lock.unlock();
		const bool taken = data.empty() ? tap->send_break(line->break_tries >= break_retries) : tap->write(data);
		lock.lock();
		if (data.empty()) line->break_tries = taken ? 0 : line->break_tries + 1;
		if (data.empty() && taken) {
			line->input.pop_front();
			// What follows is not written into the break.
			loop::after(system::serial_terminal::break_time, [line] {
				{
					std::lock_guard lock(line->mu);
					line->breaking = false;
				}
				write_line(line);
			});
			return;
		}
		if (!taken) wait = retry;
		else line->waiting -= data.size(), line->input.pop_front();
	}
	line->scheduled = wait.count() && !line->closed;
	if (line->scheduled) loop::after(wait, [line] { write_line(line); });
}

struct Port : ipmi::SerialConsole {
	system::serial_terminal::Settings settings;
	std::shared_ptr<Line> line;

	std::string open(std::function<void(std::string_view)> output, std::function<void()> ended) override
	{
		line = std::make_shared<Line>();
		line->output = std::move(output);
		line->ended = std::move(ended);
		loop::post([line = line, settings = settings] { open_line(line, settings); });
		std::unique_lock lock(line->mu);
		if (!line->opened.wait_for(lock, open_timeout, [&] { return line->answered; })) {
			line->closed = true;
			return "The server is busy; try again.";
		}
		return line->error;
	}
	bool write(std::string_view data, bool send_break) override
	{
		std::lock_guard lock(line->mu);
		if (line->waiting + data.size() > max_on_the_way || (send_break && line->breaking)) return false;
		if (send_break) {
			line->input.emplace_back();
			line->breaking = true;
		}
		if (!data.empty()) {
			line->input.emplace_back(data);
			line->waiting += data.size();
		}
		if (!line->scheduled) {
			line->scheduled = true;
			loop::post([line = line] { write_line(line); });
		}
		return true;
	}
	void close() override
	{
		if (!line) return;
		{
			std::lock_guard lock(line->mu);
			line->closed = true;
		}
		loop::post([line = std::move(line)] {
			std::unique_lock lock(line->mu);
			auto tap = std::exchange(line->tap, nullptr);
			lock.unlock();
			if (tap) tap->close();
		});
		line = nullptr;
	}
};

} // namespace

void link_serial_console()
{
	serial_console = [](const std::string &port, int baud) {
		auto console = std::make_shared<Port>();
		console->settings.device = port;
		// The USB serial port has no speed: the terminal always opens it with the default settings.
		if (!port.starts_with("/dev/ttyGS")) console->settings.baud = baud;
		return console;
	};
}

} // namespace nkos::bmc
