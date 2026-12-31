/*
 * Choose what the boot ROM starts from after the next restart (../sd-card.md).
 *
 *   nkos-boot-from               print where this system started: card or emmc
 *   nkos-boot-from card | emmc   start from there after the next restart
 *
 * The ROM reads the chip mode, which the pins set at power-on: bit 0 is clear
 * while the User button is held, and the ROM then starts from a card. This is
 * the SDK's sequence to write it (set_reboot_mode_after_dl() of its U-Boot).
 * On a NanoKVM Pro Desk the chip kept the mode of the eMMC, from Linux and
 * from U-Boot, with the write port open and closed: exit status 3.
 *
 * Without a card that starts, the ROM waits for a USB download until the power
 * is cut, so the card has to be one of NanoKVM OS.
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
#define BACKUP0_CLR	0x2c
/* SLOTA, SLOTB, their BOOTABLE bits and TRYING_B of nkos-boot-ok.c */
#define SLOT_BITS	(0xfu << 2 | 1u << 26)

/* Where the ROM leaves the channel it started from. */
#define COMM_PAGE	0x02340000u
#define ROM_CHANNEL	0x204

/* The first-stage loader's boot_mode_info in on-chip RAM */
#define IRAM_PAGE	0x00000000u
#define BOOT_MODE	0x700
#define BOOT_MODE_MAGIC	0x12345678u
#define BOOT_MODE_IS_SD	0x14

#define IMAGE_MAGIC	0x55543322u
#define UBOOT_OFFSET	(1792 * 1024)
#define UBOOT_B_OFFSET	(3328 * 1024)
#define UBOOT_SIZE	(1536 * 1024)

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

int main(int argc, char **argv)
{
	volatile uint32_t *chipmode, *comm, *iram;
	int fd, from_card, card = argc == 2 && !strcmp(argv[1], "card");

	if (argc > 2 || (argc == 2 && !card && strcmp(argv[1], "emmc"))) {
		fputs("usage: nkos-boot-from [card | emmc]\n", stderr);
		return 2;
	}
	fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
	if (fd < 0 || !(chipmode = map(fd, CHIPMODE_PAGE)) || !(comm = map(fd, COMM_PAGE)) ||
	    !(iram = map(fd, IRAM_PAGE))) {
		perror("/dev/mem");
		return 1;
	}
	from_card = iram[BOOT_MODE / 4] == BOOT_MODE_MAGIC && (iram[(BOOT_MODE + BOOT_MODE_IS_SD) / 4] & 0xff);
	if (argc == 1) {
		puts(from_card ? "card" : "emmc");
		return 0;
	}
	/* What the system runs from is mmcblk0, and the other one mmcblk1. */
	if (!starts(card == from_card ? "/dev/mmcblk0" : "/dev/mmcblk1", card)) {
		fputs(card ? "There is no card with NanoKVM OS.\n" : "The eMMC has no system that starts.\n", stderr);
		return 1;
	}
	chipmode[SW_PORT_SET / 4] = 1;
	chipmode[SW_CLR / 4] = SW_MODE;
	if (!card)
		chipmode[SW_SET / 4] = SW_EMMC;
	chipmode[SW_PORT_CLR / 4] = 1;
	if ((chipmode[SW / 4] & SW_MODE) != (card ? 0 : SW_EMMC)) {
		fputs(card ? "The chip did not take the boot mode. To start from the card, hold the User button while you connect the power.\n"
			   : "The chip did not take the boot mode. To start from the eMMC, disconnect the power and connect it again without the User button.\n",
		      stderr);
		return 3;
	}
	if (card != from_card) {
		/* The loader of the eMMC takes a card's channel for its own start. */
		comm[ROM_CHANNEL / 4] = 0;
		/* The slots are those of the other system: begin with slot A, as after a power-on. */
		chipmode[BACKUP0_CLR / 4] = SLOT_BITS;
	}
	printf("The next restart starts from the %s.\n", card ? "card" : "eMMC");
	return 0;
}
