/* SPDX-License-Identifier: GPL-3.0-only
 * The crypto engine of the SG2002 for a program that runs without one (pgo/README.md, "Without a device"): preloaded,
 * it answers /dev/nanokvm-hwcrypto as the driver does (platform/hwcrypto.h), in software. The program then takes the
 * code paths it takes on a NanoKVM: packets gathered into batches, one request each.
 * The requests our programs make: AES-CTR (ZeroTier), AES-GCM batches (DTLS, SRTP), AES-CTR with SHA-1 (SRTP). The
 * others fail with EINVAL. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "hwcrypto.h"

static uint8_t sbox[256];
static uint32_t table[4][256];
static pthread_once_t once = PTHREAD_ONCE_INIT;
/* The descriptors open() gave out, one bit each. */
static _Atomic uint64_t ours[16];

static uint32_t load32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void store32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static uint64_t load64(const uint8_t *p) { return (uint64_t)load32(p) << 32 | load32(p + 4); }
static uint32_t ror(uint32_t v, int n) { return v >> n | v << (32 - n); }

static void make_tables(void) {
    uint8_t p = 1, q = 1;
    do { /* p runs over the field, q over the inverses */
        p = p ^ p << 1 ^ (p & 0x80 ? 0x1b : 0);
        q ^= q << 1; q ^= q << 2; q ^= q << 4;
        if (q & 0x80) q ^= 0x09;
        uint8_t x = q ^ (uint8_t)(q << 1 | q >> 7) ^ (uint8_t)(q << 2 | q >> 6) ^ (uint8_t)(q << 3 | q >> 5) ^ (uint8_t)(q << 4 | q >> 4);
        sbox[p] = x ^ 0x63;
    } while (p != 1);
    sbox[0] = 0x63;
    for (int i = 0; i < 256; i++) {
        uint8_t s = sbox[i], d = s << 1 ^ (s & 0x80 ? 0x1b : 0);
        uint32_t t = (uint32_t)d << 24 | s << 16 | s << 8 | (uint8_t)(d ^ s);
        for (int k = 0; k < 4; k++) table[k][i] = k ? ror(t, 8 * k) : t;
    }
}

struct aes { uint32_t rk[60]; int rounds; };

static int aes_key(struct aes *a, const uint8_t *key, uint32_t length) {
    if (length != 16 && length != 24 && length != 32) return -1;
    int n = length / 4;
    uint8_t rcon = 1;
    a->rounds = n + 6;
    for (int i = 0; i < n; i++) a->rk[i] = load32(key + 4 * i);
    for (int i = n; i < 4 * (a->rounds + 1); i++) {
        uint32_t t = a->rk[i - 1];
        if (i % n == 0) t = ror(t, 24);
        if (i % n == 0 || (n > 6 && i % n == 4))
            t = (uint32_t)sbox[t >> 24] << 24 | sbox[t >> 16 & 255] << 16 | sbox[t >> 8 & 255] << 8 | sbox[t & 255];
        if (i % n == 0) {
            t ^= (uint32_t)rcon << 24;
            rcon = rcon << 1 ^ (rcon & 0x80 ? 0x1b : 0);
        }
        a->rk[i] = a->rk[i - n] ^ t;
    }
    return 0;
}

static void aes_block(const struct aes *a, const uint8_t in[16], uint8_t out[16]) {
    uint32_t s[4], t[4];
    const uint32_t *rk = a->rk;
    for (int i = 0; i < 4; i++) s[i] = load32(in + 4 * i) ^ rk[i];
    for (int r = 1; r < a->rounds; r++) {
        rk += 4;
        for (int i = 0; i < 4; i++)
            t[i] = table[0][s[i] >> 24] ^ table[1][s[(i + 1) & 3] >> 16 & 255] ^ table[2][s[(i + 2) & 3] >> 8 & 255]
                 ^ table[3][s[(i + 3) & 3] & 255] ^ rk[i];
        memcpy(s, t, sizeof s);
    }
    rk += 4;
    for (int i = 0; i < 4; i++)
        store32(out + 4 * i, ((uint32_t)sbox[s[i] >> 24] << 24 | sbox[s[(i + 1) & 3] >> 16 & 255] << 16
                              | sbox[s[(i + 2) & 3] >> 8 & 255] << 8 | sbox[s[(i + 3) & 3] & 255]) ^ rk[i]);
}

