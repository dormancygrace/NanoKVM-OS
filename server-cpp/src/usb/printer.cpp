#include "usb/printer.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"
#include "common/log.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <string_view>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace nkos::usb::printer {
namespace {

constexpr char spool[] = "/var/lib/nanokvm/print-jobs";
constexpr char incoming[] = "/var/lib/nanokvm/print-jobs/.incoming";
constexpr char device[] = "/dev/g_printer0";
constexpr size_t max_bytes = 16 * 1024 * 1024;
constexpr size_t max_jobs = 4;
constexpr std::string_view signature = "%!PS";
int wake_fd = -1;
std::thread worker;
// Values are also translation keys. Only the USB reader writes this status.
std::atomic<const char *> problem{""};

struct Job {
	std::string name;
	int64_t size;
};

struct Queue {
	std::vector<Job> jobs;
	std::string problem;
};

bool job_name(std::string_view name)
{
	if (!name.starts_with("print-") || !name.ends_with(".ps") || name.size() <= 9 || name.size() > 30) return false;
	auto id = name.substr(6, name.size() - 9);
	return id.find_first_not_of("0123456789") == id.npos;
}

std::string path(std::string_view name) { return std::string(spool) + "/" + std::string(name); }

bool list(std::vector<Job> &jobs)
{
	DIR *dir = ::opendir(spool);
	if (!dir) return errno == ENOENT;
	bool ok;
	for (;;) {
		errno = 0;
		auto *entry = ::readdir(dir);
		if (!entry) {
			ok = errno == 0;
			break;
		}
		if (!job_name(entry->d_name)) continue;
		struct stat st{};
		if (::fstatat(::dirfd(dir), entry->d_name, &st, AT_SYMLINK_NOFOLLOW) < 0) {
			if (errno == ENOENT) continue;
			ok = false;
			break;
		}
		if (S_ISREG(st.st_mode)) jobs.push_back({entry->d_name, st.st_size});
	}
	::closedir(dir);
	return ok;
}

// One USB session carries a stream of back-to-back ASCII PostScript jobs. Control-D
// is the end-of-job byte of the standard printer protocol, independent of USB packets.
class Receiver {
public:
	~Receiver() { discard(); }

	void accept(std::string_view bytes)
	{
		while (!bytes.empty()) {
			auto end = bytes.find('\x04');
			append(bytes.substr(0, end));
			if (end == bytes.npos) break;
			finish();
			bytes.remove_prefix(end + 1);
		}
	}

private:
	int fd = -1;
	size_t header = 0, size = 0;
	bool rejected = false;

	void discard()
	{
		if (fd >= 0) {
			::close(fd);
			fd = -1;
			::unlink(incoming);
		}
	}

	void reject(const char *why)
	{
		discard();
		rejected = true;
		problem = why;
	}

	bool begin()
	{
		if (::mkdir(spool, 0700) != 0 && errno != EEXIST) return false;
		std::vector<Job> jobs;
		if (!list(jobs)) return false;
		if (jobs.size() >= max_jobs) {
			reject("full");
			return false;
		}
		fd = ::open(incoming, O_CREAT | O_TRUNC | O_WRONLY | O_NOFOLLOW | O_CLOEXEC, 0600);
		return fd >= 0;
	}

	void write_bytes(std::string_view data)
	{
		while (!data.empty()) {
			auto n = ::write(fd, data.data(), data.size());
			if (n < 0 && errno == EINTR) continue;
			if (n <= 0) return reject("storage");
			size += n;
			data.remove_prefix(n);
		}
	}

	void append(std::string_view data)
	{
		if (rejected || data.empty()) return;
		if (header == 0) {
			auto first = data.find_first_not_of("\r\n \t");
			if (first == data.npos) return;
			data.remove_prefix(first);
		}
		if (header < signature.size()) {
			size_t n = std::min(signature.size() - header, data.size());
			if (data.substr(0, n) != signature.substr(header, n)) return reject("format");
			header += n;
			data.remove_prefix(n);
			if (header < signature.size()) return;
			if (!begin()) {
				if (!rejected) reject("storage");
				return;
			}
			write_bytes(signature);
			if (rejected) return;
		}
		if (data.size() > max_bytes - size) return reject("large");
		write_bytes(data);
	}

