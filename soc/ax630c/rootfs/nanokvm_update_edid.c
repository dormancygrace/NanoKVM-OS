// SPDX-License-Identifier: GPL-3.0-only
// NanoKVM Pro backend for the server's monitor profile tool. The LT6911
// driver validates both checksums, preserves the version, verifies the flash
// and reconnects HDMI. Reading edid (unlike edid_snapshot) also reconnects it.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define EDID "/proc/lt6911_info/edid"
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

// Validate before a live read, which resets the link even without a write.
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

static int store(const char *path, const unsigned char data[SIZE], int flags)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC | flags);
	if (fd < 0)
		return -1;
	// The driver requires one write. Never retry a partial flash operation.
	ssize_t n = write(fd, data, SIZE);
	int error = n < 0 ? errno : EIO;
	if (close(fd) < 0)
		return -1;
	if (n == SIZE)
		return 0;
	errno = error;
	return -1;
}

int main(int argc, char **argv)
{
	unsigned char current[SIZE], profile[SIZE];
	int dump = argc == 3 && !strcmp(argv[1], "--dump");
	if (argc != 2 && !dump)
		return 2;
	if (dump) {
		if (load(EDID "_snapshot", current) || store(argv[2], current, O_TRUNC | O_NOFOLLOW))
			goto fail;
		return 0;
	}
	if (load(argv[1], profile))
		goto fail;
	if (!valid_profile(profile)) {
		fputs("Invalid monitor EDID\n", stderr);
		return 1;
	}
	// Only an explicit selection may restore a missing snapshot. The server
	// holds VIN paused until this process exits.
	if (load(EDID "_snapshot", current) && load(EDID, current))
		goto fail;
	if (!memcmp(current, profile, SIZE)) {
		puts("Requested EDID already installed; flash write skipped");
		return 0;
	}
	if (store(EDID, profile, 0) || load(EDID "_snapshot", current))
		goto fail;
	if (memcmp(current, profile, SIZE)) {
		fputs("LT6911 EDID readback mismatch\n", stderr);
		return 1;
	}
	return 0;
fail:
	perror("LT6911 EDID");
	return 1;
}
