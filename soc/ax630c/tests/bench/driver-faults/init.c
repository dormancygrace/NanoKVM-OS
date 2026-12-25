#include "nolibc.h"
#include <linux/types.h>
#include "hwcrypto.h"
static unsigned char a[300000], b[300000];
static int fd;
static void say(const char *n, int r) { printf("INIT %s: %d errno %d\n", n, r, r < 0 ? errno : 0); }
static int run_aes(unsigned len) { struct hwcrypto_request r; memset(&r, 0, sizeof r); r.version = HWCRYPTO_ABI; r.algorithm = HWCRYPTO_ALG_AES; r.mode = HWCRYPTO_MODE_CTR; r.encrypt = 1; r.key_length = 16; r.input = (unsigned long)a + 3; r.output = (unsigned long)b + 5; r.length = r.output_length = len; memset(r.iv, 255, 16); return ioctl(fd, HWCRYPTO_RUN, &r); }
static int run_sha(unsigned len) { struct hwcrypto_request r; memset(&r, 0, sizeof r); r.version = HWCRYPTO_ABI; r.algorithm = HWCRYPTO_ALG_SHA256; r.input = (unsigned long)a + 3; r.length = len; return ioctl(fd, HWCRYPTO_RUN, &r); }
static int gcm(int enc, unsigned len) { struct hwcrypto_gcm_request r; memset(&r, 0, sizeof r); r.version = HWCRYPTO_ABI; r.encrypt = enc; r.key_length = 32; r.h[0] = 7; r.input = (unsigned long)a + 1; r.output = (unsigned long)b + 9; r.length = len; int e = ioctl(fd, HWCRYPTO_GCM, &r); return e ? e : (int)r.length; }
static int batch(void) { struct hwcrypto_gcm_batch_record c[16]; struct hwcrypto_gcm_batch_request r; memset(c, 0, sizeof c); memset(&r, 0, sizeof r); r.version = HWCRYPTO_ABI; r.count = 16; r.key_length = 16; r.records = (unsigned long)c; for (int i = 0; i < 16; i++) { c[i].data = (unsigned long)b + 3000 * i; c[i].length = 1200 + i; c[i].aad_length = 12; } return ioctl(fd, HWCRYPTO_GCM_BATCH, &r); }
static int ctrsha(void) { struct hwcrypto_ctr_sha1_packet c[16]; struct hwcrypto_ctr_sha1_request r; memset(c, 0, sizeof c); memset(&r, 0, sizeof r); r.version = HWCRYPTO_ABI; r.count = 16; r.packets = (unsigned long)c; for (int i = 0; i < 16; i++) { c[i].data = (unsigned long)b + 3000 * i; c[i].length = 1216; c[i].crypt_offset = 12; c[i].crypt_length = 1200; } int e = ioctl(fd, HWCRYPTO_CTR_SHA1, &r); return e ? e : (int)r.count; }
static void all(void) { say("aes 1000", run_aes(1000)); say("aes 65536", run_aes(65536)); say("sha 4096", run_sha(4096)); static const int n[] = {16, 1008, 65536, 65552, 200000}; for (int i = 0; i < 5; i++) { say("gcm seal", gcm(1, n[i])); say("gcm open", gcm(0, n[i])); } say("batch", batch()); say("ctr+sha1", ctrsha()); }
static void lose(void) { mkdir("/sys", 0755); mount("s", "/sys", "sysfs", 0, 0); int f = open("/sys/module/fake/parameters/drop", O_WRONLY); if (f < 0) say("drop", f); write(f, "1", 1); close(f); }
int main(void)
{
	mount("d", "/dev", "devtmpfs", 0, 0); fd = open("/dev/nanokvm-hwcrypto", O_RDWR); say("open", fd);
	if (fd >= 0) {
		all();
		lose(); say("lost open", gcm(0, 65536)); say("while out of use", run_aes(1000)); sleep(1); all();
		struct hwcrypto_info i; say("info", ioctl(fd, HWCRYPTO_INFO, &i)); say("poisoned", i.poisoned);
	}
	printf("INIT done\n"); reboot(LINUX_REBOOT_CMD_POWER_OFF); for (;;) sleep(1);
}
