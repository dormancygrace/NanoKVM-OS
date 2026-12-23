// The console of IPMI's Serial over LAN: a port of the serial terminal (system/serial_terminal.hpp), which belongs to
// the event loop, for the IPMI service's thread.
#include "bmc/service.hpp"
#include "common/loop.hpp"
#include "system/serial_terminal.hpp"

#include <condition_variable>

namespace nkos::bmc {

namespace {

using system::serial_terminal::Tap;

constexpr auto open_timeout = std::chrono::seconds(2);
constexpr auto retry = std::chrono::milliseconds(100);  // while the terminal's own queue is full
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
	std::string input;      // for the loop to write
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
	std::shared_ptr<Tap> tap;
	std::string data;
	{
		std::lock_guard lock(line->mu);
		line->scheduled = false;
		if (line->closed || !line->tap) return;
		tap = line->tap;
		data = line->input;
	}
	// Outside the lock: the device can end in it.
	const bool taken = tap->write(data);
	std::lock_guard lock(line->mu);
	if (taken) line->input.erase(0, data.size());
	if (line->input.empty() || line->scheduled) return;
	line->scheduled = true;
	loop::after(retry, [line] { write_line(line); });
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
	bool write(std::string_view data) override
	{
		std::lock_guard lock(line->mu);
		const bool room = line->input.size() + data.size() <= max_on_the_way;
		if (room) line->input.append(data);
		if (room && !line->scheduled) {
			line->scheduled = true;
			loop::post([line = line] { write_line(line); });
		}
		return room;
	}
	void send_break() override
	{
		loop::post([line = line] {
			std::unique_lock lock(line->mu);
			auto tap = line->closed ? nullptr : line->tap;
			lock.unlock();
			if (tap) tap->send_break();
		});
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
