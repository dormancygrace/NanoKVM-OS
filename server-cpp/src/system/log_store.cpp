#include "system/log_store.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <dirent.h>
#include <fcntl.h>
#include <optional>
#include <sys/stat.h>
#include <unistd.h>

namespace nkos::system::logs {

namespace {

// The bytes written: fewer than given only when tmpfs is full.
std::size_t write_all(int fd, std::string_view data)
{
	std::size_t done = 0;
	while (done < data.size()) {
		ssize_t n = ::write(fd, data.data() + done, data.size() - done);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		done += static_cast<std::size_t>(n);
	}
	return done;
}

struct File {
	int fd = -1;
	struct stat st{};

	explicit File(const std::string &path) : fd(::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC))
	{
		if (fd >= 0 && (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode))) {
			::close(fd);
			fd = -1;
		}
	}
	~File()
	{
		if (fd >= 0) ::close(fd);
	}
	File(const File &) = delete;
	File &operator=(const File &) = delete;
};

// Copies whole lines from offset on and returns where it stopped. At most what the store holds, the newest.
std::uint64_t copy_lines(const File &file, std::uint64_t offset, Store &out)
{
	auto size = static_cast<std::uint64_t>(file.st.st_size);
	if (offset > size) offset = 0;  // truncated by hand
	bool cut = size - offset > out.limit();
	if (cut) offset = size - out.limit();
	std::string data;
	std::array<char, 16384> buffer;
	while (true) {
		ssize_t n = ::pread(file.fd, buffer.data(), buffer.size(), static_cast<off_t>(offset + data.size()));
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) return offset;
		data.append(buffer.data(), static_cast<std::size_t>(n));
		auto last = data.rfind('\n');
		if (last == std::string::npos) {
			if (data.size() < 4 * buffer.size()) continue;
			last = data.size() - 1;  // no log line is this long: not left waiting for its end
		}
		std::string_view lines(data.data(), last + 1);
		if (cut) lines.remove_prefix(std::min(lines.size(), lines.find('\n') + 1));
		cut = false;
		out.append(lines);
		offset += last + 1;
		data.clear();
	}
}

} // namespace

Store::Store(std::string dir, std::string name, std::size_t limit) : prefix(dir + "/" + name + "."), part_limit(limit / files)
{
	if (DIR *d = ::opendir(dir.c_str())) {
		while (dirent *e = ::readdir(d)) {
			std::string_view file = e->d_name;
			if (!file.starts_with(name + ".")) continue;
			file.remove_prefix(name.size() + 1);
			Part part;
			auto [end, error] = std::from_chars(file.data(), file.data() + file.size(), part.at);
			struct stat st{};
			if (error != std::errc{} || end != file.data() + file.size() || ::stat(path(part).c_str(), &st) != 0) continue;
			part.size = static_cast<std::size_t>(st.st_size);
			parts.push_back(part);
		}
		::closedir(d);
	}
	std::sort(parts.begin(), parts.end(), [](const Part &a, const Part &b) { return a.at < b.at; });
	if (parts.empty()) next();
	else fd = ::open(path(parts.back()).c_str(), O_WRONLY | O_APPEND | O_CLOEXEC);
}

Store::~Store()
{
	if (fd >= 0) ::close(fd);
}

std::string Store::path(const Part &part) const { return prefix + std::to_string(part.at); }

// The next file; the oldest goes when there are enough.
bool Store::next()
{
	Part part;
	if (!parts.empty()) part.at = parts.back().at + parts.back().size;
	while (parts.size() >= files) {
		::unlink(path(parts.front()).c_str());
		parts.pop_front();
	}
	int file = ::open(path(part).c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | O_CLOEXEC, 0600);
	if (file < 0) return false;
	if (fd >= 0) ::close(fd);
	fd = file;
	parts.push_back(part);
	return true;
}

void Store::append(std::string_view text)
{
	std::lock_guard lock(mutex);
	while (!text.empty() && fd >= 0) {
		Part &part = parts.back();
		std::size_t room = part_limit - std::min(part_limit, part.size), take = text.size();
		if (take > room) {
			auto line = text.substr(0, room).rfind('\n');
			if (line == std::string_view::npos && part.size > 0) {
				if (!next()) return;
				continue;
			}
			take = line == std::string_view::npos ? room : line + 1;
		}
		std::size_t written = write_all(fd, text.substr(0, take));
		part.size += written;
		if (written < take) return;
		text.remove_prefix(take);
		if (!text.empty() && !next()) return;
	}
}

