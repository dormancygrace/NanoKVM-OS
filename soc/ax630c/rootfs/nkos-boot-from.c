/*
 * Choose what starts after the next restart (../sd-card.md).
 *
 *   nkos-boot-from               print where this system started: card or emmc
 *   nkos-boot-from card | emmc   start from there after the next restart
 *   nkos-boot-from --keep        at a clean shutdown: a system that U-Boot
 *                                started from the card starts from there again
 *   nkos-boot-from --by-uboot    whether U-Boot started this one from the card
 *
 * The boot ROM starts from a card while the User button is held at power-on.
 * On a NanoKVM Pro Desk the chip kept the boot mode of the eMMC when Linux or
 * U-Boot wrote it, with the write port open and closed. So Linux asks the
 * U-Boot of the eMMC with START_CARD, a bit that survives a restart and not a
 * power cut (../uboot/0032-*.patch). U-Boot clears it at the start, so a card
 * that does not start, or whose system crashes, ends in the eMMC.
 *
 * Exit status 3: this way is not there, and it takes the button.
 */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHIPMODE_PAGE	0x02390000u
#define SW_PORT_SET	0x04
#define SW_PORT_CLR	0x08
#define SW		0x0c
#define SW_SET		0x10
#define SW_CLR		0x14
#define SW_MODE		0xfu
#define SW_EMMC		0x1u
#define BACKUP0		0x24
#define BACKUP0_SET	0x28
#define BACKUP0_CLR	0x2c
/* SLOTA, SLOTB, their BOOTABLE bits and TRYING_B of nkos-boot-ok.c */
#define SLOT_A		(1u << 2 | 1u << 4)
#define SLOT_B		(1u << 3 | 1u << 5 | 1u << 26)
#define START_CARD	(1u << 28)

/* Where the ROM leaves the channel it started from. */
#define COMM_PAGE	0x02340000u
#define ROM_CHANNEL	0x204

/* The first-stage loader's boot_mode_info in on-chip RAM */
#define IRAM_PAGE	0x00000000u
#define BOOT_MODE	0x700
#define BOOT_MODE_MAGIC	0x12345678u
#define BOOT_MODE_IS_SD	0x14
#define BY_UBOOT	2 /* what U-Boot writes there for START_CARD */

#define IMAGE_MAGIC	0x55543322u
#define UBOOT_OFFSET	(1792 * 1024)
#define UBOOT_B_OFFSET	(3328 * 1024)
#define UBOOT_SIZE	(1536 * 1024)
/* Slot A of the card, in blocks: the partitions dtb and kernel */
#define DTB_OFFSET	(0x9e00 * 512)
#define KERNEL_OFFSET	(0xae00 * 512)

/* Another prefix for the test. */
#ifndef ROOT
#define ROOT		""
#endif
#define NKOS		ROOT "/media/stock/nkos/"
#define ASKED_EMMC	ROOT "/run/nkos-boot-from-emmc"

static volatile uint32_t *map(int fd, uint32_t page)
{
	void *p = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)page);

	return p == MAP_FAILED ? NULL : p;
}

static int read_at(const char *disk, off_t offset, void *buf, size_t size)
{
	int fd = open(disk, O_RDONLY | O_CLOEXEC);
	ssize_t n = fd < 0 ? -1 : pread(fd, buf, size, offset);

	if (fd >= 0)
		close(fd);
	return n == (ssize_t)size;
}

static int image_at(const char *disk, off_t offset)
{
	uint32_t header[2];

	return read_at(disk, offset, header, sizeof(header)) && header[1] == IMAGE_MAGIC;
}

/*
 * U-Boot of a slot: -1 without a header, 0 when it is damaged or not all
 * there, 1 when both sums of the header are right (README.md, Axera's format).
 */
