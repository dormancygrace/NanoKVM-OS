/*
 * The core voltage of the AX630C (VDDCORE: both CPUs, the NPU, the video
 * blocks and the logic around them).
 *
 * PWM11 steers the regulator: the longer its high period, the lower the
 * voltage. The first-stage loader starts it with half of the period high, 0.80 V
 * (set_pwm_volt() of its board.c). The nominal voltage is
 * 900 mV - 200 mV * high / period. The period is 101 counts, about 2 mV each:
 * a load count of n gives n + 1.
 *
 *   nkos-vddcore           print the nominal voltage
 *   nkos-vddcore low       lower it for the time this system runs
 *   nkos-vddcore default   return to the loader's 0.80 V
 *
 * "low" acts only on an AX630C that the loader left at 0.80 V. The loader gives
 * other chips of the family, and faster memory, a higher voltage; they keep it.
 *
 * "low" also waits for a boot that is confirmed (nkos-boot-ok.c): until then a
 * reset starts the other slot, and an update that is being tried must not fail
 * because of the voltage.
 *
 * LOWERED is set in a register that survives a reset and not a power cut. If
 * "low" finds it, the last run ended without "default": in a crash or a
 * watchdog reset. The voltage then stays at 0.80 V until the power is cut, so
 * a board that does not work at the lower voltage does not restart in a loop.
 */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

/* The chip type in the first-stage loader's misc_info, in on-chip RAM */
#define IRAM_PAGE	0x00000000u
#define CHIP_TYPE	0x784
#define CHIP_AX630C	4

#define CHIPMODE_PAGE	0x02390000u
#define BACKUP0		0x24
#define BACKUP0_SET	0x28
#define BACKUP0_CLR	0x2c
#define SLOT_B		(1u << 3)
#define SLOTA_BOOTABLE	(1u << 4)
#define SLOTB_BOOTABLE	(1u << 5)
/* Beside TRYING_B of nkos-boot-ok.c; the boot chain writes no bit here. */
#define LOWERED		(1u << 27)

/* The pad of PWM11 */
#define PAD_PAGE	0x02301000u
#define PAD_THM_AIN1	0x24
#define PAD_FUNCTION(v)	((v) >> 16 & 7)
#define PAD_PWM11	2

/* Without these clocks the timer stands still, or a read of it hangs the bus. */
#define CLOCK_PAGE	0x04870000u
#define TIMER_GATE	0x04
#define PWM_GATE	0x08
#define BUS_GATE	0x10
#define TIMER_ON	(1u << 9)
#define PWM11_ON	(1u << 30)
#define PWM2_BUS_ON	(1u << 1)

/* Channel 3 of the third PWM block, a DesignWare timer */
#define PWM2_PAGE	0x06062000u
#define PWM11_LOW	0x3c
#define PWM11_CONTROL	0x44
#define PWM11_HIGH	0xbc
#define PWM11_RUNNING	0x1f

/* Load counts; their sum stays the same. */
#define COUNTS		99u
#define HIGH_DEFAULT	49u
#define HIGH_LOW	98u

static volatile uint32_t *map(int fd, uint32_t page)
{
	void *p = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)page);

	if (p == MAP_FAILED) {
		perror("mmap");
		return NULL;
	}
	return p;
}

/* One count at a time: the regulator follows without a jump. */
static int go(volatile uint32_t *pwm, uint32_t target)
{
	uint32_t high = pwm[PWM11_HIGH / 4];

	while (high != target) {
		high += high < target ? 1 : -1;
		pwm[PWM11_HIGH / 4] = high;
		pwm[PWM11_LOW / 4] = COUNTS - high;
		usleep(1000);
	}
	return pwm[PWM11_HIGH / 4] == target && pwm[PWM11_LOW / 4] == COUNTS - target ? 0 : 1;
}

static void print(uint32_t high)
{
	printf("%u mV\n", 900 - 200 * (high + 1) / (COUNTS + 2));
}

int main(int argc, char **argv)
{
	volatile uint32_t *iram, *chipmode, *pad, *clock, *pwm;
	int low = argc == 2 && !strcmp(argv[1], "low");
	int normal = argc == 2 && !strcmp(argv[1], "default");
	uint32_t high, state;
	int fd;

	if (argc > 1 && !low && !normal) {
		fprintf(stderr, "usage: nkos-vddcore [low | default]\n");
		return 2;
	}
	fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
	if (fd < 0) {
		perror("/dev/mem");
		return 1;
	}
	iram = map(fd, IRAM_PAGE);
	chipmode = map(fd, CHIPMODE_PAGE);
	pad = map(fd, PAD_PAGE);
	clock = map(fd, CLOCK_PAGE);
	pwm = map(fd, PWM2_PAGE);
	close(fd);
	if (!iram || !chipmode || !pad || !clock || !pwm)
		return 1;

	if (!(clock[TIMER_GATE / 4] & TIMER_ON) || !(clock[PWM_GATE / 4] & PWM11_ON) ||
	    !(clock[BUS_GATE / 4] & PWM2_BUS_ON) ||
	    PAD_FUNCTION(pad[PAD_THM_AIN1 / 4]) != PAD_PWM11 ||
	    pwm[PWM11_CONTROL / 4] != PWM11_RUNNING ||
	    pwm[PWM11_HIGH / 4] + pwm[PWM11_LOW / 4] != COUNTS) {
		fprintf(stderr, "PWM11 does not run as the loader starts it; the core voltage stays\n");
		return 1;
	}
	high = pwm[PWM11_HIGH / 4];

	if (low && high != HIGH_LOW) {
		if (iram[CHIP_TYPE / 4] != CHIP_AX630C || high != HIGH_DEFAULT) {
			fprintf(stderr, "not an AX630C at 800 mV; the core voltage stays\n");
			return 1;
		}
		/* The loader clears the bit of the slot that it starts. */
		state = chipmode[BACKUP0 / 4];
		if (!(state & (state & SLOT_B ? SLOTB_BOOTABLE : SLOTA_BOOTABLE))) {
			fprintf(stderr, "this boot is not confirmed; the core voltage stays\n");
			return 1;
		}
		if (state & LOWERED) {
			fprintf(stderr, "the last run at a lower core voltage did not end cleanly; "
				"800 mV until the power is cut\n");
			return 3;
		}
		chipmode[BACKUP0_SET / 4] = LOWERED;
		if (!(chipmode[BACKUP0 / 4] & LOWERED))
			return 1;
		if (go(pwm, HIGH_LOW)) {
			fprintf(stderr, "PWM11 does not take the new duty cycle\n");
			return 1;
		}
	}
	/* Above the default is another chip's voltage: only what "low" did is undone. */
	if (normal && high > HIGH_DEFAULT) {
		if (go(pwm, HIGH_DEFAULT)) {
			fprintf(stderr, "PWM11 does not take the new duty cycle\n");
			return 1;
		}
		chipmode[BACKUP0_CLR / 4] = LOWERED;
	}
	print(pwm[PWM11_HIGH / 4]);
	return 0;
}
