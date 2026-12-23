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

int main(int argc, char **argv)
{
	volatile uint32_t *page;
	uint32_t v, bit;
	int fd, slot = argc == 2 && !strcmp(argv[1], "--slot");
	int try_b = argc == 2 && !strcmp(argv[1], "--try-b");

	if (argc > 1 && !slot && !try_b) {
		fprintf(stderr, "usage: nkos-boot-ok [--slot | --try-b]\n");
		return 2;
	}
	fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
	if (fd < 0) {
		perror("/dev/mem");
		return 1;
	}
	page = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
		    CHIPMODE_PAGE);
	close(fd);
	if (page == MAP_FAILED) {
		perror("mmap");
		return 1;
	}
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
	if (try_b) {
		page[BACKUP0_SET / 4] = SLOT_B | SLOTB_BOOTABLE;
		page[BACKUP0_CLR / 4] = SLOT_A;
		v = page[BACKUP0 / 4] & (SLOT_A | SLOT_B | SLOTB_BOOTABLE);
		return v == (SLOT_B | SLOTB_BOOTABLE) ? 0 : 1;
	}
	page[BACKUP0_SET / 4] = bit;
	printf("slot %c confirmed\n", bit == SLOTB_BOOTABLE ? 'B' : 'A');
	return 0;
}
