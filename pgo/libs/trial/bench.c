// bench NAME N: fixed work through the shared libraries; prints NAME, CPU microseconds, peak RSS in kB.
#include <openssl/evp.h>
#include <openssl/err.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <zlib.h>
#define CHECK(e) do { if (!(e)) { fprintf(stderr, "Failed: %s\n", #e); ERR_print_errors_fp(stderr); exit(1); } } while (0)
static unsigned char buf[1 << 20], out[1 << 20 | 4096];
static long us(void) { struct timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return t.tv_sec * 1000000L + t.tv_nsec / 1000; }
static EVP_PKEY *key; static X509 *crt;
static void identity(int rsa)
{
    key = rsa ? EVP_RSA_gen(2048) : EVP_EC_gen("P-256"); crt = X509_new(); CHECK(key && crt);
    ASN1_INTEGER_set(X509_get_serialNumber(crt), 1); X509_gmtime_adj(X509_getm_notBefore(crt), 0); X509_gmtime_adj(X509_getm_notAfter(crt), 86400);
    X509_set_pubkey(crt, key); X509_NAME_add_entry_by_txt(X509_get_subject_name(crt), "CN", MBSTRING_ASC, (const unsigned char *)"localhost", -1, -1, 0);
    X509_set_issuer_name(crt, X509_get_subject_name(crt)); CHECK(X509_sign(crt, key, EVP_sha256()));
}
static void tls(int ver, const char *suite, int handshakes, int records, int size)
{
    SSL_CTX *ctx = SSL_CTX_new(TLS_method()); CHECK(ctx && SSL_CTX_use_certificate(ctx, crt) && SSL_CTX_use_PrivateKey(ctx, key));
    SSL_CTX_set_min_proto_version(ctx, ver); SSL_CTX_set_max_proto_version(ctx, ver);
    if (suite) CHECK(ver == TLS1_3_VERSION ? SSL_CTX_set_ciphersuites(ctx, suite) : SSL_CTX_set_cipher_list(ctx, suite));
    for (int h = 0; h < handshakes; h++) {
        SSL *c = SSL_new(ctx), *s = SSL_new(ctx); BIO *a, *b; CHECK(c && s && BIO_new_bio_pair(&a, 40000, &b, 40000));
        SSL_set_bio(c, a, a); SSL_set_bio(s, b, b); SSL_set_connect_state(c); SSL_set_accept_state(s);
        for (int i = 0; i < 20 && !(SSL_is_init_finished(c) && SSL_is_init_finished(s)); i++) { SSL_do_handshake(c); SSL_do_handshake(s); }
        CHECK(SSL_is_init_finished(c) && SSL_is_init_finished(s)); ERR_clear_error();
        for (int i = 0; i < records; i++) { CHECK(SSL_write(s, buf, size) == size); int n = 0, r; while (n < size) { CHECK((r = SSL_read(c, out + n, size - n)) > 0); n += r; } CHECK(!memcmp(out, buf, size)); }
        SSL_free(c); SSL_free(s);
    }
    SSL_CTX_free(ctx);
}
static void digest(const EVP_MD *md, int n) { unsigned char d[64]; for (int i = 0; i < n; i++) CHECK(EVP_Digest(buf, sizeof buf, d, NULL, md, NULL)); }
static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
int main(int argc, char **argv)
{
    CHECK(argc == 3); const char *w = argv[1]; int n = atoi(argv[2]); CHECK(RAND_bytes(buf, sizeof buf) == 1);
    int text = !strncmp(w, "zlib", 4);
    if (text) for (size_t i = 0, k = 0; i + 80 < sizeof buf; k++) i += snprintf((char *)buf + i, 80, "%zu: event x=%zu y=%zu state=%s ", k, k * 7919 % 1920, k * 104729 % 1080, k % 3 ? "move" : "click");
    if (strstr(w, "rsa")) identity(1); else if (strstr(w, "tls") || strstr(w, "ec")) identity(0);
    long t = us();
    if (!strcmp(w, "tls13-gcm")) tls(TLS1_3_VERSION, "TLS_AES_128_GCM_SHA256", 1, n, 16384);
    else if (!strcmp(w, "tls13-chacha")) tls(TLS1_3_VERSION, "TLS_CHACHA20_POLY1305_SHA256", 1, n, 16384);
    else if (!strcmp(w, "tls13-small")) tls(TLS1_3_VERSION, "TLS_AES_128_GCM_SHA256", 1, n, 64);
    else if (!strcmp(w, "tls12-gcm")) tls(TLS1_2_VERSION, "ECDHE-ECDSA-AES256-GCM-SHA384", 1, n, 16384);
    else if (!strcmp(w, "hs13-ec")) tls(TLS1_3_VERSION, NULL, n, 0, 0);
    else if (!strcmp(w, "hs13-rsa")) tls(TLS1_3_VERSION, NULL, n, 0, 0);
    else if (!strcmp(w, "hs12-rsa")) tls(TLS1_2_VERSION, "ECDHE-RSA-AES128-GCM-SHA256", n, 0, 0);
    else if (!strcmp(w, "sha256")) digest(EVP_sha256(), n);
    else if (!strcmp(w, "sha1")) digest(EVP_sha1(), n);
    else if (!strcmp(w, "sha512")) digest(EVP_sha512(), n);
    else if (!strcmp(w, "zlib1") || !strcmp(w, "zlib6") || !strcmp(w, "zlib9")) { for (int i = 0; i < n; i++) { uLongf l = sizeof out; CHECK(compress2(out, &l, buf, sizeof buf, w[4] - '0') == Z_OK); } }
    else if (!strcmp(w, "zlib-in")) { static unsigned char p[1 << 20]; uLongf l = sizeof p; CHECK(compress2(p, &l, buf, sizeof buf, 6) == Z_OK); t = us(); for (int i = 0; i < n; i++) { uLongf m = sizeof out; CHECK(uncompress(out, &m, p, l) == Z_OK && m == sizeof buf); } }
    else if (!strcmp(w, "crc32")) { uLong c = 0; for (int i = 0; i < n; i++) c = crc32(c, buf, sizeof buf); CHECK(c); }
    else if (!strcmp(w, "malloc")) { void *p[512] = { 0 }; unsigned r = 1; for (int i = 0; i < n; i++) { r = r * 1103515245 + 12345; int k = r >> 16 & 511; free(p[k]); CHECK(p[k] = malloc(16 + (r >> 8 & 1023))); } }
    else if (!strcmp(w, "stdio")) { FILE *f = tmpfile(); CHECK(f); char l[128]; for (int i = 0; i < n; i++) fprintf(f, "%d %s %lx %.3f\n", i, "line", i * 31L, i / 7.0); rewind(f); long s = 0; double d; char q[16]; unsigned long x; int y; while (fgets(l, sizeof l, f)) { CHECK(sscanf(l, "%d %15s %lx %lf", &y, q, &x, &d) == 4); s += y; } CHECK(s > 0); }
    else if (!strcmp(w, "strings")) { char **v = malloc(n * sizeof *v); CHECK(v); for (int i = 0; i < n; i++) { char b[32]; snprintf(b, sizeof b, "k%u", i * 2654435761u); v[i] = strdup(b); } qsort(v, n, sizeof *v, cmp); long s = 0; for (int i = 0; i < n; i++) { s += strlen(v[i]) + strtoul(v[i] + 1, NULL, 10) % 7 + (strchr(v[i], '9') != 0); } CHECK(s); }
    else CHECK(!"unknown");
    t = us() - t; struct rusage u; getrusage(RUSAGE_SELF, &u); printf("%s %ld %ld\n", w, t, u.ru_maxrss); return 0;
}
