#pragma once

// Who has which serial port: the one registry of UART ownership in the server. A lease names its owner; a second
// acquire of the same device (under any of its names: a symlink such as /dev/serial0 is the device it points at)
// fails with a text that says who has it, e.g. "/dev/ttyS1 is reserved by CH9329 HID backend". Nothing is ever taken
// from an owner: the caller reports the conflict.
//
// Two kinds of lease share the registry. A service lease is held for as long as a function is configured on the
// port (the CH9329 HID backend, the XH-HK4401 switch, the UPS driver of NUT, the host sensors in serial mode),
// whether the device is open at the moment or not; a session lease is held while something uses the port (a
// terminal page, the console test). A function that is off or not configured holds none.
//
// The registry orders owners inside this server. Against other processes the device itself is locked when it is
// opened (open_exclusive: flock, which NUT's drivers and a second server take too, and TIOCEXCL against programs
// that take neither), and a lock file of another program (/var/lock/LCK..ttyS1 with a living pid) counts as a
// holder. The UPS drivers of NUT run outside the server: their port is leased here by the settings that start them
// (extensions/netsvc.cpp), so the lease and the driver's own flock say the same.
//
// Any thread.

#include "http/router.hpp"

#include <memory>
#include <string>
#include <vector>

namespace nkos::system::serial_ports {

// Where other programs leave their lock files, and the ports the pages offer when they exist. Variables for the
// checks.
inline std::string lock_dir = "/var/lock";
inline std::vector<std::string> known_ports = {"/dev/ttyS1", "/dev/ttyS2", "/dev/ttyGS0"};

enum class Hold { session, service };

// Ownership of one device; released when it goes (or by release()). Move-only.
class Lease {
public:
	Lease() = default;
	~Lease() { release(); }
	Lease(Lease &&other) noexcept;
	Lease &operator=(Lease &&other) noexcept;
	Lease(const Lease &) = delete;
	Lease &operator=(const Lease &) = delete;

	explicit operator bool() const { return id_ != 0; }
	// The device as it was asked for (open this one).
	const std::string &device() const { return device_; }
	void release();

private:
	friend Lease acquire(const std::string &, std::string, Hold, std::string &);
	friend int open_exclusive(const Lease &, std::string &);
	std::uint64_t id_ = 0;
	std::string device_;
};

// The device for owner (a name a person reads: "serial terminal", "CH9329 HID backend"). An empty lease and the
// conflict text in error when another owner has it; the same owner asking again is a conflict too (one lease per
// device).
Lease acquire(const std::string &device, std::string owner, Hold hold, std::string &error);

// Who has the device now: "" when nobody in the server does.
std::string owner(const std::string &device);
// The conflict text for a device that is taken, "" when it is free: "<device> is reserved by <owner>" for a service,
// "<device> is in use by <owner>" for a session.
std::string conflict(const std::string &device);

// Another process that says it has the device: the pid in its lock file when that process lives, else "".
std::string external_holder(const std::string &device);

// Opens the leased device for reading and writing, non-blocking, not as the controlling terminal, locked against
// other processes (flock, TIOCEXCL). -1 with error: the device is missing, another program has it, or the open
// failed. The caller closes the descriptor (which drops both locks) before it releases the lease. A lease on a link
// that leads to another device by now takes that one and frees the former, or fails when another owner has it.
int open_exclusive(const Lease &lease, std::string &error);

struct Port {
	std::string device;
	bool present = false;
	std::string owner;        // "" when free
	std::string hold;         // "service" or "session" when owned
	std::string external;     // a lock file's holder, e.g. "pid 412"
};
// The known ports that exist and every owned device.
std::vector<Port> list();
std::string list_json();

// GET /api/serial/ports (administrators).
void add_routes(http::Router &router);

} // namespace nkos::system::serial_ports
