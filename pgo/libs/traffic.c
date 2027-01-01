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

int main(int argc, char **argv)
{
    SSL_CTX *ctx = SSL_CTX_new(TLS_method());
    CHECK(argc == 3 && ctx && SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION));
    CHECK(SSL_CTX_use_certificate_file(ctx, argv[1], SSL_FILETYPE_PEM));
    CHECK(SSL_CTX_use_PrivateKey_file(ctx, argv[2], SSL_FILETYPE_PEM));
    session(ctx, "TLS_AES_128_GCM_SHA256");
    session(ctx, "TLS_CHACHA20_POLY1305_SHA256");
    SSL_CTX_free(ctx);
    return 0;
}
