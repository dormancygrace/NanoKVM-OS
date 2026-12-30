#pragma once

// The memory card in a slot the system does not run from: a NanoKVM Pro that started from its eMMC. The system is
// always on mmcblk0 (soc/ax630c/uboot/0031, soc/sg2002), so the card is another mmcblkN of type SD. A board that
// itself runs from a card has no such slot, and everything here answers "none".
//
// The card is mounted at mount_point when somebody first asks for its files, exFAT or FAT, without devices,
// set-user-ID and execution. After eject() it stays unmounted until another card, or the same one, is put in. A card
// is told apart by the kernel's sequence number of the disk, which every insertion raises: a format that was
// confirmed for one card never reaches the next. Every function blocks: never on the loop thread.

#include "osupdate/osupdate.hpp"
#include "storage/go.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace nkos::storage::card {

// Variables so that a check can point them at fixtures.
inline std::string sys_block = "/sys/block";
inline std::string sys_numbers = "/sys/dev/block";
inline std::string dev_dir = "/dev";
inline std::string mount_point = "/media/card";
// The sequence number of the card that was ejected, and of the one the computer had: kept across a server restart.
inline std::string state_dir = "/run/nanokvm";
// Held while the card is rewritten: neither an update nor a settings recovery runs meanwhile.
inline std::optional<osupdate::UpdateLock> (*update_lock)(std::string &why) = osupdate::lock;

struct Disk {
	std::string name;               // mmcblk1
	std::uint64_t sequence = 0;     // of this insertion
	std::uint64_t bytes = 0;
	bool read_only = false;
	std::string device() const { return dev_dir + "/" + name; }
};

struct Volume {
	std::string name;               // mmcblk1p1, or the disk itself without a partition table
	std::string type;               // exfat, vfat
	std::uint64_t bytes = 0;
	std::string device() const { return dev_dir + "/" + name; }
};

// Whether the board has a slot for a card besides the disk its system runs from.
bool slot();
std::optional<Disk> find();
// The largest file system the kernel can mount. system: the card starts NanoKVM OS, and its one FAT volume belongs to
// the boot ROM.
std::optional<Volume> volume(const Disk &disk, bool &system);

struct Status {
	bool slot = false;
	// none, mounted, ready (not mounted yet), ejected, shared (the computer has it), returning (the computer gave it back,
	// but what it wrote is not all on the card or its partitions could not be read again: take_back()), system (NanoKVM
	// OS), unknown (no file system we can use), busy (being written or formatted)
	std::string state = "none";
	std::optional<Disk> disk;
	std::string file_system, model;
	std::uint64_t free = 0, total = 0;
	int drive = -1;   // the virtual drive of a shared card
};
// shown: this goes to the user, who learns from it what take_back() would say otherwise.
Status status(bool shown = false);

// The card's root directory, mounted first when it is not. The error's tag is a reason for the page: "unavailable".
// wait: a few seconds for another change of the card. "busy" after that.
go::Error open(int &root, bool wait = true);
// The open root is on the card of this sequence, and that is still in the slot. Tags: "changed", "unavailable".
go::Error same(int root, std::uint64_t sequence);
// The card an open root is on, 0 when it was taken out.
std::uint64_t sequence_of(int root);
// Keeps the card in place while its whole disk is read: until this goes, it is not ejected, given to the computer or
// rewritten; they answer "checking". One at a time.
class Reading {
public:
	Reading() = default;
	Reading(const Reading &) = delete;
	Reading &operator=(const Reading &) = delete;
	~Reading();
	// fd: the open disk, for the caller to close. Tags: "changed", "shared", "ejected", "checking", "busy".
	go::Error take(std::uint64_t sequence, int &fd);

private:
	std::uint64_t sequence_ = 0;
};
// Mounts an ejected card again.
go::Error mount();
// Unmounts it for good. Tags: "inUse" while a file on it is open, "unavailable" without a card.
go::Error eject();
// The whole card for the computer: unmounts it and calls give, which puts the disk into a virtual drive. While it is
// there the NanoKVM neither mounts nor formats it. The caller holds the service lock, so this does not wait: "busy".
// sequence: the card this was confirmed for, else "changed". path leads to that disk, whatever has its name by then.
go::Error share(std::uint64_t sequence, const std::function<go::Error(const std::string &path)> &give);
// After the computer had it: flushes the card and reads its partitions again. Tag "takeBack": try once more. Nothing to
// do for a card that nobody had.
go::Error take_back();
// The virtual drive that has the card, or -1.
int shared_drive();
// Looks for a card that was pulled out, and takes it and its files out of the virtual drives. Every few seconds.
void watch();
// One exFAT partition over the whole card; everything on it is lost. sequence: the card this was confirmed for.
// Tags: "changed" when another card is in the slot now, "inUse", "readOnly", "busy", "unavailable".
go::Error format(std::uint64_t sequence);
// The same card rewritten by write, which gets the whole disk; nothing else holds it, and no update runs meanwhile.
go::Error rewrite(std::uint64_t sequence, const std::function<go::Error(int fd, const Disk &disk)> &write);

// What the checks use: the names a disk may have, the master boot record of format(), and whether a mount table line,
// swap or loop device outside mount_point uses the disk.
bool disk_name(const std::string &name);
std::string partition_table(std::uint64_t sectors);
inline constexpr std::uint64_t first_sector = 8192;   // 4 MiB
std::vector<std::string> uses(const Disk &disk);

} // namespace nkos::storage::card
