#define _GNU_SOURCE
/* The loop device holds the carrier open for writing until PID 1 exits.
 * Run last in BusyBox init, after OpenRC has remounted the root read-only.
 * Freezing ext4 flushes the journal without detaching the running root.
 */
#include <fcntl.h>
#include <linux/fs.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

static int on_device(int fd, const char *name)
{
	struct stat fs, dev;

	return !fstat(fd, &fs) && !stat(name, &dev) && S_ISBLK(dev.st_mode) &&
	       fs.st_dev == dev.st_rdev;
}

int main(void)
{
	struct statvfs vfs;
	int root = open("/", O_RDONLY | O_DIRECTORY);
	int carrier = open("/media/stock", O_RDONLY | O_DIRECTORY | O_NOFOLLOW);

	if (getppid() != 1 || !on_device(root, "/dev/loop0") ||
	    !on_device(carrier, "/dev/mmcblk0p17") ||
	    fstatvfs(root, &vfs) || !(vfs.f_flag & ST_RDONLY)) {
		fputs("nkos: expected read-only loop root over eMMC at shutdown\n", stderr);
		return 1;
	}
	if (syncfs(carrier) || ioctl(carrier, FIFREEZE, 0)) {
		perror("nkos: cannot freeze carrier");
		return 1;
	}
	puts("nkos: carrier frozen");
	return 0;
}