/* The counter is the last 32 bits (GCM) or, with wide, the whole block (the engine's CTR mode). */
static void ctr(const struct aes *a, uint8_t counter[16], const uint8_t *in, uint8_t *out, size_t n, int wide) {
    uint8_t key[16];
    while (n) {
        size_t take = n < 16 ? n : 16;
        aes_block(a, counter, key);
        for (size_t i = 0; i < take; i++) out[i] = in[i] ^ key[i];
        for (int i = 15; i >= (wide ? 0 : 12) && ++counter[i] == 0; i--) {}
        in += take, out += take, n -= take;
    }
}

struct ghash { uint64_t hi[16], lo[16], x, y; };

static void ghash_key(struct ghash *g, const uint8_t h[16]) {
    uint64_t hi = load64(h), lo = load64(h + 8);
    memset(g, 0, sizeof *g);
    for (int i = 8; i; i >>= 1) {
        g->hi[i] = hi, g->lo[i] = lo;
        uint64_t carry = lo & 1 ? UINT64_C(0xe1) << 56 : 0;
        lo = hi << 63 | lo >> 1, hi = hi >> 1 ^ carry;
    }
    for (int i = 2; i < 16; i <<= 1)
        for (int j = 1; j < i; j++) g->hi[i + j] = g->hi[i] ^ g->hi[j], g->lo[i + j] = g->lo[i] ^ g->lo[j];
}

static void ghash_block(struct ghash *g, const uint8_t b[16]) {
    static const uint16_t reduce[16] = {0x0000, 0x1c20, 0x3840, 0x2460, 0x7080, 0x6ca0, 0x48c0, 0x54e0,
                                        0xe100, 0xfd20, 0xd940, 0xc560, 0x9180, 0x8da0, 0xa9c0, 0xb5e0};
    uint64_t x = g->x ^ load64(b), y = g->y ^ load64(b + 8), hi = 0, lo = 0;
    for (int i = 0; i < 32; i++) {
        int nibble = (i < 16 ? y >> 4 * i : x >> 4 * (i - 16)) & 15;
        if (i) {
            int out = lo & 15;
            lo = hi << 60 | lo >> 4, hi = hi >> 4 ^ (uint64_t)reduce[out] << 48;
        }
        hi ^= g->hi[nibble], lo ^= g->lo[nibble];
    }
    g->x = hi, g->y = lo;
}

static void ghash_data(struct ghash *g, const uint8_t *p, size_t n) {
    for (; n >= 16; p += 16, n -= 16) ghash_block(g, p);
    if (n) {
        uint8_t last[16] = {0};
        memcpy(last, p, n);
        ghash_block(g, last);
    }
}

static void sha1_block(uint32_t h[5], const uint8_t *p) {
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
        w[i] = i < 16 ? load32(p + 4 * i) : ror(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 31);
        uint32_t f = i < 20 ? ((b & c) | (~b & d)) + 0x5a827999 : i < 40 ? (b ^ c ^ d) + 0x6ed9eba1
                   : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdc : (b ^ c ^ d) + 0xca62c1d6;
        uint32_t t = ror(a, 27) + f + e + w[i];
        e = d, d = c, c = ror(b, 2), b = a, a = t;
    }
    h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
}

#define PTR(value) ((void *)(uintptr_t)(value))

static int run(struct hwcrypto_request *r) {
    struct aes a;
    if (r->algorithm != HWCRYPTO_ALG_AES || r->mode != HWCRYPTO_MODE_CTR || !r->length || r->length % 16 ||
        r->length > 65536 || r->output_length < r->length || aes_key(&a, r->key, r->key_length)) return EINVAL;
    ctr(&a, r->iv, PTR(r->input), PTR(r->output), r->length, 1);
    r->output_length = r->length;
    return 0;
}

