#include "system/serial_ports.hpp"

#include "api/response.hpp"
#include "auth/session.hpp"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <map>
#include <mutex>
#include <signal.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

namespace nkos::system::serial_ports {

namespace {

struct Owner {
	std::uint64_t id;
	std::string device, owner;
	Hold hold;
};

std::mutex mutex;
std::map<std::string, Owner> owners;  // by the device's real name
std::uint64_t next_id = 1;

// The device every name of it leads to: the target of symlinks when the device exists, else the name itself
// (a port that is not there yet is still one port).
std::string key_of(const std::string &device)
{
	char resolved[PATH_MAX];
	if (::realpath(device.c_str(), resolved)) return resolved;
	return device;
}

std::string conflict_text(const std::string &device, const Owner &o)
{
	return device + (o.hold == Hold::service ? " is reserved by " : " is in use by ") + o.owner;
}

} // namespace

Lease::Lease(Lease &&other) noexcept : id_(other.id_), device_(std::move(other.device_))
{
	other.id_ = 0;
}

Lease &Lease::operator=(Lease &&other) noexcept
{
	if (this != &other) {
		release();
		id_ = other.id_;
		device_ = std::move(other.device_);
		other.id_ = 0;
	}
	return *this;
}

void Lease::release()
{
	if (!id_) return;
	std::lock_guard lock(mutex);
	std::erase_if(owners, [&](const auto &o) { return o.second.id == id_; });
	id_ = 0;
}

Lease acquire(const std::string &device, std::string owner, Hold hold, std::string &error)
{
	Lease lease;
	if (device.empty()) {
		error = "no serial port is selected";
		return lease;
	}
	std::string key = key_of(device);
	std::lock_guard lock(mutex);
	if (auto it = owners.find(key); it != owners.end()) {
		error = conflict_text(device, it->second);
		return lease;
	}
	lease.id_ = next_id++;
	lease.device_ = device;
	owners[key] = {lease.id_, device, std::move(owner), hold};
	error.clear();
	return lease;
}

std::string owner(const std::string &device)
{
	std::string key = key_of(device);
	std::lock_guard lock(mutex);
	auto it = owners.find(key);
	return it == owners.end() ? "" : it->second.owner;
}

std::string conflict(const std::string &device)
{
	std::string key = key_of(device);
	std::lock_guard lock(mutex);
	auto it = owners.find(key);
	return it == owners.end() ? "" : conflict_text(device, it->second);
}

std::string external_holder(const std::string &device)
{
	std::string key = key_of(device);
	std::string path = lock_dir + "/LCK.." + key.substr(key.rfind('/') + 1);
	std::ifstream in(path);
	if (!in) return {};
	// HDB UUCP lock files: the pid as ten characters of decimal text (some programs write it in binary).
	std::string text((std::istreambuf_iterator<char>(in)), {});
	long pid = 0;
	if (text.size() == sizeof(int) && text.find_first_not_of(" 0123456789\n") != std::string::npos) {
		int raw = 0;
		std::memcpy(&raw, text.data(), sizeof raw);
		pid = raw;
	} else {
		pid = std::strtol(text.c_str(), nullptr, 10);
	}
	if (pid <= 0) return {};
	if (pid == ::getpid()) return {};
	if (::kill(static_cast<pid_t>(pid), 0) != 0 && errno == ESRCH) return {};  // a stale file
	return "pid " + std::to_string(pid);
}

int open_exclusive(const Lease &lease, std::string &error)
{
	if (!lease) {
		error = "the serial port is not leased";
		return -1;
	}
	const std::string &device = lease.device();
	// A link may lead to another device than it did when it was leased, or nowhere: the lease goes with it, unless that
	// device is taken.
	{
		std::string key = key_of(device);
		std::lock_guard lock(mutex);
		if (auto it = owners.find(key); it == owners.end()) {
			auto held = owners.extract(std::ranges::find(owners, lease.id_, [](const auto &o) { return o.second.id; }));
			held.key() = key;
			owners.insert(std::move(held));
		} else if (it->second.id != lease.id_) {
			error = conflict_text(device, it->second);
			return -1;
		}
	}
	if (auto holder = external_holder(device); !holder.empty()) {
		error = device + " is in use by another program (" + holder + ")";
		return -1;
	}
	int fd = ::open(device.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) {
		error = device + ": " + std::strerror(errno);
		return -1;
	}
	if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
		::close(fd);
		error = device + " is in use by another program";
		return -1;
	}
	if (!::isatty(fd)) {
		::close(fd);
		error = device + " is not a serial device";
		return -1;
	}
	// Against programs that take no lock: their open fails while this descriptor is open.
	::ioctl(fd, TIOCEXCL);
	error.clear();
	return fd;
}

std::vector<Port> list()
{
	std::vector<Port> out;
	std::map<std::string, std::size_t> seen;
	auto present = [](const std::string &device) {
		struct stat st{};
		return ::stat(device.c_str(), &st) == 0 && S_ISCHR(st.st_mode);
	};
	for (const auto &device : known_ports) {
		if (!present(device)) continue;
		seen[key_of(device)] = out.size();
		out.push_back({device, true, "", "", external_holder(device)});
	}
	std::lock_guard lock(mutex);
	for (const auto &[key, o] : owners) {
		auto it = seen.find(key);
		if (it == seen.end()) {
			out.push_back({o.device, present(o.device), "", "", external_holder(o.device)});
			it = seen.emplace(key, out.size() - 1).first;
		}
		out[it->second].owner = o.owner;
		out[it->second].hold = o.hold == Hold::service ? "service" : "session";
	}
	return out;
}

std::string list_json()
{
	std::string out = "[";
	for (const auto &p : list()) {
		if (out.size() > 1) out += ',';
		out += "{\"device\":" + api::quote(p.device) + ",\"present\":" + (p.present ? "true" : "false") +
		       ",\"owner\":" + api::quote(p.owner) + ",\"hold\":" + api::quote(p.hold) + ",\"external\":" +
		       api::quote(p.external) + "}";
	}
	return out + "]";
}

void add_routes(http::Router &router)
{
	auth::Guard admin{{"admin"}};
	router.add("GET", "/api/serial/ports", auth::guarded([](http::Request &, http::Response &res) {
		api::send(res, 0, "success", "{\"ports\":" + list_json() + "}");
	}, admin));
}

} // namespace nkos::system::serial_ports
