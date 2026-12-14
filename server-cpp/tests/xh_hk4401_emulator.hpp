#pragma once

// An XH-HK4401 behind a pseudo-terminal, for the checks: it takes the three command forms of the protocol variants
// (docs/XH-HK4401.md) on the pty's master side, keeps the active channel, reports it as the variant does (a
// heartbeat, or only when its buttons are pressed), and misbehaves on request (silent, ignoring commands, noise,
// reports in pieces, a port that goes away and comes back). The command parser is written apart from the server's.
// What a real unit does where the sources disagree is not decided by these checks.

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

struct XhEmulator {
	using Clock = std::chrono::steady_clock;
	std::string path;

	std::atomic<int> variant{3};
	std::atomic<int> heartbeat_ms{100};      // 0: no heartbeat at all (variant 2 reports only on a button)
	std::atomic<int> apply_delay_ms{0};      // the time the switch takes to follow a command
	std::atomic<int> channel{1};
	// faults
	std::atomic<bool> ignore_commands{false};   // takes the command and does nothing, as a unit on another variant would
	std::atomic<bool> mute{false};              // says nothing at all
	std::atomic<bool> split_reports{false};     // each report in two pieces, 20 ms apart
	std::atomic<bool> noise{false};             // junk in front of each report
	std::atomic<bool> wrong_prefix{false};      // reports the other variants' way too (an extra "A" in front)
	std::atomic<bool> report_after_command{true};
	int commands = 0;               // commands taken
	std::string last_command;
	std::mutex mutex;

	explicit XhEmulator(std::string link) : path(std::move(link))
	{
		open_pty();
		thread_ = std::thread([this] { run(); });
	}
	~XhEmulator()
	{
		stop_ = true;
		thread_.join();
		close_pty();
		std::filesystem::remove(path);
	}
	void disconnect()
	{
		std::lock_guard lock(mutex);
		close_pty();
	}
	void reconnect()
	{
		std::lock_guard lock(mutex);
		close_pty();
		open_pty();
	}
	// A button on the switch.
	void press(int to)
	{
		std::lock_guard lock(mutex);
		channel = to;
		emit(Clock::now());
	}
	int active()
	{
		std::lock_guard lock(mutex);
		return channel;
	}
	template <typename F>
	auto with(F f)
	{
		std::lock_guard lock(mutex);
		return f();
	}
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
	std::string input_;
	struct Later {
		Clock::time_point when;
		std::string bytes;
	};
	std::vector<Later> later_;
	Clock::time_point next_beat_{};
	std::vector<std::pair<Clock::time_point, int>> apply_;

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
		apply_.clear();
	}
	void close_pty()
	{
		if (master_ >= 0) ::close(master_);
		if (slave_ >= 0) ::close(slave_);
		master_ = slave_ = -1;
	}
	// Under the lock.
	void emit(Clock::time_point now)
	{
		if (mute || master_ < 0) return;
		std::string r = std::string(variant == 1 || wrong_prefix ? "A" : "") + "G0" + std::to_string(channel) + "gA";
		if (noise) r = "\x01zz" + r;
		if (split_reports) {
			later_.push_back({now, r.substr(0, 3)});
			later_.push_back({now + std::chrono::milliseconds(20), r.substr(3)});
		} else {
			later_.push_back({now, r});
		}
	}
	// One whole command in the input, whichever variant's form: the digit it selects, 0 when none.
	int parse(std::size_t &used)
	{
		// "SW<n>\r\n" (variants 1 and 3), then for variant 1 the "AG0<n>gA" that follows is part of the command.
		if (input_.size() >= 2 && input_.compare(0, 2, "SW") == 0) {
			if (input_.size() < 5) return -1;
			int n = input_[2] - '0';
			used = 5;
			if (variant == 1) {
				if (input_.size() < 11) return -1;
				used = 11;
			}
			return n;
		}
		if (input_.size() >= 2 && input_.compare(0, 2, "G0") == 0) {
			if (input_.size() < 5) return -1;
			used = 5;
			return input_[2] - '0';
		}
		used = 1;
		return 0;
	}
	void run()
	{
		next_beat_ = Clock::now();
		while (!stop_) {
			{
				std::lock_guard lock(mutex);
				auto now = Clock::now();
				if (master_ >= 0) {
					char buf[64];
					ssize_t n = ::read(master_, buf, sizeof buf);
					if (n > 0) input_.append(buf, static_cast<std::size_t>(n));
					for (;;) {
						if (input_.empty()) break;
						std::size_t used = 0;
						int n2 = parse(used);
						if (n2 < 0) break;
						input_.erase(0, used);
						if (n2 >= 1 && n2 <= 4) {
							commands++;
							last_command = "select " + std::to_string(n2);
							if (!ignore_commands) apply_.push_back({now + std::chrono::milliseconds(apply_delay_ms), n2});
						}
					}
					for (auto it = apply_.begin(); it != apply_.end();) {
						if (it->first <= now) {
							channel = it->second;
							// Variant 2 says nothing of a change made over the UART.
							if (variant != 2 && report_after_command) emit(now);
							it = apply_.erase(it);
						} else {
							++it;
						}
					}
					if (heartbeat_ms > 0 && variant != 2 && now >= next_beat_) {
						emit(now);
						next_beat_ = now + std::chrono::milliseconds(heartbeat_ms);
					}
					for (auto it = later_.begin(); it != later_.end();) {
						if (it->when <= now) {
							(void)!::write(master_, it->bytes.data(), it->bytes.size());
							it = later_.erase(it);
						} else {
							++it;
						}
					}
				}
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
	}
};
