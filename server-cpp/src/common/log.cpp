#include "common/log.hpp"

#include <atomic>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>

namespace nkos::log {

namespace {
std::atomic<Level> current{Level::info};
std::mutex out;
void (*sink)(std::string_view) = nullptr;

const char *label(Level level)
{
	switch (level) {
	case Level::debug: return "debug";
	case Level::info: return "info";
	case Level::warn: return "warn";
	case Level::error: return "error";
	}
	return "info";
}
} // namespace

void set_sink(void (*s)(std::string_view)) { sink = s; }

void set_level(Level level) { current.store(level, std::memory_order_relaxed); }

void set_level(std::string_view name)
{
	if (name == "debug") set_level(Level::debug);
	else if (name == "warn" || name == "warning") set_level(Level::warn);
	else if (name == "error") set_level(Level::error);
	else set_level(Level::info);
}

bool enabled(Level level) { return level >= current.load(std::memory_order_relaxed); }

void write(Level level, std::string_view message)
{
	timespec ts{};
	clock_gettime(CLOCK_REALTIME, &ts);
	tm t{};
	gmtime_r(&ts.tv_sec, &t);
	char stamp[32];
	std::strftime(stamp, sizeof stamp, "%Y-%m-%dT%H:%M:%S", &t);
	std::lock_guard lock(out);
	char head[96];
	int n = std::snprintf(head, sizeof head, "time=\"%s.%03ldZ\" level=%s msg=\"", stamp, ts.tv_nsec / 1000000, label(level));
	std::string line(head, static_cast<std::size_t>(n));
	line.append(message);
	// Messages carry text of others (a program's output, a peer's version): no control character of it, C1 included,
	// starts a line that looks like an entry of its own or reaches the terminal of who reads the log.
	for (auto i = static_cast<std::size_t>(n); i < line.size(); i++) {
		auto byte = [&](std::size_t at) { return at < line.size() ? static_cast<unsigned char>(line[at]) : 0; };
		if (byte(i) < 0x20 || byte(i) == 0x7f) line[i] = ' ';
		else if (byte(i) == 0xc2 && byte(i + 1) >= 0x80 && byte(i + 1) <= 0x9f) line[i] = line[i + 1] = ' ';
	}
	line += "\"\n";
	std::fwrite(line.data(), 1, line.size(), stdout);
	std::fflush(stdout);
	if (sink) sink(line);
}

} // namespace nkos::log
