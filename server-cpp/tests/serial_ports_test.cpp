// The registry of serial ports (system/serial_ports.cpp): one owner per device whatever the device is called, the
// conflict text that says who has it, the lease that ends with its holder, and the locks against other processes
// (flock, a lock file). The functions that share the two UARTs (the terminal, the CH9329 keyboard and mouse, the
// XH-HK4401 switch, the UPS driver) are told apart by this alone: a wrong answer here puts two of them on one wire.
#include "check.hpp"
#include "system/serial_ports.hpp"
#include "system/serial_terminal.hpp"

#include <atomic>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <pty.h>
#include <sys/file.h>
#include <csignal>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace nkos;
namespace ports = system::serial_ports;
namespace fs = std::filesystem;
using ports::Hold;

namespace {

struct Pty {
	int master = -1, slave = -1;
	std::string name;
	Pty()
	{
		char buf[128];
		if (::openpty(&master, &slave, buf, nullptr, nullptr) == 0) name = buf;
	}
	~Pty()
	{
		if (master >= 0) ::close(master);
		if (slave >= 0) ::close(slave);
	}
};

} // namespace

int main(int argc, char **argv)
{
	std::string root = std::string(argc > 1 ? argv[1] : "/tmp") + "/serial-ports";
	fs::remove_all(root);
	fs::create_directories(root + "/lock");
	ports::lock_dir = root + "/lock";
	std::string error;

	// One owner per device; the conflict says who, and how it holds the port.
	{
		auto hid = ports::acquire("/dev/ttyS1", "CH9329 HID backend", Hold::service, error);
		CHECK(hid && error.empty());
		CHECK(ports::owner("/dev/ttyS1") == "CH9329 HID backend");
		auto second = ports::acquire("/dev/ttyS1", "XH-HK4401 switch", Hold::service, error);
		CHECK(!second);
		CHECK(error == "/dev/ttyS1 is reserved by CH9329 HID backend", error);
		// The other port is another device.
		auto sw = ports::acquire("/dev/ttyS2", "XH-HK4401 switch", Hold::service, error);
		CHECK(sw && error.empty());
		// A terminal page against either.
		std::string conflict;
		CHECK(!system::serial_terminal::claim_serial_port("/dev/ttyS1", "the serial terminal", &conflict));
		CHECK(conflict == "/dev/ttyS1 is reserved by CH9329 HID backend", conflict);
		CHECK(!system::serial_terminal::claim_serial_port("/dev/ttyS2", "the serial terminal", &conflict));
		CHECK(conflict == "/dev/ttyS2 is reserved by XH-HK4401 switch", conflict);
		// Released by the lease going: a service that is turned off.
		hid.release();
		CHECK(ports::owner("/dev/ttyS1").empty());
		auto terminal = system::serial_terminal::claim_serial_port("/dev/ttyS1", "the serial terminal", &conflict);
		CHECK(bool(terminal));
		// ... and the other way round: the terminal has it, the backend is refused.
		auto again = ports::acquire("/dev/ttyS1", "CH9329 HID backend", Hold::service, error);
		CHECK(!again);
		CHECK(error == "/dev/ttyS1 is in use by the serial terminal", error);
		CHECK(ports::conflict("/dev/ttyS1") == error);
		(*terminal)();
		CHECK(ports::owner("/dev/ttyS1").empty());
		// The UPS driver against both (its lease is taken by the settings that start it).
		auto ups = ports::acquire("/dev/ttyS1", "the UPS driver (NUT)", Hold::service, error);
		CHECK(bool(ups));
		CHECK(!ports::acquire("/dev/ttyS1", "CH9329 HID backend", Hold::service, error));
		CHECK(error == "/dev/ttyS1 is reserved by the UPS driver (NUT)", error);
		CHECK(!ports::acquire("/dev/ttyS1", "XH-HK4401 switch", Hold::service, error));
		CHECK(error == "/dev/ttyS1 is reserved by the UPS driver (NUT)", error);
	}
	// The scope ended: everything is free again (a lease does not outlive its holder).
	CHECK(ports::owner("/dev/ttyS1").empty() && ports::owner("/dev/ttyS2").empty());
	CHECK(ports::conflict("/dev/ttyS1").empty());
	CHECK(!ports::acquire("", "nobody", Hold::session, error) && !error.empty());

	// A lease moved keeps the port; the moved-from one releases nothing.
	{
		auto a = ports::acquire("/dev/ttyS1", "a", Hold::service, error);
		ports::Lease b = std::move(a);
		CHECK(!a && b);
		a.release();
		CHECK(ports::owner("/dev/ttyS1") == "a");
		// A configuration change that fails: the new port is not taken, the old lease stays as it was.
		auto other = ports::acquire("/dev/ttyS2", "b", Hold::service, error);
		auto moved = ports::acquire("/dev/ttyS2", "a", Hold::service, error);
		CHECK(!moved && ports::owner("/dev/ttyS1") == "a" && ports::owner("/dev/ttyS2") == "b");
		// One that succeeds: the new one first, then the old one goes.
		other.release();
		auto next = ports::acquire("/dev/ttyS2", "a", Hold::service, error);
		CHECK(bool(next));
		b = std::move(next);
		CHECK(ports::owner("/dev/ttyS1").empty() && ports::owner("/dev/ttyS2") == "a");
	}

	// Two names of one device are one port.
	{
		Pty pty;
		CHECK(!pty.name.empty());
		std::string alias = root + "/serial0";
		fs::create_symlink(pty.name, alias);
		auto a = ports::acquire(alias, "first", Hold::service, error);
		CHECK(bool(a));
		auto b = ports::acquire(pty.name, "second", Hold::session, error);
		CHECK(!b);
		CHECK(error == pty.name + " is reserved by first", error);
		CHECK(ports::owner(pty.name) == "first");
		// The list shows an owned device that is not one of the known ports.
		bool listed = false;
		for (const auto &p : ports::list()) listed = listed || (p.owner == "first" && p.hold == "service" && p.present);
		CHECK(listed);
		Pty next;  // the adapter comes back under another name
		fs::remove(alias);
		fs::create_symlink(next.name, alias);
		int fd = ports::open_exclusive(a, error);
		CHECK(fd >= 0 && ports::owner(pty.name).empty() && ports::owner(next.name) == "first", error);
		::close(fd);
	}

	// Many threads, one port: exactly one gets it each round.
	{
		for (int round = 0; round < 50; round++) {
			std::atomic<int> won{0};
			std::vector<ports::Lease> leases(8);
			std::vector<std::thread> threads;
			for (int i = 0; i < 8; i++)
				threads.emplace_back([&, i] {
					std::string e;
					leases[i] = ports::acquire("/dev/ttyS1", "owner " + std::to_string(i), Hold::service, e);
					if (leases[i]) won++;
				});
			for (auto &t : threads) t.join();
			CHECK(won == 1);
		}
		CHECK(ports::owner("/dev/ttyS1").empty());
	}

	// The device itself: opened once with its locks; another process that holds the flock (a NUT driver, a second
	// server) makes the open fail, and the lease is the caller's to release.
	{
		Pty pty;
		auto lease = ports::acquire(pty.name, "CH9329 HID backend", Hold::service, error);
		CHECK(bool(lease));
		int fd = ports::open_exclusive(lease, error);
		CHECK(fd >= 0, error);
		// The same server cannot open it a second time through another descriptor either (flock is per open).
		int probe = ::open(pty.name.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
		CHECK(probe < 0 || ::flock(probe, LOCK_EX | LOCK_NB) != 0);
		if (probe >= 0) ::close(probe);
		// The exclusive mode is the terminal's, not the descriptor's, and on some kernels outlives the close: the
		// fixture is opened again below, so it is lifted as the server's own users of a port lift it.
		auto shut = [](int port) {
			if (port < 0) return;
			::ioctl(port, TIOCNXCL);
			::close(port);
		};
		shut(fd);

		int ready[2], done[2];
		CHECK(::pipe(ready) == 0 && ::pipe(done) == 0);
		pid_t child = ::fork();
		CHECK(child >= 0);
		if (child == 0) {
			::close(ready[0]);
			::close(done[1]);
			int other = ::open(pty.name.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
			if (other < 0 || ::flock(other, LOCK_EX | LOCK_NB) != 0) _exit(2);
			char b = 1;
			(void)!::write(ready[1], &b, 1);
			(void)!::read(done[0], &b, 1);
			_exit(0);
		}
		// Only the child's ends stay open in it: a child that ends early is an end of file here, not a wait.
		::close(ready[1]);
		::close(done[0]);
		char b = 0;
		bool held = child > 0 && ::read(ready[0], &b, 1) == 1;
		CHECK(held);
		if (held) {
			fd = ports::open_exclusive(lease, error);
			CHECK(fd < 0);
			CHECK(error == pty.name + " is in use by another program", error);
			CHECK(ports::owner(pty.name) == "CH9329 HID backend");
		}
		lease.release();  // an initialization that failed gives the port back
		CHECK(ports::owner(pty.name).empty());
		::signal(SIGPIPE, SIG_IGN);  // the child may be gone
		(void)!::write(done[1], &b, 1);
		::close(done[1]);
		::close(ready[0]);
		int status = 0;
		if (child > 0) {
			::waitpid(child, &status, 0);
			CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the child ended with " + std::to_string(status));
		}
		// The other process ended: the port opens.
		lease = ports::acquire(pty.name, "CH9329 HID backend", Hold::service, error);
		fd = ports::open_exclusive(lease, error);
		CHECK(fd >= 0, error);
		shut(fd);

		// A lock file of a living process is a holder; a stale one is not.
		std::string lck = ports::lock_dir + "/LCK.." + pty.name.substr(pty.name.rfind('/') + 1);
		{
			std::ofstream out(lck);
			char text[16];
			std::snprintf(text, sizeof text, "%10d\n", static_cast<int>(::getppid()));
			out << text;
		}
		CHECK(ports::external_holder(pty.name) == "pid " + std::to_string(::getppid()));
		fd = ports::open_exclusive(lease, error);
		CHECK(fd < 0 && error.find("another program (pid ") != std::string::npos, error);
		{
			std::ofstream out(lck);
			out << "   4194000\n";  // no such process
		}
		CHECK(ports::external_holder(pty.name).empty());
		fd = ports::open_exclusive(lease, error);
		CHECK(fd >= 0, error);
		shut(fd);
		fs::remove(lck);
		// Not a serial device.
		std::string plain = root + "/plain";
		std::ofstream(plain) << "x";
		auto file = ports::acquire(plain, "x", Hold::session, error);
		CHECK(ports::open_exclusive(file, error) < 0 && error == plain + " is not a serial device", error);
		ports::Lease none;
		CHECK(ports::open_exclusive(none, error) < 0);
	}
	return finish("serial_ports");
}
