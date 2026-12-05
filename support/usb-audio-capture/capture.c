// USB host speaker capture -> 20 ms length-prefixed Opus packets on stdout.
// The encoder runs on the SoC's small core (/dev/nanokvm-opus, nanokvm_c906l).
#include <tinyalsa/asoundlib.h>
#include "nanokvm_opus.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <math.h>
#include <poll.h>
#include <sound/asound.h>
#include <sound/tlv.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <unistd.h>

static int write_all(const void *buffer, size_t size) {
    const char *p = buffer;
    while (size) {
        ssize_t n = write(STDOUT_FILENO, p, size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        p += n; size -= (size_t)n;
    }
    return 0;
}

enum { UNITY_GAIN = 1 << 15 };

struct host_audio {
    int fd;
    struct snd_ctl_elem_id rate;
    struct snd_ctl_elem_id volume;
    struct snd_ctl_elem_id capture_switch;
    double min_db;
    double db_per_step;
    long volume_step;
    int gain;
};

static int host_volume_open(struct host_audio *h) {
    struct snd_ctl_elem_info info = {.id = h->volume};
    // The ALSA volume value is a step index. Its TLV gives the endpoints in 1/100 dB.
    struct {
        unsigned int numid, length, type, size;
        int min_db, max_db;
    } range = {.numid = h->volume.numid, .length = 4 * sizeof(int)};
    if (ioctl(h->fd, SNDRV_CTL_IOCTL_ELEM_INFO, &info) < 0 ||
        ioctl(h->fd, SNDRV_CTL_IOCTL_TLV_READ, &range) < 0)
        return -1;
    if (info.value.integer.max <= 0 || range.type != SNDRV_CTL_TLVT_DB_MINMAX ||
        range.size != 2 * sizeof(int) || range.min_db >= range.max_db || range.max_db > 0) {
        errno = EINVAL;
        return -1;
    }

    h->min_db = range.min_db / 100.0;
    h->db_per_step = (range.max_db - range.min_db) / (100.0 * info.value.integer.max);
    return 0;
}

static int host_audio_open(struct host_audio *h, unsigned int card) {
    char path[32];
    snprintf(path, sizeof(path), "/dev/snd/controlC%u", card);
    h->fd = open(path, O_RDONLY | O_CLOEXEC);
    if (h->fd < 0) return -1;

    struct snd_ctl_elem_id ids[64];
    struct snd_ctl_elem_list list = {.space = 64, .pids = ids};
    if (ioctl(h->fd, SNDRV_CTL_IOCTL_ELEM_LIST, &list) < 0) return -1;
    for (unsigned int i = 0; i < list.used; i++) {
        const char *name = (const char *)ids[i].name;
        if (!strcmp(name, "Capture Rate")) h->rate = ids[i];
        else if (!strcmp(name, "PCM Capture Volume")) h->volume = ids[i];
        else if (!strcmp(name, "PCM Capture Switch")) h->capture_switch = ids[i];
    }
    int has_volume = h->volume.numid != 0;
    int has_switch = h->capture_switch.numid != 0;
    if (!h->rate.numid || has_volume != has_switch) {
        errno = ENOENT;
        return -1;
    }

    int subscribe = 1;
    if (ioctl(h->fd, SNDRV_CTL_IOCTL_SUBSCRIBE_EVENTS, &subscribe) < 0) return -1;
    // An already-enumerated gadget may retain fixed volume during an app upgrade.
    return has_volume ? host_volume_open(h) : 0;
}

static long host_control_read(int fd, const struct snd_ctl_elem_id *id) {
    struct snd_ctl_elem_value value = {.id = *id};
    if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_READ, &value) < 0) return -1;
    return value.value.integer.value[0];
}

static int host_apply_volume(struct host_audio *h, short *samples, size_t count) {
    if (!h->volume.numid) return 0;

    long enabled = host_control_read(h->fd, &h->capture_switch);
    if (enabled < 0) return -1;
    if (!enabled) {
        memset(samples, 0, count * sizeof(*samples));
        return 0;
    }

    long step = host_control_read(h->fd, &h->volume);
    if (step < 0) return -1;
    if (step != h->volume_step) {
        double db = h->min_db + step * h->db_per_step;
        h->gain = (int)lround(UNITY_GAIN * pow(10.0, db / 20.0));
        h->volume_step = step;
    }
    if (h->gain != UNITY_GAIN) {
        for (size_t i = 0; i < count; i++)
            samples[i] = (short)(samples[i] * h->gain / UNITY_GAIN);
    }
    return 0;
}

