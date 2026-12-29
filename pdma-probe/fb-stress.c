// SPDX-License-Identifier: GPL-2.0-only
// Redraws the whole LCD in two alternating greys as fast as the driver takes it.
//   cc -O2 -static -Wall -o fb-stress fb-stress.c; fb-stress SECONDS
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv) {
    enum { PIXELS = 172 * 320 };
    int fd = open("/dev/fb0", O_RDWR);
    if (argc != 2 || fd < 0) { perror("fb0"); return 1; }
    volatile uint16_t *fb = mmap(NULL, PIXELS * 2, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (fb == MAP_FAILED) { perror("mmap"); return 1; }
    unsigned long n = 0;
    for (time_t end = time(NULL) + atoi(argv[1]); time(NULL) < end; n++) {
        for (int i = 0; i < PIXELS; i++) fb[i] = n & 1 ? 0x8c51 : 0x8410;
        usleep(5000);
    }
    printf("frames written: %lu\n", n);
    return 0;
}
