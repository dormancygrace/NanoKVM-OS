// USB host speaker capture (or, with --mic, a USB microphone; with --hdmi, the sound of the HDMI input) -> 20 ms
// length-prefixed Opus packets on stdout.
// On the SG2002 the encoder runs on the SoC's small core (/dev/nanokvm-opus, nanokvm_c906l); built with
// NANOKVM_OPUS_CPU (the AX630C, which has no such core) it is libopus on the CPU with the same settings.
// With --play, the other way: PCM from the browser to the gadget's microphone (see play()).
#include <tinyalsa/asoundlib.h>
#ifdef NANOKVM_OPUS_CPU
#include <opus.h>
#else
#include "nanokvm_opus.h"
#endif
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <math.h>
#include <poll.h>
#include <stdint.h>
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

// --mic CARD DEVICE: a USB microphone (a camera's) in the host role. Its channels and rate are what the device offers:
// two channels are kept as they are, one is heard in both; another rate is resampled (linear) to the encoder's
// 48 kHz. Its volume is the device's own ALSA control, set by the server. Any read error ends the helper.
//
// --hdmi CARD RATE: the sound of the HDMI input (the Pro's receiver, an I2S clock master the capture follows). The
// card takes any rate, so RATE is the one the receiver reports for the source; it is resampled the same way. The
// server restarts the helper when the source changes its rate. A source can stop its audio, and with it the clock of
// the capture: after HDMI_STOPPED_MS without a period (20 ms) the sound has ended, and a packet of silence follows
// it. Without one Chromium draws the last sound out for up to half a second. The helper then mostly ends by itself
// (ALSA gives the next read up with an I/O error 110 ms or more after the last period), or the server ends it, as
// the receiver reports the end 90 ms after the last sample at the earliest.
enum { MIC_FRAMES = 4096, HDMI_STOPPED_MS = 60 };
static const char *mic_name = "USB microphone";

struct mic {
    struct pcm *pcm;
    unsigned int channels, rate;
    short in[(MIC_FRAMES + 1) * 2];  // stereo frames read and not yet used up
    unsigned int have;
    unsigned long long pos;          // read position in in[], 16.16 frames
    short raw[MIC_FRAMES * 2];
    int hdmi;
    int running;                     // HDMI: periods arrive, so their absence means that the source stopped
};

static struct pcm *mic_try(unsigned int card, unsigned int device, unsigned int channels, unsigned int rate) {
    struct pcm_config config = {
        .channels = channels, .rate = rate, .period_size = rate / 50,
        .period_count = 4, .format = PCM_FORMAT_S16_LE,
    };
    struct pcm *pcm = pcm_open(card, device, PCM_IN, &config);
    if (pcm && pcm_is_ready(pcm)) return pcm;
    if (pcm) pcm_close(pcm);
    return NULL;
}

// The device's channel and rate ranges are met with what this helper takes (one or two channels, 8-192 kHz):
// two channels before one, and as USB rates are discrete, 48 kHz, the common rates below it, then the ends.
static int mic_open(struct mic *m, unsigned int card, unsigned int device) {
    struct pcm_params *params = pcm_params_get(card, device, PCM_IN);
    if (!params) {
        fprintf(stderr, "%s: no capture device %u on card %u\n", mic_name, device, card);
        return -1;
    }
    unsigned int cmin = pcm_params_get_min(params, PCM_PARAM_CHANNELS);
    unsigned int cmax = pcm_params_get_max(params, PCM_PARAM_CHANNELS);
    unsigned int rmin = pcm_params_get_min(params, PCM_PARAM_RATE);
    unsigned int rmax = pcm_params_get_max(params, PCM_PARAM_RATE);
    pcm_params_free(params);
    unsigned int lo = rmin > 8000 ? rmin : 8000, hi = rmax < 192000 ? rmax : 192000;
    if (cmin > 2 || cmax < 1 || lo > hi) {
        fprintf(stderr, "%s: unsupported device (%u-%u channels, %u-%u Hz)\n", mic_name, cmin, cmax, rmin, rmax);
        return -1;
    }
    unsigned int rates[] = {48000, 44100, 32000, 24000, 16000, 96000, hi, lo};
    for (unsigned int channels = 2; channels >= 1; channels--) {
        if (channels < cmin || channels > cmax) continue;
        for (unsigned int i = 0; i < sizeof rates / sizeof rates[0]; i++) {
            if (rates[i] < lo || rates[i] > hi) continue;
            m->pcm = mic_try(card, device, channels, rates[i]);
            if (m->pcm) {
                m->channels = channels;
                m->rate = rates[i];
                fprintf(stderr, "%s: %u channels at %u Hz\n", mic_name, channels, rates[i]);
                return 0;
            }
        }
    }
    fprintf(stderr, "%s: cannot open device %u on card %u\n", mic_name, device, card);
    return -1;
}

