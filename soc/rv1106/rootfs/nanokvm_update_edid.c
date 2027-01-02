// SPDX-License-Identifier: GPL-3.0-only
/*
 * The monitor profile tool of the Luckfox PicoKVM Lite. The TC358743 keeps
 * its EDID in RAM: a profile is given to the driver, which pulses hot-plug
 * detect so that the source reads it, and saved, and nanokvm-modules gives the
 * saved one (or the image's default) to the driver again at every boot.
 *
 *   nanokvm_update_edid FILE       install the 256-byte profile and save it
 *   nanokvm_update_edid --boot     install the saved profile, else DEFAULT
 *   nanokvm_update_edid --dump FILE   write the bridge's profile to FILE
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <linux/v4l2-subdev.h>

#define SAVED "/etc/nkos/monitor_edid.bin"
#define DEFAULT "/usr/share/nanokvm/edid/default.bin"
#define BRIDGE "tc358743"
enum { SIZE = 256 };

static int load(const char *path, unsigned char data[SIZE])
{
	FILE *file = fopen(path, "rb");
	if (!file)
		return -1;
	int ok = fread(data, 1, SIZE, file) == SIZE && fgetc(file) == EOF;
	int error = ferror(file) ? errno : ok ? 0 : EINVAL;
	if (fclose(file))
		return -1;
	if (!error)
		return 0;
	errno = error;
	return -1;
}

static int valid_profile(const unsigned char data[SIZE])
{
	static const unsigned char header[] = {0, 255, 255, 255, 255, 255, 255, 0};
	if (memcmp(data, header, sizeof(header)) || data[126] != 1)
		return 0;
	for (int block = 0; block < SIZE; block += 128) {
		unsigned char sum = 0;
		for (int i = 0; i < 128; i++)
			sum += data[block + i];
		if (sum)
			return 0;
	}
	return 1;
}

// Through a temporary file, so that a power cut leaves the old profile.
static int store(const char *path, const unsigned char data[SIZE])
{
	char temporary[128];
	if (snprintf(temporary, sizeof(temporary), "%s.new", path) >= (int)sizeof(temporary)) {
		errno = ENAMETOOLONG;
		return -1;
	}
	int fd = open(temporary, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0644);
	if (fd < 0)
		return -1;
	ssize_t n = write(fd, data, SIZE);
	int error = n < 0 ? errno : EIO;
	if (n == SIZE && fsync(fd))
		n = -1, error = errno;
	if (close(fd) < 0)
		return -1;
	if (n == SIZE)
		return rename(temporary, path);
	unlink(temporary);
	errno = error;
	return -1;
}

// The bridge's subdevice node, by the name the driver gives it.
static int open_bridge(void)
{
	DIR *dir = opendir("/sys/class/video4linux");
	struct dirent *entry;
	int fd = -1;
	if (!dir)
		return -1;
	while (fd < 0 && (entry = readdir(dir))) {
		char path[300], name[64] = "";
		if (strncmp(entry->d_name, "v4l-subdev", 10))
			continue;
		snprintf(path, sizeof(path), "/sys/class/video4linux/%s/name", entry->d_name);
		FILE *file = fopen(path, "r");
		if (!file)
			continue;
		if (fgets(name, sizeof(name), file) && !strncmp(name, BRIDGE, strlen(BRIDGE))) {
			snprintf(path, sizeof(path), "/dev/%s", entry->d_name);
			fd = open(path, O_RDWR | O_CLOEXEC);
		}
		fclose(file);
	}
	closedir(dir);
	if (fd < 0 && !errno)
		errno = ENODEV;
	return fd;
}

static int bridge_edid(int fd, unsigned long request, unsigned char data[SIZE])
{
	struct v4l2_subdev_edid edid = { .pad = 0, .start_block = 0, .blocks = SIZE / 128, .edid = data };
	if (ioctl(fd, request, &edid))
		return -1;
	if (edid.blocks != SIZE / 128) {
		errno = EIO;
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	unsigned char current[SIZE], profile[SIZE];
	int dump = argc == 3 && !strcmp(argv[1], "--dump");
	int boot = argc == 2 && !strcmp(argv[1], "--boot");
	if (argc != 2 && !dump)
		return 2;
	int fd = open_bridge();
	if (fd < 0)
		goto fail;
	if (dump) {
		if (bridge_edid(fd, VIDIOC_SUBDEV_G_EDID, current) || store(argv[2], current))
			goto fail;
		return 0;
	}
	if (boot) {
		if ((load(SAVED, profile) || !valid_profile(profile)) && load(DEFAULT, profile))
			goto fail;
	} else if (load(argv[1], profile)) {
		goto fail;
	}
	if (!valid_profile(profile)) {
		fputs("Invalid monitor EDID\n", stderr);
		return 1;
	}
	if (!boot && !bridge_edid(fd, VIDIOC_SUBDEV_G_EDID, current) && !memcmp(current, profile, SIZE)) {
		if (store(SAVED, profile))
			goto fail;
		puts("Requested EDID already installed; flash write skipped");
		return 0;
	}
	if (bridge_edid(fd, VIDIOC_SUBDEV_S_EDID, profile) || bridge_edid(fd, VIDIOC_SUBDEV_G_EDID, current))
		goto fail;
	if (memcmp(current, profile, SIZE)) {
		fputs("TC358743 EDID readback mismatch\n", stderr);
		return 1;
	}
	if (!boot && store(SAVED, profile))
		goto fail;
	return 0;
fail:
	perror("TC358743 EDID");
	return 1;
}
