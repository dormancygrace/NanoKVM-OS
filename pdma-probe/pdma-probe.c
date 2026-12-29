// SPDX-License-Identifier: GPL-2.0-only
// Watches the AX620E peripheral DMA channel that captures HDMI sound (channel 0)
// and reports each jump of its write position. A poke repeats one register write
// of the driver, to find the write that causes a jump.
//
//   cc -O2 -static -Wall -o pdma-probe pdma-probe.c
//   pdma-probe [-t seconds] [-i step_us] [-r rate] [-p poke] [-f file]
//
// Pokes for channel 2 (LCD) need the LCD service stopped: the tool refuses to
// poke unless channel 0 is the only enabled channel.
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define BASE 0x48a0000
enum { ENABLE = 0, CTRL = 4, START = 0xc, STATE = 0x10, PERF = 0xa4 };
#define HEAD(n) (0x24 + 8 * (n))
#define EVENTS(n) (0xf4 + 16 * (n))
#define ACK(n) (0xf8 + 16 * (n))
#define RAW(n) (0xfc + 16 * (n))
#define SRC(n) (0x1f8 + 16 * (n))
#define DST(n) (0x200 + 16 * (n))

static volatile uint32_t *regs;
static volatile sig_atomic_t stop;
static uint32_t rd(unsigned r) { return regs[r / 4]; }
static void wr(unsigned r, uint32_t v) { regs[r / 4] = v; }
static void on_signal(int s) { (void)s; stop = 1; }
static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static const char *const pokes[] = {
    "none",     // control: only reads
    "enable",   // the same value to ENABLE
    "enable2",  // set and clear the LCD bit in ENABLE, without a start
    "start0",   // zero to START
    "head2", "ack2", "events2", // the other writes of an LCD start
    "ack0",     // clear no event of the sound channel
};

static void poke(int kind) {
    switch (kind) {
    case 1: wr(ENABLE, 1); break;
    case 2: wr(ENABLE, 5); wr(ENABLE, 1); break;
    case 3: wr(START, 0); break;
    case 4: wr(HEAD(2), rd(HEAD(2))); break;
    case 5: wr(ACK(2), 0x3f); break;
    case 6: wr(EVENTS(2), rd(EVENTS(2))); break;
    case 7: wr(ACK(0), 0); break;
    }
}

struct sample { double t; uint32_t dst, enable, head0, raw0, head2, src2, raw2, state, bus; };
#define KEEP 256
static struct sample trace[KEEP];

static void dump(unsigned long n, unsigned count) {
    for (unsigned long i = n >= count ? n - count + 1 : 1; i <= n; i++) {
        struct sample *s = &trace[i % KEEP];
        printf("    %.6f dst=%08x en=%x head0=%08x raw0=%x head2=%08x src2=%08x raw2=%x state=%x bus=%x\n", s->t, s->dst,
               s->enable, s->head0, s->raw0, s->head2, s->src2, s->raw2, s->state, s->bus);
    }
}