static int hdmi_open(struct mic *m, unsigned int card, unsigned int rate) {
    mic_name = "HDMI audio";
    m->pcm = mic_try(card, 0, 2, rate);
    if (!m->pcm) {
        fprintf(stderr, "%s: cannot open card %u at %u Hz\n", mic_name, card, rate);
        return -1;
    }
    m->channels = 2;
    m->rate = rate;
    m->hdmi = 1;
    fprintf(stderr, "%s: 2 channels at %u Hz\n", mic_name, rate);
    return 0;
}

// Appends up to one period of frames to in[] as stereo. 1: the HDMI source stopped.
static int mic_read(struct mic *m) {
    unsigned int want = m->rate / 50;
    if (want > MIC_FRAMES - m->have) want = MIC_FRAMES - m->have;
    for (;;) {
        if (m->running && pcm_wait(m->pcm, HDMI_STOPPED_MS) == 0) {
            m->running = 0;
            return 1;
        }
        int frames = pcm_readi(m->pcm, m->raw, want);
        if (frames == -EPIPE && pcm_prepare(m->pcm) == 0) continue;
        if (frames <= 0) {
            fprintf(stderr, "%s: %s\n", mic_name, pcm_get_error(m->pcm));
            return -1;
        }
        short *out = m->in + m->have * 2;
        for (int i = 0; i < frames; i++) {
            out[i * 2] = m->raw[i * m->channels];
            out[i * 2 + 1] = m->raw[i * m->channels + m->channels - 1];
        }
        m->have += (unsigned int)frames;
        m->running = m->hdmi;
        return 0;
    }
}

// 960 stereo frames at 48 kHz; silence when the HDMI source stopped.
static int mic_fill(struct mic *m, short *out) {
    unsigned long long step = ((unsigned long long)m->rate << 16) / 48000;
    for (unsigned int i = 0; i < 960; i++) {
        for (;;) {
            unsigned int at = (unsigned int)(m->pos >> 16);
            if (at + 1 < m->have) break;
            unsigned int drop = at < m->have ? at : m->have;
            memmove(m->in, m->in + drop * 2, (m->have - drop) * 2 * sizeof(short));
            m->have -= drop;
            m->pos -= (unsigned long long)drop << 16;
            int stopped = mic_read(m);
            if (stopped < 0) return -1;
            if (stopped) {
                memset(out, 0, 960 * 2 * sizeof(*out));
                return 0;
            }
        }
        unsigned int at = (unsigned int)(m->pos >> 16);
        int frac = (int)(m->pos & 0xffff);
        for (int c = 0; c < 2; c++) {
            int a = m->in[at * 2 + c], b = m->in[(at + 1) * 2 + c];
            // In 64 bits: a full-scale difference (65535) times frac (up to 65535) overflows int.
            out[i * 2 + c] = (short)(a + (int)(((int64_t)(b - a) * frac) >> 16));
        }
        m->pos += step;
    }
    return 0;
}

// --play CARD: the gadget's microphone (the UAC1 function whose playback the computer records). The server sends
// 48 kHz mono S16LE on stdin and reads "on" / "off" lines on stdout: whether the computer records. While it does,
// the PCM stays open and is fed one 10 ms period whenever ALSA has room: the received samples through a jitter
// buffer, silence when there are none (u_audio would otherwise repeat its last packet). The browser's clock and
// the computer's differ slightly, so one sample is dropped or repeated per period while the buffer is off its
// target; an empty buffer waits for the target again.
enum { PLAY_PERIOD = 480, PLAY_RING = 48000, PLAY_TARGET = 1920, PLAY_BAND = 480 };

struct player {
    short ring[PLAY_RING];
    size_t head, fill;
    int primed;
};

static void play_push(struct player *p, const short *samples, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (p->fill == PLAY_RING) { p->head = (p->head + 1) % PLAY_RING; p->fill--; }
        p->ring[(p->head + p->fill) % PLAY_RING] = samples[i];
        p->fill++;
    }
}

static short play_pop(struct player *p) {
    short s = p->ring[p->head];
    p->head = (p->head + 1) % PLAY_RING;
    p->fill--;
    return s;
}

static void play_period(struct player *p, short *out) {
    if (!p->primed && p->fill >= PLAY_TARGET) p->primed = 1;
    if (!p->primed || p->fill < PLAY_PERIOD) {
        memset(out, 0, PLAY_PERIOD * sizeof(*out));
        p->primed = 0;
        return;
    }
    unsigned int n = PLAY_PERIOD;
    if (p->fill > PLAY_TARGET + PLAY_BAND) play_pop(p);              // drop one
    else if (p->fill < PLAY_TARGET - PLAY_BAND) n = PLAY_PERIOD - 1; // repeat one
    for (unsigned int i = 0; i < n; i++) out[i] = play_pop(p);
    if (n < PLAY_PERIOD) out[n] = out[n - 1];
}

