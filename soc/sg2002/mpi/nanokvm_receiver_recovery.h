#pragma once
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include "nanokvm_receiver_timing.h"

/* A stuck DesignWare adapter can report either a timeout or a retry.
 * Only classify transfer errors, never an unsuccessful lock acquisition. */
static inline int nanokvm_stuck_bus(int error)
{
    return error == ETIMEDOUT || error == EAGAIN;
}

/* PCIe only. Caller owns the receiver file lock through the complete quiet
 * window. Use the kernel-owned active-low line, never the global GPIO number. */
static inline int nanokvm_reset_level(int fd, int asserted)
{
    if (lseek(fd, 0, SEEK_SET) < 0) return -1;
    ssize_t n;
    do { n = write(fd, asserted ? "1" : "0", 1); } while (n < 0 && errno == EINTR);
    if (n == 1) return 0;
    if (n >= 0) errno = EIO;
    return -1;
}

static inline int nanokvm_recover_pcie(unsigned settle_ms, int deep)
{
    int fd = open("/sys/bus/platform/devices/hdmi-reset/asserted", O_WRONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    int result = nanokvm_reset_level(fd, 1);
    if (!result) result = nanokvm_receiver_wait_ms(deep ? 4000 : 1000);
    int error = result ? errno : 0;
    /* Even a failed assertion may have reached the line. */
    if (nanokvm_reset_level(fd, 0) < 0 && !error) error = errno;
    if (close(fd) < 0 && !error) error = errno;
    if (nanokvm_receiver_wait_ms(deep ? 4000 : settle_ms) < 0 && !error) error = errno;
    if (error) { errno = error; return -1; }
    return 0;
}