static int gcm_batch(struct hwcrypto_gcm_batch_request *r) {
    struct aes a;
    struct ghash key;
    struct hwcrypto_gcm_batch_record *records = PTR(r->records);
    size_t room = 0;
    if (!r->count || r->count > HWCRYPTO_GCM_BATCH_MAX || aes_key(&a, r->key, r->key_length)) return EINVAL;
    for (uint32_t i = 0; i < r->count; i++) {
        if (!records[i].length || records[i].length > HWCRYPTO_MAX || records[i].aad_length > 16) return EINVAL;
        room += ((records[i].length + 15) & ~15u) + 16;
    }
    if (room > HWCRYPTO_GCM_BATCH_BYTES) return EINVAL;
    ghash_key(&key, r->h);
    for (uint32_t i = 0; i < r->count; i++) {
        struct ghash g = key;
        uint8_t *data = PTR(records[i].data), counter[16], lengths[16] = {0}, mask[16];
        memcpy(counter, records[i].j0, 16);
        aes_block(&a, counter, mask);
        for (int k = 15; k >= 12 && ++counter[k] == 0; k--) {}
        ctr(&a, counter, data, data, records[i].length, 0);
        ghash_data(&g, records[i].aad, records[i].aad_length);
        ghash_data(&g, data, records[i].length);
        store32(lengths + 4, records[i].aad_length * 8);
        store32(lengths + 12, records[i].length * 8);
        ghash_block(&g, lengths);
        uint8_t *tag = data + records[i].length;
        store32(tag, g.x >> 32), store32(tag + 4, g.x), store32(tag + 8, g.y >> 32), store32(tag + 12, g.y);
        for (int k = 0; k < 16; k++) tag[k] ^= mask[k];
    }
    return 0;
}

static int ctr_sha1(struct hwcrypto_ctr_sha1_request *r) {
    struct aes a;
    struct hwcrypto_ctr_sha1_packet *packets = PTR(r->packets);
    if (!r->count || r->count > HWCRYPTO_CTR_SHA1_MAX) return EINVAL;
    aes_key(&a, r->key, 16);
    for (uint32_t i = 0; i < r->count; i++) {
        struct hwcrypto_ctr_sha1_packet *p = &packets[i];
        uint8_t *data = PTR(p->data), counter[16];
        uint32_t h[5];
        if (!p->length || p->length % 64 || p->length > HWCRYPTO_MAX || !p->crypt_length || p->crypt_length % 16 ||
            p->crypt_offset % 4 || p->crypt_offset > p->length || p->crypt_length > p->length - p->crypt_offset) return EINVAL;
        memcpy(counter, p->iv, 16);
        ctr(&a, counter, data + p->crypt_offset, data + p->crypt_offset, p->crypt_length, 1);
        for (int k = 0; k < 5; k++) h[k] = load32(r->state + 4 * k);
        for (uint32_t at = 0; at < p->length; at += 64) sha1_block(h, data + at);
        for (int k = 0; k < 5; k++) store32(p->state + 4 * k, h[k]);
    }
    return 0;
}

static int is_ours(int fd) { return fd >= 0 && fd < 1024 && ours[fd / 64] >> fd % 64 & 1; }

int open(const char *path, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT || (flags & O_TMPFILE) == O_TMPFILE) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, mode_t);
        va_end(ap);
    }
    if (strcmp(path, "/dev/nanokvm-hwcrypto")) {
        long fd = syscall(SYS_openat, AT_FDCWD, path, flags | O_LARGEFILE, mode);
        return fd;
    }
    pthread_once(&once, make_tables);
    int fd = eventfd(0, flags & O_CLOEXEC ? EFD_CLOEXEC : 0);
    if (fd >= 1024) {
        close(fd);
        errno = EMFILE;
        return -1;
    }
    if (fd >= 0) ours[fd / 64] |= UINT64_C(1) << fd % 64;
    return fd;
}

int close(int fd) {
    if (is_ours(fd)) ours[fd / 64] &= ~(UINT64_C(1) << fd % 64);
    /* Not closed twice after a signal: Linux has released the descriptor. */
    long r = syscall(SYS_close, fd);
    return r && errno == EINTR ? 0 : r;
}

int ioctl(int fd, int request, ...) {
    va_list ap;
    va_start(ap, request);
    void *arg = va_arg(ap, void *);
    va_end(ap);
    if (!is_ours(fd)) return syscall(SYS_ioctl, fd, (unsigned long)(unsigned)request, arg);
    int error = EINVAL;
    if ((unsigned)request == (unsigned)HWCRYPTO_RUN) error = run(arg);
    else if ((unsigned)request == (unsigned)HWCRYPTO_GCM_BATCH) error = gcm_batch(arg);
    else if ((unsigned)request == (unsigned)HWCRYPTO_CTR_SHA1) error = ctr_sha1(arg);
    if (!error) return 0;
    errno = error;
    return -1;
}