static int uboot_at(const char *disk, off_t offset)
{
	static uint32_t image[UBOOT_SIZE / 4];
	uint32_t sum = 0, words;
	unsigned int i;

	if (!image_at(disk, offset))
		return -1;
	if (!read_at(disk, offset, image, sizeof(image)))
		return 0;
	for (i = 2; i < 254; i++)
		sum += image[i];
	words = image[3] / 4;
	if (sum != image[0] || !words || image[3] % 4 || words > sizeof(image) / 4 - 256)
		return 0;
	for (sum = 0, i = 0; i < words; i++)
		sum += image[256 + i];
	return sum == image[5];
}

/*
 * The first stage of the eMMC, or build-image.sh's disk ID, and U-Boot in one
 * of the slots: nkos-install-emmc writes it last. The first stage goes on with
 * the other slot when one has no header, so what has one must be whole.
 */
static int starts(const char *disk, int card)
{
	uint8_t mbr[512];
	int a = uboot_at(disk, UBOOT_OFFSET), b = uboot_at(disk, UBOOT_B_OFFSET);

	if (card && (!read_at(disk, 0, mbr, sizeof(mbr)) || memcmp(mbr + 440, "NKOS", 4) ||
		     mbr[510] != 0x55 || mbr[511] != 0xaa))
		return 0;
	return (card || image_at(disk, 0)) && a && b && (a > 0 || b > 0);
}

/* Whether two partitions of the eMMC hold the same. */
static int same(int a, int b)
{
	static char x[1 << 16], y[1 << 16];
	char name[2][sizeof(ROOT "/dev/mmcblk0p") + 11];
	int fd[2], equal = 0;
	ssize_t n;

	snprintf(name[0], sizeof(name[0]), ROOT "/dev/mmcblk0p%d", a);
	snprintf(name[1], sizeof(name[1]), ROOT "/dev/mmcblk0p%d", b);
	fd[0] = open(name[0], O_RDONLY | O_CLOEXEC);
	fd[1] = open(name[1], O_RDONLY | O_CLOEXEC);
	if (fd[0] >= 0 && fd[1] >= 0) {
		do {
			n = read(fd[0], x, sizeof(x));
			equal = n >= 0 && read(fd[1], y, sizeof(y)) == n && !memcmp(x, y, (size_t)n);
		} while (equal && n);
	}
	if (fd[0] >= 0)
		close(fd[0]);
	if (fd[1] >= 0)
		close(fd[1]);
	return equal;
}

/* The slots are those of the other system: begin with slot A, as after a power-on. */
static void begin_with_slot_a(volatile uint32_t *chipmode)
{
	chipmode[BACKUP0_SET / 4] = SLOT_A;
	chipmode[BACKUP0_CLR / 4] = SLOT_B;
}

static int card_by_uboot(volatile uint32_t *chipmode)
{
	uint8_t returns;

	/* This start takes only the dtb and the kernel of slot A, which are not whole while it has no U-Boot (nkos-slots). */
	if (uboot_at(ROOT "/dev/mmcblk1", UBOOT_OFFSET) < 1 || !image_at(ROOT "/dev/mmcblk1", DTB_OFFSET) || !image_at(ROOT "/dev/mmcblk1", KERNEL_OFFSET)) {
		fputs("The card has no kernel that starts.\n", stderr);
		return 1;
	}
	/* An older one would stay for ever on a board that nobody can reach. */
	if (!read_at(ROOT "/dev/mmcblk1", 444, &returns, 1) || !returns) {
		fputs("The NanoKVM OS on this card is too old: it does not return to the eMMC by itself. Write a newer image to the card.\n", stderr);
		return 1;
	}
	if (access(ROOT "/proc/device-tree/chosen/nanokvm,start-from-card", F_OK) || access(NKOS "carrier", F_OK)) {
		fputs("The boot loader of this eMMC cannot start a card. Hold the User button while you connect the power.\n", stderr);
		return 3;
	}
	/* The first stage may take TF-A, OP-TEE and U-Boot of either slot. */
	if (!access(NKOS "update-state", F_OK) || !same(5, 6) || !same(3, 4) || !same(10, 11)) {
		fputs("An update of the eMMC is not finished. Restart first.\n", stderr);
		return 1;
	}
	begin_with_slot_a(chipmode);
	chipmode[BACKUP0_SET / 4] = START_CARD;
	return !(chipmode[BACKUP0 / 4] & START_CARD);
}

