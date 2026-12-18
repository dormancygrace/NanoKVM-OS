/*
 * Confirm the running boot slot to the first-stage loader.
 *
 * The loader clears SLOTA_BOOTABLE and SLOTB_BOOTABLE in
 * TOP_CHIPMODE_GLB_BACKUP0 on every boot and starts the other slot after the
 * next reset unless the system sets its own slot's bit again. Bits 2 and 3
 * say which slot booted; the write goes through the register's set alias, so
 * no other bit changes.
 */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHIPMODE_PAGE	0x02390000u
#define BACKUP0		0x24
#define BACKUP0_SET	0x28
#define SLOT_A		(1u << 2)
#define SLOT_B		(1u << 3)
#define SLOTA_BOOTABLE	(1u << 4)
#define SLOTB_BOOTABLE	(1u << 5)

int main(void)
{
	volatile uint32_t *page;
	uint32_t v, bit;
	int fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);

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
	page[BACKUP0_SET / 4] = bit;
	printf("slot %c confirmed\n", bit == SLOTB_BOOTABLE ? 'B' : 'A');
	return 0;
}
