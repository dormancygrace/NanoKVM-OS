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

/* A set *cancel ends the wait early with ECANCELED. */
static inline int nanokvm_recovery_wait(unsigned ms, const unsigned char *cancel)
{
    if (!cancel) return nanokvm_receiver_wait_ms(ms);
    for (;;) {
        if (__atomic_load_n(cancel, __ATOMIC_ACQUIRE)) { errno = ECANCELED; return -1; }
        if (!ms) return 0;
        const unsigned step = ms < 100U ? ms : 100U;
        if (nanokvm_receiver_wait_ms(step) < 0) return -1;
        ms -= step;
    }
}

/* cancel (optional) lets a stopping server leave. The receiver then stays in
 * reset: whoever starts next releases it and waits the full quiet window,
 * which a receiver released halfway through its startup would not get. */
static inline int nanokvm_recover_pcie(unsigned settle_ms, int deep, const unsigned char *cancel)
{
    int fd = open("/sys/bus/platform/devices/hdmi-reset/asserted", O_WRONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    int result = nanokvm_reset_level(fd, 1);
    if (!result) result = nanokvm_recovery_wait(deep ? 4000 : 1000, cancel);
    int error = result ? errno : 0;
    if (error == ECANCELED) { close(fd); errno = error; return -1; }
    /* Even a failed assertion may have reached the line. */
    if (nanokvm_reset_level(fd, 0) < 0 && !error) error = errno;
    if (nanokvm_recovery_wait(deep ? 4000 : settle_ms, cancel) < 0) {
        if (errno == ECANCELED) {
            error = nanokvm_reset_level(fd, 1) < 0 ? errno : ECANCELED;
            close(fd);
            errno = error;
            return -1;
        }
        if (!error) error = errno;
    }
    if (close(fd) < 0 && !error) error = errno;
    if (error) { errno = error; return -1; }
    return 0;
}
