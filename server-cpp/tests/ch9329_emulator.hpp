#pragma once

// A CH9329 behind a pseudo-terminal, for the checks: it takes the chip's command frames on the pty's master side and
// answers as the protocol document says the chip does, keeps what a computer behind the chip would see (keys down,
// buttons, pointer, wheel, LEDs), and misbehaves on request (late, lost, corrupted, split, foreign answers; a dead
// or reset chip; a port that goes away and comes back). Its frame parser is written apart from the server's codec,
// so the two check each other. Nothing here knows the real chip beyond the document: what the hardware does where
// the document is silent is not decided by these checks.

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <mutex>
#include <poll.h>
#include <pty.h>
#include <string>
#include <termios.h>
#include <thread>
#include <unistd.h>
#include <vector>

struct Ch9329Emulator {
	using Bytes = std::vector<std::uint8_t>;
	using Clock = std::chrono::steady_clock;

	// The device the server opens: a symbolic link to the current pty (a reconnect makes a new one).
	std::string path;

	// --- what the chip is ---
	std::uint8_t address = 0, version = 0x31;
	std::uint8_t work_mode = 0x80;   // by pins: keyboard and mouse
	bool usb_connected = true;
	std::uint8_t leds = 0;
	int baud = 0;        // > 0: answers take the time the frames take on a wire of this rate
	int latency_ms = 0;  // the chip's own time to answer
	bool config_extra_bytes = false;  // the firmware that answers GET_PARA_CFG with 15 bytes too many

	// --- faults, each for the next command(s) ---
	int lose_answers = 0;       // carried out, not answered
	int ignore_commands = 0;    // not carried out, not answered (the frame was lost on the way in)
	int delay_answer_ms = 0;    // the next answer comes this late (the chip goes on meanwhile)
	int corrupt_answers = 0;    // the answer's checksum is wrong
	int foreign_address = 0;    // the answer carries another chip's address
	int wrong_command = 0;      // the answer is for another command
	int split_answers = 0;      // the answer comes in two pieces, 30 ms apart
	int garbage_before = 0;     // stray bytes (a header look-alike among them) before the answer
	int extra_frame_after = 0;  // a frame of the chip's own (custom HID data) right behind the answer
	std::uint8_t refuse_status = 0;  // != 0 with refuse: the next commands are refused with this status
	int refuse = 0;
	bool dead = false;          // answers nothing at all

	// --- what the computer sees ---
	std::uint8_t keyboard[8] = {};
	std::uint8_t relative_buttons = 0, absolute_buttons = 0;
	int absolute_x = -1, absolute_y = -1;
	long relative_dx = 0, relative_dy = 0, wheel = 0;
	std::uint8_t media[3] = {}, acpi = 0;
	std::vector<Bytes> history;  // every command carried out: command code, then its data
	int commands = 0, bad_frames = 0, keyboard_reports = 0, relative_reports = 0, absolute_reports = 0, info_requests = 0;
	// The longest run of mouse reports with a keyboard report waiting behind them is the test's to measure: the
	// order of arrival is the history.

	std::mutex mutex;

	explicit Ch9329Emulator(std::string link) : path(std::move(link))
	{
		open_pty();
		thread_ = std::thread([this] { run(); });
	}
	~Ch9329Emulator()
	{
		stop_ = true;
		thread_.join();
		close_pty();
		std::filesystem::remove(path);
	}

