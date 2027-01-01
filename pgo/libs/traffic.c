// Local training traffic. The driver itself is compiled without counters.
#include <openssl/err.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Failed: %s\n", #expr); \
    ERR_print_errors_fp(stderr); exit(1); } } while (0)

static void handshake(SSL *peer)
{
    int rc = SSL_do_handshake(peer);
    if (rc != 1) {
        int error = SSL_get_error(peer, rc);
        CHECK(error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE);
    }
}

static void transfer(SSL *from, SSL *to, const unsigned char *data, int size)
{
    unsigned char received[16384];
    CHECK(SSL_write(from, data, size) == size);
    CHECK(SSL_read(to, received, sizeof received) == size);
    CHECK(memcmp(data, received, size) == 0);
}

static void session(SSL_CTX *ctx, const char *suite)
{
    SSL *client = SSL_new(ctx), *server = SSL_new(ctx);
    BIO *a, *b;
    CHECK(client && server && BIO_new_bio_pair(&a, 0, &b, 0));
    SSL_set_bio(client, a, a);
    SSL_set_bio(server, b, b);
    SSL_set_connect_state(client);
    SSL_set_accept_state(server);
    CHECK(SSL_set_ciphersuites(client, suite));
    for (int i = 0; i < 16 && !(SSL_is_init_finished(client) && SSL_is_init_finished(server)); ++i) {
        handshake(client);
        handshake(server);
    }
    CHECK(SSL_is_init_finished(client) && SSL_is_init_finished(server));
    CHECK(strcmp(SSL_get_cipher_name(client), suite) == 0);

    unsigned char frame[16384], packed[17000], restored[sizeof frame];
    CHECK(RAND_bytes(frame, sizeof frame) == 1);
    for (int i = 0; i < 64; ++i) {
        char event[128];
        int n = snprintf(event, sizeof event, "{\"x\":%d,\"y\":%d}", i * 17, i * 9);
        CHECK(n > 0 && (size_t)n < sizeof event);
        transfer(client, server, (unsigned char *)event, n);
        transfer(server, client, frame, sizeof frame);
        // Mix incompressible blocks with repeated text.
        memcpy(frame + i * 256, event, n);
        memset(frame + i * 256 + n, ' ', 256 - n);
        uLongf len = sizeof packed, size = sizeof restored;
        CHECK(compress2(packed, &len, frame, sizeof frame, i % 2 ? 1 : 6) == Z_OK);
        CHECK(uncompress(restored, &size, packed, len) == Z_OK);
        CHECK(size == sizeof frame && memcmp(frame, restored, size) == 0);
    }
    SSL_free(client);
    SSL_free(server);
}

// Numbers printed and read back, and a whole compressible file, as configuration, logs and packages are.
static void text(void)
{
    static unsigned char plain[1 << 20], packed[1 << 20], restored[1 << 20];
    size_t used = 0;
    for (int i = 0; used + 128 < sizeof plain; ++i) {
        char line[128], word[16];
        double value = i / 7.0, back;
        unsigned long hex;
        int number;
        int n = snprintf(line, sizeof line, "%d %s %lx %.3f\n", i, i % 3 ? "move" : "click", i * 31UL, value);
        CHECK(n > 0 && (size_t)n < sizeof line);
        if (i < 4096) {
            CHECK(sscanf(line, "%d %15s %lx %lf", &number, word, &hex, &back) == 4);
            CHECK(number == i && hex == (unsigned long)i * 31 && back > value - 0.001 && back < value + 0.001);
            CHECK(strtol(line, NULL, 10) == i && strtoul(line, NULL, 10) == (unsigned long)i);
        }
        memcpy(plain + used, line, n);
        used += n;
    }
    static const int levels[] = { 1, 6 };
    for (int i = 0; i < 2; ++i) {
        uLongf len = sizeof packed, size = sizeof restored;
        CHECK(compress2(packed, &len, plain, used, levels[i]) == Z_OK);
        for (int k = 0; k < 4; ++k) {
            size = sizeof restored;
            CHECK(uncompress(restored, &size, packed, len) == Z_OK && size == used);
        }
        CHECK(memcmp(plain, restored, used) == 0 && crc32(0, plain, used) == crc32(0, restored, used));
    }
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "text") == 0) {
        text();
        return 0;
    }
    SSL_CTX *ctx = SSL_CTX_new(TLS_method());
    CHECK(argc == 3 && ctx && SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION));
    CHECK(SSL_CTX_use_certificate_file(ctx, argv[1], SSL_FILETYPE_PEM));
    CHECK(SSL_CTX_use_PrivateKey_file(ctx, argv[2], SSL_FILETYPE_PEM));
    session(ctx, "TLS_AES_128_GCM_SHA256");
    session(ctx, "TLS_CHACHA20_POLY1305_SHA256");
    SSL_CTX_free(ctx);
    return 0;
}