int main(int argc, char **argv) {
    double seconds = 60;
    int step = 100, kind = 0, opt;
    unsigned rate = 48000;
    const char *file = "/dev/mem";
    off_t offset = BASE;

    while ((opt = getopt(argc, argv, "t:i:r:p:f:")) != -1) {
        if (opt == 't') seconds = atof(optarg);
        else if (opt == 'i') step = atoi(optarg);
        else if (opt == 'r') rate = (unsigned)atoi(optarg);
        else if (opt == 'f') { file = optarg; offset = 0; }
        else if (opt == 'p') {
            for (kind = 0; kind < (int)(sizeof pokes / sizeof *pokes); kind++)
                if (!strcmp(optarg, pokes[kind])) break;
            if (kind == (int)(sizeof pokes / sizeof *pokes)) { fprintf(stderr, "unknown poke\n"); return 2; }
        } else return 2;
    }
    // Two 16-bit channels, four periods of 20 ms.
    const int32_t period = (int32_t)(rate / 50 * 4), ring = period * 4;
    const double speed = rate * 4.0;

    int fd = open(file, O_RDWR | O_SYNC);
    if (fd < 0) { perror(file); return 1; }
    regs = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, offset);
    if (regs == MAP_FAILED) { perror("mmap"); return 1; }
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (mlockall(MCL_CURRENT | MCL_FUTURE)) perror("mlockall");
    struct sched_param prio = { .sched_priority = 20 };
    if (sched_setscheduler(0, SCHED_FIFO, &prio)) perror("sched_setscheduler");

    printf("enable=%x ctrl=%x state=%x perf=%x timeouts=%x/%x priority=%x irq=%x/%x bus=%x\n", rd(ENABLE), rd(CTRL), rd(STATE), rd(PERF),
           rd(0x14), rd(0x18), rd(0x1c), rd(0xd8), rd(0xdc), rd(0xec));
    if (!(rd(ENABLE) & 1)) { fprintf(stderr, "the sound channel is not running\n"); return 1; }

    // The lowest address seen in two turns of the ring is its start, to within one step.
    uint32_t low = UINT32_MAX;
    for (double end = now() + 0.2; now() < end; usleep(50)) {
        uint32_t v = rd(DST(0));
        if (v < low) low = v;
    }
    low &= ~63u;

    double begin = now(), last = begin, lcd_edge = 0, worst = 0;
    uint32_t dst = rd(DST(0)), enable = rd(ENABLE), src2 = rd(SRC(2)), head2 = rd(HEAD(2));
    const char *edge = "none";
    unsigned long n = 0, jumps = 0, lcd = 0, done = 0, refused = 0;
    int after = 0;
    printf("ring=%08x period=%d poke=%s\n", low, period, pokes[kind]);
    while (!stop && last - begin < seconds) {
        usleep((useconds_t)step);
        if (kind) {
            if (rd(ENABLE) == 1) { poke(kind); done++; }
            else refused++;
        }
        struct sample *s = &trace[++n % KEEP];
        // The clock is read on both sides, so a preemption between them shows as a long step, not as a jump.
        double t0 = now();
        s->dst = rd(DST(0));
        double t = now();
        if (t - t0 > 0.001) { t0 = now(); s->dst = rd(DST(0)); t = now(); }
        s->t = t - begin;
        s->enable = rd(ENABLE);
        s->head0 = rd(HEAD(0));
        s->raw0 = rd(RAW(0));
        s->src2 = rd(SRC(2));
        s->raw2 = rd(RAW(2));
        s->state = rd(STATE);
        s->bus = rd(0xec);
        s->head2 = rd(HEAD(2));
        // A short LCD transfer can end between two samples: it still leaves another source address.
        if (((s->enable ^ enable) & 4) || s->src2 != src2 || s->head2 != head2) {
            int busy = s->enable >> 2 & 1;
            if (((s->enable ^ enable) & 4) || !busy) { lcd_edge = t; edge = busy ? "start" : "end"; lcd++; }
        }
        src2 = s->src2;
        head2 = s->head2;
        enable = s->enable;
        if (!(enable & 1)) { printf("  %.3f the sound channel stopped\n", s->t); break; }
        if (t - last > worst) worst = t - last;

        double error = (double)(int32_t)(s->dst - dst) - (t - last) * speed;
        while (error > ring / 2.0) error -= ring;
        while (error <= -ring / 2.0) error += ring;
        if (error > period / 4.0 || error < -period / 4.0) {
            jumps++;
            printf("  JUMP %lu at %.6f: %+.0f bytes, was at %d of %d in period %d, step %.0f us, last LCD edge (%s) %.0f us before%s\n",
                   jumps, s->t, error, (int32_t)(dst - low) % period, period, (int32_t)(dst - low) / period,
                   (t - last) * 1e6, edge, lcd_edge ? (t - lcd_edge) * 1e6 : -1.0,
                   s->dst - low < 256 ? ", MAY BE A CAPTURE RESTART" : "");
            dump(n, 12);
            after = 6;
        } else if (after && !--after) {
            printf("   then\n");
            dump(n, 6);
        }
        dst = s->dst;
        last = t;
    }
    printf("poke=%s seconds=%.0f jumps=%lu pokes=%lu refused=%lu lcd_edges=%lu steps=%lu longest_step_us=%.0f\n", pokes[kind],
           last - begin, jumps, done, refused, lcd, n, worst * 1e6);
    return 0;
}