std::uint64_t Store::begin() const
{
	std::lock_guard lock(mutex);
	return parts.empty() ? 0 : parts.front().at;
}

std::uint64_t Store::end() const
{
	std::lock_guard lock(mutex);
	return parts.empty() ? 0 : parts.back().at + parts.back().size;
}

std::string Store::read(std::uint64_t &from) const
{
	std::lock_guard lock(mutex);
	if (parts.empty()) return "";
	from = std::max(from, parts.front().at);
	std::uint64_t to = parts.back().at + parts.back().size;
	std::string out;
	if (from >= to) return out;
	out.reserve(static_cast<std::size_t>(to - from));
	for (const auto &part : parts) {
		if (part.at + part.size <= from) continue;
		std::size_t skip = from > part.at ? static_cast<std::size_t>(from - part.at) : 0, have = out.size();
		out.resize(have + part.size - skip);
		int file = ::open(path(part).c_str(), O_RDONLY | O_CLOEXEC);
		ssize_t n = file < 0 ? -1 : ::pread(file, out.data() + have, part.size - skip, static_cast<off_t>(skip));
		if (file >= 0) ::close(file);
		if (n != static_cast<ssize_t>(part.size - skip)) return out.resize(have), out;
	}
	return out;
}

bool copy_syslog(const std::string &dir, FileCursor &cursor, Store &out)
{
	// Opened in this order, a rotation in between shows the same file twice, and the new one waits for the next copy.
	File now(dir + "/messages"), before(dir + "/messages.0");
	if (now.fd < 0) return false;
	if (now.st.st_ino != cursor.inode) {
		if (before.fd >= 0 && before.st.st_ino != now.st.st_ino)
			copy_lines(before, before.st.st_ino == cursor.inode ? cursor.offset : 0, out);
		cursor = {now.st.st_ino, 0};
	}
	cursor.offset = copy_lines(now, cursor.offset, out);
	return true;
}

std::string kernel_line(std::string_view record, std::uint64_t &sequence)
{
	// "priority,sequence,microseconds,flags[,...];text\n", then lines of properties.
	auto semicolon = record.find(';');
	if (semicolon == std::string_view::npos) return "";
	std::uint64_t head[3] = {};
	const char *at = record.data(), *stop = record.data() + semicolon;
	for (auto &number : head) {
		auto [end, error] = std::from_chars(at, stop, number);
		if (error != std::errc{} || end == stop || *end != ',') return "";
		at = end + 1;
	}
	sequence = head[1];
	record.remove_prefix(semicolon + 1);
	record = record.substr(0, record.find('\n'));
	char prefix[64];
	std::snprintf(prefix, sizeof prefix, "<%llu>[%5llu.%06llu] ", static_cast<unsigned long long>(head[0]),
	              static_cast<unsigned long long>(head[2] / 1000000), static_cast<unsigned long long>(head[2] % 1000000));
	std::string out = prefix;
	for (std::size_t i = 0; i < record.size(); i++) {
		// A line break within a message, and a backslash.
		if (record.substr(i, 4) == "\\x0a") out += '\n', out += prefix, i += 3;
		else if (record.substr(i, 4) == "\\x5c") out += '\\', i += 3;
		else out += record[i];
	}
	return out + "\n";
}

KernelLog::~KernelLog()
{
	if (fd >= 0) ::close(fd);
}

bool KernelLog::copy(std::uint64_t &next, Store &out)
{
	if (fd < 0) fd = ::open("/dev/kmsg", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) return false;
	std::string lines;
	std::array<char, 8192> record;
	while (true) {
		ssize_t n = ::read(fd, record.data(), record.size());
		// EPIPE: records were overwritten before they were read; the next read has the oldest left.
		if (n < 0 && (errno == EINTR || errno == EPIPE)) continue;
		if (n <= 0) break;
		std::uint64_t sequence = 0;
		std::string line = kernel_line({record.data(), static_cast<std::size_t>(n)}, sequence);
		if (line.empty() || sequence < next) continue;
		next = sequence + 1;
		lines += line;
	}
	out.append(lines);
	return true;
}

} // namespace nkos::system::logs