static int play(unsigned int card) {
    struct host_audio h = {.fd = -1};
    char path[32];
    snprintf(path, sizeof(path), "/dev/snd/controlC%u", card);
    h.fd = open(path, O_RDONLY | O_CLOEXEC);
    if (h.fd < 0) { fprintf(stderr, "USB microphone: %s: %s\n", path, strerror(errno)); return 1; }
    struct snd_ctl_elem_id ids[64];
    struct snd_ctl_elem_list list = {.space = 64, .pids = ids};
    int subscribe = 1;
    if (ioctl(h.fd, SNDRV_CTL_IOCTL_ELEM_LIST, &list) < 0) list.used = 0;
    for (unsigned int i = 0; i < list.used; i++)
        if (!strcmp((const char *)ids[i].name, "Playback Rate")) h.rate = ids[i];
    if (!h.rate.numid || ioctl(h.fd, SNDRV_CTL_IOCTL_SUBSCRIBE_EVENTS, &subscribe) < 0) {
        fprintf(stderr, "USB microphone: ALSA controls: %s\n", h.rate.numid ? strerror(errno) : "no Playback Rate");
        close(h.fd);
        return 1;
    }
    struct pcm_config config = {
        .channels = 1, .rate = 48000, .period_size = PLAY_PERIOD,
        .period_count = 4, .format = PCM_FORMAT_S16_LE,
    };
    static struct player p;
    struct pcm *pcm = NULL;
    int on = -1, status = 1;
    unsigned char carry[2];
    size_t carried = 0;
    for (;;) {
        long rate = host_control_read(h.fd, &h.rate);
        if (rate < 0) { fprintf(stderr, "USB microphone: ALSA controls: %s\n", strerror(errno)); goto done; }
        if ((rate > 0) != on) {
            on = rate > 0;
            if (pcm) { pcm_close(pcm); pcm = NULL; }
            p.head = p.fill = 0;
            p.primed = 0;
            if (on) {
                pcm = pcm_open(card, 0, PCM_OUT | PCM_NORESTART, &config);
                if (!pcm || !pcm_is_ready(pcm)) {
                    fprintf(stderr, "USB microphone: %s\n", pcm ? pcm_get_error(pcm) : "open failed");
                    goto done;
                }
            }
            if (write_all(on ? "on\n" : "off\n", on ? 3 : 4)) goto done;
        }
        struct pollfd fds[3] = {
            {.fd = STDIN_FILENO, .events = POLLIN}, {.fd = h.fd, .events = POLLIN},
            {.fd = pcm ? pcm_get_file_descriptor(pcm) : -1, .events = POLLOUT},
        };
        if (poll(fds, 3, -1) < 0) {
            if (errno == EINTR) continue;
            goto done;
        }
        if (fds[1].revents & POLLIN) {
            struct snd_ctl_event events[8];
            if (read(h.fd, events, sizeof(events)) < 0 && errno != EINTR) goto done;
        }
        if (fds[0].revents & (POLLIN | POLLHUP | POLLERR)) {
            unsigned char buf[8192];
            memcpy(buf, carry, carried);
            ssize_t n = read(STDIN_FILENO, buf + carried, sizeof(buf) - carried);
            if (n == 0) { status = 0; goto done; }
            if (n < 0 && errno != EINTR && errno != EAGAIN) goto done;
            if (n > 0) {
                size_t bytes = carried + (size_t)n;
                carried = bytes & 1;
                if (carried) carry[0] = buf[bytes - 1];
                short samples[sizeof(buf) / 2];
                memcpy(samples, buf, bytes & ~(size_t)1);
                if (on) play_push(&p, samples, bytes / 2);
            }
        }
        if (pcm && (fds[2].revents & (POLLOUT | POLLERR))) {
            short out[PLAY_PERIOD];
            play_period(&p, out);
            int r = pcm_writei(pcm, out, PLAY_PERIOD);
            // PCM_NORESTART: an underrun comes back here, the stream is prepared and refilled from silence.
            if (r == -EPIPE) { pcm_prepare(pcm); continue; }
            if (r < 0) {
                // The computer stopped recording between the rate read and the write: the next pass sees it.
                if (host_control_read(h.fd, &h.rate) == 0) continue;
                fprintf(stderr, "USB microphone: %s\n", pcm_get_error(pcm));
                goto done;
            }
        }
    }
done:
    if (pcm) pcm_close(pcm);
    close(h.fd);
    return status;
}