// Subscribed before the first read, so a change between the read and poll() is not lost.
// Capture Rate reads 0 while the host's playback is off. Wait for the kernel's notification
// rather than letting the server restart the helper every two seconds.
static int host_rate_wait(struct host_audio *h) {
    for (;;) {
        long rate = host_control_read(h->fd, &h->rate);
        if (rate < 0) return -1;
        if (rate > 0) return 0;
        struct pollfd p = {.fd = h->fd, .events = POLLIN};
        if (poll(&p, 1, -1) < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        struct snd_ctl_event events[8];
        if ((p.revents & POLLIN) && read(h->fd, events, sizeof(events)) < 0 && errno != EINTR) return -1;
    }
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    pid_t parent = getppid();
    if (parent == 1 || prctl(PR_SET_PDEATHSIG, SIGTERM) < 0 || getppid() != parent) return 1;
    int from_stdin = strcmp(argv[1], "--encode-stdin") == 0;
    int benchmark = strcmp(argv[1], "--benchmark") == 0;
    unsigned int count = 0;
    long long encode_ns = 0;
    unsigned long card = 0;
    struct pcm *pcm = NULL;
    struct host_audio host = {.fd = -1, .volume_step = -1};
    struct pcm_config config = {
        .channels = 2, .rate = 48000, .period_size = 960,
        .period_count = 4, .format = PCM_FORMAT_S16_LE,
    };
    if (!from_stdin && !benchmark) {
        char *end;
        card = strtoul(argv[1], &end, 10);
        if (*end || end == argv[1] || card > 255) return 2;
        if (host_audio_open(&host, (unsigned int)card) < 0) {
            fprintf(stderr, "USB audio: ALSA controls: %s\n", strerror(errno));
            if (host.fd >= 0) close(host.fd);
            return 1;
        }
    }
    int status = 1;
    int encoder = open("/dev/nanokvm-opus", O_RDWR | O_CLOEXEC);
    struct nanokvm_opus_setup setup = { .bitrate = 192000, .complexity = 3, .vbr_constraint = 1 };
    if (encoder < 0 || ioctl(encoder, NANOKVM_OPUS_SETUP, &setup) < 0) {
        fprintf(stderr, "USB audio: Opus encoder: %s\n", strerror(errno));
        goto done;
    }
    short buffer[960 * 2];
    unsigned char packet[1275];
    for (;;) {
        size_t filled = 0;
        if (benchmark) {
            if (count == 500) {
                fprintf(stderr, "{\"audioSeconds\":10,\"encodeCpuSeconds\":%.6f,\"encodeCorePercent\":%.3f,\"bitrate\":192000,\"complexity\":3}\n", encode_ns / 1e9, encode_ns / 1e8);
                status = 0; goto done;
            }
            for (unsigned int i = 0; i < 960; i++) {
                double phase = (count * 960 + i) / 48000.0;
                buffer[i*2] = (short)(6000*sin(2*3.141592653589793*440*phase));
                buffer[i*2+1] = (short)(6000*sin(2*3.141592653589793*880*phase));
            }
            filled = 960;
        }
        while (filled < 960) {
            if (from_stdin) {
                size_t n = fread(buffer + filled * 2, 4, 960 - filled, stdin);
                if (n == 0) { status = ferror(stdin) || filled != 0; goto done; }
                filled += n;
                continue;
            }
            if (!pcm) {
                if (host_rate_wait(&host) < 0) {
                    fprintf(stderr, "USB audio: ALSA controls: %s\n", strerror(errno));
                    goto done;
                }
                pcm = pcm_open((unsigned int)card, 0, PCM_IN, &config);
                if (!pcm || !pcm_is_ready(pcm)) {
                    fprintf(stderr, "USB audio: %s\n", pcm ? pcm_get_error(pcm) : "open failed");
                    goto done;
                }
            }
            int frames = pcm_readi(pcm, buffer + filled * 2, 960 - filled);
            if (frames == -EPIPE && pcm_prepare(pcm) == 0) { filled = 0; continue; }
            if (frames <= 0) {
                // Only a host that stopped playing is waited for again; any other error ends the
                // helper as before.
                if (host_control_read(host.fd, &host.rate) != 0) {
                    fprintf(stderr, "USB audio: %s\n", pcm_get_error(pcm));
                    goto done;
                }
                pcm_close(pcm);
                pcm = NULL;
                filled = 0;
                continue;
            }
            filled += (size_t)frames;
        }
        if (pcm && host_apply_volume(&host, buffer, sizeof(buffer) / sizeof(*buffer)) < 0) {
            fprintf(stderr, "USB audio: volume control: %s\n", strerror(errno));
            goto done;
        }
        struct timespec before, after;
        if (benchmark) clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &before);
        struct nanokvm_opus_encode frame = {
            .pcm = (unsigned long)buffer, .packet = (unsigned long)packet, .packet_size = sizeof(packet),
        };
        int bytes = ioctl(encoder, NANOKVM_OPUS_ENCODE, &frame);
        if (benchmark) {
            clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &after);
            encode_ns += (after.tv_sec-before.tv_sec)*1000000000LL + after.tv_nsec-before.tv_nsec;
            count++;
        }
        if (bytes <= 0) { fprintf(stderr, "USB audio: Opus encoder: %s\n", strerror(errno)); goto done; }
        unsigned char header[2] = {(unsigned char)(bytes >> 8), (unsigned char)bytes};
        if (write_all(header, sizeof(header)) || write_all(packet, (size_t)bytes)) goto done;
    }
done:
    if (encoder >= 0) close(encoder);
    if (pcm) pcm_close(pcm);
    if (host.fd >= 0) close(host.fd);
    return status;
}