	// The cable is pulled: the server's descriptor reads a hangup.
	void disconnect()
	{
		std::lock_guard lock(mutex);
		close_pty();
	}
	// A cable again, and a chip that was power-cycled: nothing held, the pointer nowhere.
	void reconnect()
	{
		std::lock_guard lock(mutex);
		close_pty();
		reset_state();
		open_pty();
	}
	// The chip restarted (its state is gone), the cable stayed.
	void reset_chip()
	{
		std::lock_guard lock(mutex);
		reset_state();
	}
	bool keys_up()
	{
		std::lock_guard lock(mutex);
		for (auto b : keyboard)
			if (b) return false;
		return true;
	}
	bool all_up()
	{
		if (!keys_up()) return false;
		std::lock_guard lock(mutex);
		return !relative_buttons && !absolute_buttons && !media[0] && !media[1] && !media[2] && !acpi;
	}
	template <typename F>
	auto with(F f)
	{
		std::lock_guard lock(mutex);
		return f();
	}
	// Waits until condition() (under the lock) or timeout.
	template <typename F>
	bool until(F condition, std::chrono::milliseconds timeout = std::chrono::milliseconds(3000))
	{
		auto deadline = Clock::now() + timeout;
		for (;;) {
			{
				std::lock_guard lock(mutex);
				if (condition()) return true;
			}
			if (Clock::now() >= deadline) return false;
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
	}

private:
	int master_ = -1, slave_ = -1;
	std::atomic<bool> stop_{false};
	std::thread thread_;
	Bytes input_;
	Clock::time_point last_byte_{};
	struct Later {
		Clock::time_point when;
		Bytes bytes;
	};
	std::vector<Later> later_;

	void open_pty()
	{
		char name[128];
		if (::openpty(&master_, &slave_, name, nullptr, nullptr) != 0) return;
		termios t{};
		::tcgetattr(slave_, &t);
		::cfmakeraw(&t);
		::tcsetattr(slave_, TCSANOW, &t);
		::fcntl(master_, F_SETFL, ::fcntl(master_, F_GETFL) | O_NONBLOCK);
		std::string tmp = path + ".new";
		std::filesystem::remove(tmp);
		std::filesystem::create_symlink(name, tmp);
		std::filesystem::rename(tmp, path);
		input_.clear();
		later_.clear();
	}
	void close_pty()
	{
		if (master_ >= 0) ::close(master_);
		if (slave_ >= 0) ::close(slave_);
		master_ = slave_ = -1;
	}
	void reset_state()
	{
		std::memset(keyboard, 0, sizeof keyboard);
		relative_buttons = absolute_buttons = 0;
		absolute_x = absolute_y = -1;
		std::memset(media, 0, sizeof media);
		acpi = 0;
	}
	static std::uint8_t sum(const Bytes &b)
	{
		unsigned s = 0;
		for (auto x : b) s += x;
		return static_cast<std::uint8_t>(s);
	}
	static Bytes frame(std::uint8_t addr, std::uint8_t cmd, const Bytes &data)
	{
		Bytes f = {0x57, 0xAB, addr, cmd, static_cast<std::uint8_t>(data.size())};
		f.insert(f.end(), data.begin(), data.end());
		f.push_back(sum(f));
		return f;
	}
	void send_at(Clock::time_point when, Bytes bytes) { later_.push_back({when, std::move(bytes)}); }

	// One good command frame: carried out, and its answer scheduled.
	void command(std::uint8_t addr, std::uint8_t cmd, const Bytes &data, std::size_t frame_size)
	{
		commands++;
		if (dead) return;
		// A chip with an address of its own takes its address and the broadcast; one at 0 takes every address.
		if (address != 0 && addr != address && addr != 0xFF) return;
		if (ignore_commands > 0) {
			ignore_commands--;
			return;
		}
		Bytes answer;
		std::uint8_t status = 0;
		bool executed = true;
		if (refuse > 0) {
			refuse--;
			status = refuse_status ? refuse_status : 0xE6;
			executed = false;
		}
		int mode = work_mode & 3;
		bool has_keyboard = mode != 3, has_mouse = mode == 0 || mode == 2;
		if (executed) {
			switch (cmd) {
			case 0x01:
				info_requests++;
				answer = frame(address, 0x81, {version, static_cast<std::uint8_t>(usb_connected ? 1 : 0), leds, 0, 0, 0, 0, 0});
				break;
			case 0x02:
				if (data.size() != 8) status = 0xE5;
				else if (!has_keyboard) status = 0xE6;
				else {
					std::memcpy(keyboard, data.data(), 8);
					keyboard_reports++;
				}
				break;
			case 0x03:
				if (!has_mouse) status = 0xE6;  // the modes with a mouse are the ones with media keys
				else if (data.size() == 2 && data[0] == 0x01) acpi = data[1];
				else if (data.size() == 4 && data[0] == 0x02) std::memcpy(media, data.data() + 1, 3);
				else status = 0xE5;
				break;
			case 0x04:
				if (data.size() != 7 || data[0] != 0x02) status = 0xE5;
				else if (!has_mouse) status = 0xE6;
				else {
					absolute_buttons = data[1];
					absolute_x = data[2] | data[3] << 8;
					absolute_y = data[4] | data[5] << 8;
					wheel += static_cast<std::int8_t>(data[6]);
					absolute_reports++;
				}
				break;
			case 0x05:
				if (data.size() != 5 || data[0] != 0x01) status = 0xE5;
				else if (!has_mouse) status = 0xE6;
				else {
					relative_buttons = data[1];
					relative_dx += static_cast<std::int8_t>(data[2]);
					relative_dy += static_cast<std::int8_t>(data[3]);
					wheel += static_cast<std::int8_t>(data[4]);
					relative_reports++;
				}
				break;
			case 0x08: {
				Bytes c(50, 0);
				c[0] = work_mode;
				c[1] = 0x80;
				c[2] = address;
				std::uint32_t b = baud > 0 ? static_cast<std::uint32_t>(baud) : 9600;
				c[3] = b >> 24, c[4] = b >> 16, c[5] = b >> 8, c[6] = b;
				c[7] = 0x08;
				c[10] = 0x03;
				c[11] = 0x86, c[12] = 0x1A, c[13] = 0x29, c[14] = 0xE1;
				c[18] = 0x01;
				c[20] = 0x0D;
				answer = frame(address, 0x88, c);
				if (config_extra_bytes) {
					// LEN still says 50; 15 more bytes sit before a sum over all of them.
					answer.pop_back();
					answer.insert(answer.end(), 15, 0x5A);
					answer.push_back(sum(answer));
				}
				break;
			}
			default:
				status = 0xE3;
				break;
			}
			if (status == 0 && answer.empty()) history.push_back([&] {
				Bytes h = {cmd};
				h.insert(h.end(), data.begin(), data.end());
				return h;
			}());
		}
		if (answer.empty()) answer = status ? frame(address, cmd | 0xC0, {status}) : frame(address, cmd | 0x80, {0x00});
		if (lose_answers > 0) {
			lose_answers--;
			return;
		}
		if (corrupt_answers > 0) {
			corrupt_answers--;
			answer.back() ^= 0x55;
		}
		if (foreign_address > 0) {
			foreign_address--;
			answer[2] = 0x7E;
			answer.back() = 0;
			answer.pop_back();
			answer.push_back(sum(answer));
		}
		if (wrong_command > 0) {
			wrong_command--;
			answer[3] = static_cast<std::uint8_t>(answer[3] == 0x85 ? 0x84 : 0x85);
			answer.pop_back();
			answer.push_back(sum(answer));
		}
		if (garbage_before > 0) {
			garbage_before--;
			Bytes g = {0x00, 0x57, 0xAB, 0x00, 0x82, 0x7F, 0x57, 0x13};  // a header that leads nowhere
			answer.insert(answer.begin(), g.begin(), g.end());
		}
		if (extra_frame_after > 0) {
			extra_frame_after--;
			Bytes extra = frame(address, 0x87, {0xDE, 0xAD});
			answer.insert(answer.end(), extra.begin(), extra.end());
		}
		auto when = Clock::now() + std::chrono::milliseconds(latency_ms);
		if (baud > 0) when += std::chrono::microseconds((frame_size + answer.size()) * 10 * 1000000ull / baud);
		if (delay_answer_ms > 0) {
			when += std::chrono::milliseconds(delay_answer_ms);
			delay_answer_ms = 0;
		}
		if (split_answers > 0 && answer.size() > 3) {
			split_answers--;
			send_at(when, Bytes(answer.begin(), answer.begin() + 3));
			send_at(when + std::chrono::milliseconds(30), Bytes(answer.begin() + 3, answer.end()));
		} else {
			send_at(when, std::move(answer));
		}
	}

	void parse()
	{
		for (;;) {
			while (!input_.empty() && input_[0] != 0x57) input_.erase(input_.begin());
			if (input_.size() < 2) return;
			if (input_[1] != 0xAB) {
				input_.erase(input_.begin());
				continue;
			}
			if (input_.size() < 5) return;
			std::size_t n = input_[4];
			if (n > 64) {
				bad_frames++;
				input_.erase(input_.begin());
				continue;
			}
			if (input_.size() < 6 + n) return;
			Bytes body(input_.begin(), input_.begin() + 5 + n);
			std::uint8_t got = input_[5 + n], addr = input_[2], cmd = input_[3];
			Bytes data(input_.begin() + 5, input_.begin() + 5 + n);
			input_.erase(input_.begin(), input_.begin() + 6 + n);
			if (sum(body) != got) {
				bad_frames++;
				if (!dead) send_at(Clock::now(), frame(address, cmd | 0xC0, {0xE4}));
				continue;
			}
			command(addr, cmd, data, 6 + n);
		}
	}

	void run()
	{
		while (!stop_) {
			pollfd p{-1, POLLIN, 0};
			{
				std::lock_guard lock(mutex);
				p.fd = master_;
			}
			if (p.fd < 0) {
				std::this_thread::sleep_for(std::chrono::milliseconds(2));
				continue;
			}
			::poll(&p, 1, 1);
			std::lock_guard lock(mutex);
			if (master_ != p.fd) continue;
			std::uint8_t buf[256];
			ssize_t n = ::read(master_, buf, sizeof buf);
			auto now = Clock::now();
			if (n > 0) {
				input_.insert(input_.end(), buf, buf + n);
				last_byte_ = now;
				parse();
			} else if (!input_.empty() && now - last_byte_ > std::chrono::milliseconds(20)) {
				// A frame that stopped in the middle: the chip gives it up.
				bad_frames++;
				input_.clear();
			}
			for (std::size_t i = 0; i < later_.size();) {
				if (later_[i].when > now) {
					i++;
					continue;
				}
				(void)!::write(master_, later_[i].bytes.data(), later_[i].bytes.size());
				later_.erase(later_.begin() + i);
			}
		}
	}
};