int main(int argc, char **argv)
{
	volatile uint32_t *chipmode, *comm, *iram;
	const char *arg = argc == 2 ? argv[1] : "";
	int fd, from_card, by_uboot, card = !strcmp(arg, "card"), status;

	if (argc > 2 || (argc == 2 && !card && strcmp(arg, "emmc") && strcmp(arg, "--keep") && strcmp(arg, "--by-uboot"))) {
		fputs("usage: nkos-boot-from [card | emmc]\n", stderr);
		return 2;
	}
	fd = open(ROOT "/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
	if (fd < 0 || !(chipmode = map(fd, CHIPMODE_PAGE)) || !(comm = map(fd, COMM_PAGE)) ||
	    !(iram = map(fd, IRAM_PAGE))) {
		perror("/dev/mem");
		return 1;
	}
	from_card = iram[BOOT_MODE / 4] == BOOT_MODE_MAGIC ? iram[(BOOT_MODE + BOOT_MODE_IS_SD) / 4] & 0xff : 0;
	by_uboot = from_card == BY_UBOOT;
	if (argc == 1) {
		puts(from_card ? "card" : "emmc");
		return 0;
	}
	if (!strcmp(arg, "--by-uboot"))
		return !by_uboot;
	if (!strcmp(arg, "--keep")) {
		if (by_uboot && access(ASKED_EMMC, F_OK))
			chipmode[BACKUP0_SET / 4] = START_CARD;
		return 0;
	}
	/*
	 * What the system runs from is mmcblk0, and the other one mmcblk1. When
	 * U-Boot took this system from the card, the loader of the eMMC has just
	 * worked: one that Linux does not find is no reason to stay here, but one
	 * that nkos-install-emmc left unfinished is.
	 */
	if (!(by_uboot && !card && access(ROOT "/dev/mmcblk1", F_OK)) && !starts(card == !!from_card ? ROOT "/dev/mmcblk0" : ROOT "/dev/mmcblk1", card)) {
		fputs(card ? "There is no card with NanoKVM OS.\n" : "The eMMC has no system that starts.\n", stderr);
		return 1;
	}
	if (!from_card) {
		if (card) {
			status = card_by_uboot(chipmode);
			if (status)
				return status;
		} else {
			chipmode[BACKUP0_CLR / 4] = START_CARD;
		}
	} else if (by_uboot) {
		if (card) {
			unlink(ASKED_EMMC);
		} else {
			fd = open(ASKED_EMMC, O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
			if (fd < 0) {
				perror(ASKED_EMMC);
				return 1;
			}
			chipmode[BACKUP0_CLR / 4] = START_CARD;
			begin_with_slot_a(chipmode);
		}
	} else {
		/* The button started the card: only the boot mode can choose. */
		chipmode[SW_PORT_SET / 4] = 1;
		chipmode[SW_CLR / 4] = SW_MODE;
		if (!card)
			chipmode[SW_SET / 4] = SW_EMMC;
		chipmode[SW_PORT_CLR / 4] = 1;
		if ((chipmode[SW / 4] & SW_MODE) != (card ? 0 : SW_EMMC)) {
			fputs(card ? "The chip did not take the boot mode.\n"
				   : "The chip did not take the boot mode. To start from the eMMC, disconnect the power and connect it again without the User button.\n",
			      stderr);
			return 3;
		}
		if (!card) {
			/* The loader of the eMMC takes a card's channel for its own start. */
			comm[ROM_CHANNEL / 4] = 0;
			begin_with_slot_a(chipmode);
		}
	}
	printf("The next restart starts from the %s.\n", card ? "card" : "eMMC");
	return 0;
}