#ifdef NANOKVM_OPUS_CPU
typedef OpusEncoder *encoder_t;

static encoder_t encoder_open(void) {
    int err;
    OpusEncoder *e = opus_encoder_create(48000, 2, OPUS_APPLICATION_AUDIO, &err);
    if (e && (opus_encoder_ctl(e, OPUS_SET_BITRATE(192000)) != OPUS_OK ||
              opus_encoder_ctl(e, OPUS_SET_COMPLEXITY(3)) != OPUS_OK ||
              opus_encoder_ctl(e, OPUS_SET_VBR_CONSTRAINT(1)) != OPUS_OK)) {
        opus_encoder_destroy(e);
        e = NULL;
    }
    if (!e) errno = EINVAL;
    return e;
}

static int encoder_frame(encoder_t e, const short *pcm, unsigned char *packet, int size) {
    int bytes = opus_encode(e, pcm, 960, packet, size);
    if (bytes < 0) errno = EIO;
    return bytes;
}

static void encoder_close(encoder_t e) { if (e) opus_encoder_destroy(e); }
#else
typedef int encoder_t;

static encoder_t encoder_open(void) {
    int fd = open("/dev/nanokvm-opus", O_RDWR | O_CLOEXEC);
    struct nanokvm_opus_setup setup = { .bitrate = 192000, .complexity = 3, .vbr_constraint = 1 };
    if (fd >= 0 && ioctl(fd, NANOKVM_OPUS_SETUP, &setup) < 0) {
        int e = errno;
        close(fd);
        errno = e;
        fd = -1;
    }
    return fd;
}

static int encoder_frame(encoder_t e, const short *pcm, unsigned char *packet, int size) {
    struct nanokvm_opus_encode frame = {
        .pcm = (unsigned long)pcm, .packet = (unsigned long)packet, .packet_size = (unsigned)size,
    };
    return ioctl(e, NANOKVM_OPUS_ENCODE, &frame);
}

static void encoder_close(encoder_t e) { if (e >= 0) close(e); }
#endif

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "--play") == 0) {
        pid_t parent = getppid();
        if (parent == 1 || prctl(PR_SET_PDEATHSIG, SIGTERM) < 0 || getppid() != parent) return 1;
        signal(SIGPIPE, SIG_IGN);
        char *end;
        unsigned long card = strtoul(argv[2], &end, 10);
        if (*end || end == argv[2] || card > 255) return 2;
        return play((unsigned int)card);
    }
    int hdmi_mode = argc == 4 && strcmp(argv[1], "--hdmi") == 0;
    int mic_mode = hdmi_mode || (argc == 4 && strcmp(argv[1], "--mic") == 0);
    if (argc != 2 && !mic_mode) return 2;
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
    static struct mic mic;
    if (hdmi_mode) {
        char *end;
        card = strtoul(argv[2], &end, 10);
        if (*end || end == argv[2] || card > 255) return 2;
        unsigned long rate = strtoul(argv[3], &end, 10);
        if (*end || end == argv[3] || rate < 8000 || rate > 192000) return 2;
        if (hdmi_open(&mic, (unsigned int)card, (unsigned int)rate) < 0) return 1;
    } else if (mic_mode) {
        char *end;
        card = strtoul(argv[2], &end, 10);
        if (*end || end == argv[2] || card > 255) return 2;
        unsigned long device = strtoul(argv[3], &end, 10);
        if (*end || end == argv[3] || device > 31) return 2;
        if (mic_open(&mic, (unsigned int)card, (unsigned int)device) < 0) return 1;
    } else if (!from_stdin && !benchmark) {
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
    encoder_t encoder = encoder_open();
#ifdef NANOKVM_OPUS_CPU
    if (!encoder) {
#else
    if (encoder < 0) {
#endif
        fprintf(stderr, "USB audio: Opus encoder: %s\n", strerror(errno));
        goto done;
    }
    short buffer[960 * 2];
    // A listener's decoder outlives this process and its encoder: the server starts a new one when the sound comes
    // back. Opus codes the level of a packet against the one before, so the first sound of a new encoder came out
    // up to ten times too loud after a loud one. A packet of silence first brings both to the same state.
    int silent_start = !from_stdin && !benchmark;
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
        if (mic_mode) {
            if (mic_fill(&mic, buffer) < 0) goto done;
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
        if (silent_start) memset(buffer, 0, sizeof(buffer));
        silent_start = 0;
        struct timespec before, after;
        if (benchmark) clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &before);
        int bytes = encoder_frame(encoder, buffer, packet, (int)sizeof(packet));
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
    encoder_close(encoder);
    if (pcm) pcm_close(pcm);
    if (mic.pcm) pcm_close(mic.pcm);
    if (host.fd >= 0) close(host.fd);
    return status;
}
