/*
 * Confirm the running boot slot to the first-stage loader.
 *
 * The loader clears SLOTA_BOOTABLE and SLOTB_BOOTABLE in
 * TOP_CHIPMODE_GLB_BACKUP0 on every boot and starts the other slot after the
 * next reset unless the system sets its own slot's bit again. Bits 2 and 3
 * say which slot booted; the write goes through the register's set alias, so
 * no other bit changes.
 *
 *   nkos-boot-ok           confirm the running slot
 *   nkos-boot-ok --slot    print it: A or B
 *   nkos-boot-ok --try-b   start slot B once after the next reset; if it does
 *                          not confirm itself, the reset after that is A's
 *   nkos-boot-ok --tried   whether --try-b came before this start; a power cut
 *                          clears the register, and the attempt with it
 *   nkos-boot-ok --end     the attempt is over, whatever came of it
 */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHIPMODE_PAGE	0x02390000u
#define BACKUP0		0x24
#define BACKUP0_SET	0x28
#define BACKUP0_CLR	0x2c
#define SLOT_A		(1u << 2)
#define SLOT_B		(1u << 3)
#define SLOTA_BOOTABLE	(1u << 4)
#define SLOTB_BOOTABLE	(1u << 5)
/* Beside the milestones of ../bringup/init.c; the boot chain writes no bit here. */
#define TRYING_B	(1u << 26)
/* nkos-boot-from.c: the next start is the card's. */
#define START_CARD	(1u << 28)

/* The first-stage loader's boot_mode_info in on-chip RAM: whether the card started */
#define BOOT_MODE	0x700
#define BOOT_MODE_MAGIC	0x12345678u
#define BOOT_MODE_IS_SD	0x14

/* Another prefix for the test. */
#ifndef ROOT
#define ROOT		""
#endif

int main(int argc, char **argv)
{
	volatile uint32_t *page, *iram;
	uint32_t v, bit;
	int fd, slot = argc == 2 && !strcmp(argv[1], "--slot");
	int try_b = argc == 2 && !strcmp(argv[1], "--try-b");
	int tried = argc == 2 && !strcmp(argv[1], "--tried");
	int from_card, end = argc == 2 && !strcmp(argv[1], "--end");

	if (argc > 1 && !slot && !try_b && !tried && !end) {
		fprintf(stderr, "usage: nkos-boot-ok [--slot | --try-b | --tried | --end]\n");
		return 2;
	}
	fd = open(ROOT "/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
	if (fd < 0) {
		perror("/dev/mem");
		return 1;
	}
	page = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
		    CHIPMODE_PAGE);
	iram = mmap(NULL, 0x1000, PROT_READ, MAP_SHARED, fd, 0);
	close(fd);
	if (page == MAP_FAILED) {
		perror("mmap");
		return 1;
	}
	from_card = iram != MAP_FAILED && iram[BOOT_MODE / 4] == BOOT_MODE_MAGIC && iram[(BOOT_MODE + BOOT_MODE_IS_SD) / 4] & 0xff;
	v = page[BACKUP0 / 4];
	if (v & SLOT_B)
		bit = SLOTB_BOOTABLE;
	else if (v & SLOT_A)
		bit = SLOTA_BOOTABLE;
	else {
		fprintf(stderr, "BACKUP0 %08x names no boot slot\n", v);
		return 1;
	}
	if (slot) {
		puts(bit == SLOTB_BOOTABLE ? "B" : "A");
		return 0;
	}
	if (tried)
		return v & TRYING_B ? 0 : 1;
	if (end) {
		/* A card goes on after an attempt until its next clean shutdown (nkos-boot-from --keep). */
		page[BACKUP0_CLR / 4] = TRYING_B | (from_card ? START_CARD : 0);
		return 0;
	}
	if (try_b) {
		/* The attempt is one of the eMMC: it takes the place of a start from the card that was asked for. */
		if (!from_card)
			page[BACKUP0_CLR / 4] = START_CARD;
		page[BACKUP0_SET / 4] = SLOT_B | SLOTB_BOOTABLE | TRYING_B;
		page[BACKUP0_CLR / 4] = SLOT_A;
		v = page[BACKUP0 / 4] & (SLOT_A | SLOT_B | SLOTB_BOOTABLE | TRYING_B);
		return v == (SLOT_B | SLOTB_BOOTABLE | TRYING_B) ? 0 : 1;
	}
	/* Slot A of the card is no longer needed: from here on a crash ends in the eMMC. */
	if (from_card)
		page[BACKUP0_CLR / 4] = START_CARD;
	page[BACKUP0_SET / 4] = bit;
	printf("slot %c confirmed\n", bit == SLOTB_BOOTABLE ? 'B' : 'A');
	return 0;
}