	void finish()
	{
		if (fd >= 0) {
			auto id = std::chrono::duration_cast<std::chrono::microseconds>(
			              std::chrono::system_clock::now().time_since_epoch()).count();
			bool saved = ::fsync(fd) == 0;
			// link publishes a complete file without replacing any earlier job, even after a clock change.
			while (saved && ::link(incoming, path("print-" + std::to_string(id++) + ".ps").c_str()) != 0)
				if (errno != EEXIST) saved = false;
			problem = saved ? "" : "storage";
			discard();
		} else if (header && !rejected) problem = "format";
		header = size = 0;
		rejected = false;
	}
};

void receive(int fd)
{
	Receiver receiver;
	std::array<char, 16384> buffer;
	pollfd fds[] = {{wake_fd, POLLIN, 0}, {fd, POLLIN, 0}};
	for (;;) {
		if (::poll(fds, 2, 1000) < 0) {
			if (errno == EINTR) continue;
			break;
		}
		if (fds[0].revents || (fds[1].revents & (POLLERR | POLLHUP | POLLNVAL))) break;
		if (!(fds[1].revents & POLLIN)) continue;
		auto n = ::read(fd, buffer.data(), buffer.size());
		if (n < 0 && (errno == EAGAIN || errno == EINTR)) continue;
		if (n <= 0) break;
		receiver.accept({buffer.data(), static_cast<size_t>(n)});
	}
}

void run()
{
	::unlink(incoming); // unfinished job after a service restart
	int events = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
	bool watching = events >= 0 && ::inotify_add_watch(events, "/dev", IN_CREATE | IN_MOVED_TO) >= 0;
	pollfd fds[] = {{wake_fd, POLLIN, 0}, {events, POLLIN, 0}};
	for (;;) {
		int fd = ::open(device, O_RDWR | O_NONBLOCK | O_CLOEXEC);
		bool absent = fd < 0 && errno == ENOENT;
		if (fd >= 0) {
			receive(fd);
			::close(fd);
		}
		// A bound printer can exist before the host selects its configuration.
		int ret = ::poll(fds, 2, absent && watching ? -1 : 500);
		if (ret < 0 && errno == EINTR) continue;
		if (ret < 0 || fds[0].revents) break;
		if (fds[1].revents) {
			char changes[4096];
			while (::read(events, changes, sizeof changes) > 0) {}
		}
	}
	if (events >= 0) ::close(events);
}

} // namespace

void start()
{
	wake_fd = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
	if (wake_fd < 0) {
		problem = "storage";
		log::error("cannot initialize USB printer receiver");
		return;
	}
	worker = std::thread(run);
}

void stop()
{
	if (!worker.joinable()) return;
	eventfd_write(wake_fd, 1);
	worker.join();
	::close(wake_fd);
}

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	router.add("GET", "/api/vm/usb/printer/jobs", auth::guarded([](http::Request &req, http::Response &res) {
		http::defer(req, res, [](http::Response &out) {
			Queue queue;
			if (!list(queue.jobs)) return api::err(out, -1, "cannot read print queue");
			std::ranges::sort(queue.jobs, std::greater{}, &Job::name);
			queue.problem = problem.load();
			out.set_header("Cache-Control", "no-store");
			api::ok(out, queue);
		});
	}, admin));
	router.add("GET", "/api/vm/usb/printer/jobs/:name", auth::guarded([](http::Request &req, http::Response &res) {
		auto name = req.param("name");
		struct stat st{};
		if (!job_name(name) || ::lstat(path(name).c_str(), &st) || !S_ISREG(st.st_mode))
			return res.text(404, "print job not found");
		res.set_header("Content-Disposition", "attachment; filename=\"" + name + "\"");
		res.set_header("Cache-Control", "no-store");
		res.set_header("X-Content-Type-Options", "nosniff");
		res.content_type = "application/octet-stream";
		res.file = path(name);
		res.done = true;
	}, admin));
	router.add("DELETE", "/api/vm/usb/printer/jobs/:name", auth::guarded([](http::Request &req, http::Response &res) {
		auto name = req.param("name");
		if (!job_name(name)) return res.text(404, "print job not found");
		if (::unlink(path(name).c_str()) && errno != ENOENT) return api::err(res, -1, "cannot delete print job");
		api::ok(res);
	}, admin));
}

} // namespace nkos::usb::printer
