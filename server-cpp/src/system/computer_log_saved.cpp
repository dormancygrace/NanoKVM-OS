#include "system/computer_log_saved.hpp"

#include "common/fs.hpp"
#include "config/config.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <dirent.h>
#include <filesystem>
#include <format>
#include <iterator>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <utility>
#include <zlib.h>

namespace nkos::system::computer_log {

namespace {

using namespace std::chrono_literals;

// Signs of one crash come within this time; those the computer writes after its restart belong to it however late.
constexpr auto together = 10min;
// What the agent sends so soon after a sign of a crash may be from before it, or the sign was wrong. An agent without
// news sends every 30 seconds, so one that runs is heard soon after this time too.
constexpr auto settles = 45s;
constexpr std::string_view suffix = ".gz";

std::string compress(std::string_view data)
{
	z_stream z{};
	if (deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) return {};
	std::string out(deflateBound(&z, data.size()), '\0');
	z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(data.data()));
	z.avail_in = static_cast<uInt>(data.size());
	z.next_out = reinterpret_cast<Bytef *>(out.data());
	z.avail_out = static_cast<uInt>(out.size());
	const bool ok = deflate(&z, Z_FINISH) == Z_STREAM_END;
	out.resize(ok ? z.total_out : 0);
	deflateEnd(&z);
	return out;
}

std::optional<std::string> decompress(std::string_view data, std::size_t limit)
{
	z_stream z{};
	if (inflateInit2(&z, 15 + 16) != Z_OK) return std::nullopt;
	std::string out;
	z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(data.data()));
	z.avail_in = static_cast<uInt>(data.size());
	int result = Z_OK;
	while (result == Z_OK && out.size() <= limit) {
		const auto had = out.size();
		out.resize(had + 256 * 1024);
		z.next_out = reinterpret_cast<Bytef *>(out.data() + had);
		z.avail_out = static_cast<uInt>(out.size() - had);
		result = inflate(&z, Z_NO_FLUSH);
		out.resize(out.size() - z.avail_out);
	}
	inflateEnd(&z);
	if (result != Z_STREAM_END || out.size() > limit) return std::nullopt;
	return out;
}

} // namespace

std::string_view crash_sign(const Record &record, bool &restarted)
{
	restarted = record.via == "agent";
	if (!restarted) return record.via == "netconsole" && record.text.contains("Kernel panic - not syncing") ? "panic" : "";
	if (record.source == "Microsoft-Windows-Kernel-Power" && record.code == "41") return "restart";
	if (record.source == "EventLog" && record.code == "6008") return "restart";
	// The report of macOS, as its agent sends it.
	return record.source == "kernel" && record.level == 2 && record.text.starts_with("Kernel panic: ") ? "panic" : "";
}

Crashes::Sign Crashes::sign(std::string_view kind, bool restarted, std::int64_t ms, Clock::time_point now)
{
	if (last && (now - last->at < together || (restarted && last->open))) return {last->id, false};
	last = Crash{std::format("{}-{}", ms, kind), now, true, restarted};
	return {last->id, true};
}

bool Crashes::heard(Clock::time_point now)
{
	return last && last->open && now - last->at > settles && !std::exchange(last->back, true);
}

void Crashes::done(const std::string &id)
{
	if (last && last->id == id) last->open = false;
}

std::optional<std::int64_t> crash_time(std::string_view id)
{
	const auto dash = id.find('-');
	if (dash == std::string_view::npos || dash > 15 || std::ranges::find(kinds, id.substr(dash + 1)) == std::end(kinds))
		return std::nullopt;
	std::int64_t ms = 0;
	auto [end, error] = std::from_chars(id.data(), id.data() + dash, ms);
	if (error != std::errc{} || end != id.data() + dash || ms < 0) return std::nullopt;
	return ms;
}

std::vector<Saved> Files::list() const
{
	std::vector<Saved> out;
	DIR *d = ::opendir(dir.c_str());
	if (!d) return out;
	while (dirent *entry = ::readdir(d)) {
		std::string_view name = entry->d_name;
		if (!name.ends_with(suffix)) continue;
		const std::string id(name.substr(0, name.size() - suffix.size()));
		const auto time = crash_time(id);
		struct stat st{};
		if (time && ::lstat((dir + "/" + entry->d_name).c_str(), &st) == 0 && S_ISREG(st.st_mode))
			out.push_back({id, id.substr(id.find('-') + 1), *time, static_cast<std::uint64_t>(st.st_size)});
	}
	::closedir(d);
	std::ranges::sort(out, [](const auto &a, const auto &b) { return std::tie(a.time, a.id) > std::tie(b.time, b.id); });
	return out;
}

std::string Files::save(const std::string &id, std::string_view lines) const
{
	if (!crash_time(id)) return "no such crash";
	std::error_code ignored;
	std::filesystem::create_directories(std::filesystem::path(dir).parent_path(), ignored);
	::mkdir(dir.c_str(), 0700);
	const std::string data = compress(lines);
	struct statvfs fs{};
	if (::statvfs(dir.c_str(), &fs) != 0) return "the folder cannot be made";
	if (static_cast<std::uint64_t>(fs.f_bavail) * fs.f_frsize < data.size() + reserve) return "there is not enough space";
	if (data.empty() || !config::atomic_write(dir + "/" + id + std::string(suffix), data, 0600)) return "the file cannot be written";
	auto files = list();
	for (std::size_t i = kept; i < files.size(); i++) (void)remove(files[i].id);
	return {};
}

std::string Files::add(const std::string &id, std::string_view lines) const
{
	auto before = read(id);
	if (!before) return "the file cannot be read";
	if (lines.size() > max_more) lines = lines.substr(0, lines.rfind('\n', max_more - 1) + 1);
	return save(id, *before + std::string(lines));
}

std::optional<std::string> Files::read(const std::string &id) const
{
	if (!crash_time(id)) return std::nullopt;
	auto data = fs::read_file(dir + "/" + id + std::string(suffix));
	return data ? decompress(*data, max_file) : std::nullopt;
}

bool Files::remove(const std::string &id) const
{
	return crash_time(id) && (::unlink((dir + "/" + id + std::string(suffix)).c_str()) == 0 || errno == ENOENT);
}

} // namespace nkos::system::computer_log
