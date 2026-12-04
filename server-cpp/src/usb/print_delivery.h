#pragma once

/* Local IPC between the IPP engine and the administrator's receiving tab.
 * Each job connects once at admission. A replacement tab cannot inherit it. */
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define NKOS_PRINT_DIR "/run/nanokvm-print"
#define NKOS_PRINT_SOCKET NKOS_PRINT_DIR "/browser"
#define NKOS_PRINT_MAX (16U * 1024 * 1024)

static inline int nkos_print_receiver(void)
{
    struct sockaddr_un addr = { .sun_family = AF_UNIX, .sun_path = NKOS_PRINT_SOCKET };
    int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd >= 0 && connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}
