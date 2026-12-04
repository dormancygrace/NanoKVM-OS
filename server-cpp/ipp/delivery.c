#define _GNU_SOURCE
#include "usb/print_delivery.h"

#include <errno.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <string.h>
#include <sys/time.h>

/* Redirect the converter's seekable stdout to an anonymous, job-owned file. */
int nkos_convert_pdf(char **argv)
{
    int pdf = memfd_create("nanokvm-print", MFD_CLOEXEC);
    if (pdf < 0) return -1;
    posix_spawn_file_actions_t actions;
    pid_t pid;
    int error = posix_spawn_file_actions_init(&actions);
    if (!error) {
        error = posix_spawn_file_actions_adddup2(&actions, pdf, STDOUT_FILENO);
        if (!error) error = posix_spawn(&pid, argv[0], &actions, NULL, argv, environ);
        posix_spawn_file_actions_destroy(&actions);
    }
    if (!error) {
        int status;
        pid_t waited;
        do { waited = waitpid(pid, &status, 0); } while (waited < 0 && errno == EINTR);
        if (waited == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0)
            return pdf;
    }
    close(pdf);
    return -1;
}

/* Pass the anonymous PDF and a private acknowledgement channel to the tab.
 * Closing either side wakes the other, including on server or engine restart. */
int nkos_deliver_pdf(int receiver, int pdf)
{
    int reply[2], ok = 0;
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, reply) != 0)
        return 0;
    char byte = 'P';
    struct iovec iov = { &byte, 1 };
    union { struct cmsghdr align; char data[CMSG_SPACE(sizeof(int) * 2)]; } control = {0};
    struct msghdr msg = { .msg_iov = &iov, .msg_iovlen = 1,
                          .msg_control = control.data, .msg_controllen = sizeof(control.data) };
    struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);
    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type = SCM_RIGHTS;
    cmsg->cmsg_len = CMSG_LEN(sizeof(int) * 2);
    int fds[] = { pdf, reply[1] };
    memcpy(CMSG_DATA(cmsg), fds, sizeof(fds));
    int sent = sendmsg(receiver, &msg, MSG_NOSIGNAL);
    close(reply[1]);
    if (sent == 1) {
        struct timeval timeout = { .tv_sec = 120 };
        if (setsockopt(reply[0], SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0)
            ok = recv(reply[0], &byte, 1, 0) == 1 && byte == 'Y';
    }
    close(reply[0]);
    return ok;
}
