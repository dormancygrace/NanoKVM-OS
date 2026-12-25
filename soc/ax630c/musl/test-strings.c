/*
 * The string functions of the C library against bytewise copies of their definitions: every alignment and length, with
 * the buffers next to inaccessible pages, so that an access past an end is a fault. build-musl.sh runs it with the
 * library it has built.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define SPAN 320 /* the longest string and its alignment */
#define LONG 192

static size_t page;
static unsigned long checks;

/* The compiler must neither fold the calls nor make the references calls of the functions they check. */
#define REFERENCE static __attribute__((noinline, optnone))

static void fail(const char *name, size_t align, size_t n)
{
	fprintf(stderr, "%s: wrong at alignment %zu, length %zu\n", name, align, n);
	exit(1);
}
#define CHECK(name, ok) do { checks++; if (!(ok)) fail(name, a, n); } while (0)

/* SIZE bytes (whole pages) between two inaccessible pages. */
static unsigned char *guarded(size_t size)
{
	unsigned char *p = mmap(0, size + 2 * page, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

	if (p == MAP_FAILED || mprotect(p + page, size, PROT_READ | PROT_WRITE)) {
		perror("mmap");
		exit(1);
	}
	return p + page;
}

REFERENCE int sign(int v) { return (v > 0) - (v < 0); }
REFERENCE void fill(unsigned char *p, int c, size_t n) { while (n--) *p++ = c; }
REFERENCE int all(const unsigned char *p, int c, size_t n)
{
	while (n--) if (*p++ != c) return 0;
	return 1;
}
REFERENCE int same(const unsigned char *x, const unsigned char *y, size_t n)
{
	while (n--) if (*x++ != *y++) return 0;
	return 1;
}
REFERENCE void pattern(unsigned char *p, size_t n, unsigned seed)
{
	for (size_t i = 0; i < n; i++) p[i] = 1 + (i * 37 + seed) % 250;
}

/* One buffer: n bytes at s, then a terminator, which is the last accessible byte if `end`. */
static void scan(unsigned char *s, size_t a, size_t n)
{
	volatile int wide = 256; /* the functions convert the character */
	char *t = (char *)s;

	fill(s, 'a', n);
	s[n] = 0;
	CHECK("strlen", strlen(t) == n);
	CHECK("strnlen", strnlen(t, n) == n && strnlen(t, n + 1) == n && strnlen(t, -1) == n && strnlen(t, n / 2) == n / 2);
	CHECK("memchr", !memchr(s, 'b', n + 1) && memchr(s, 0, n + 1) == s + n && !memchr(s, 0, n));
	CHECK("memchr", memchr(s, 0, -1) == s + n);
	CHECK("memrchr", !memrchr(s, 'b', n + 1) && memrchr(s, 0, n + 1) == s + n && !memrchr(s, 0, n));
	CHECK("memrchr", memrchr(s, 'a', n + 1) == (n ? s + n - 1 : 0));
	CHECK("strchr", !strchr(t, 'b') && strchr(t, 0) == t + n && strchr(t, 'a' + wide) == (n ? t : 0));
	CHECK("strchrnul", strchrnul(t, 'b') == t + n && strchrnul(t, 0) == t + n);
	CHECK("strrchr", !strrchr(t, 'b') && strrchr(t, 0) == t + n && strrchr(t, 'a' + wide) == (n ? t + n - 1 : 0));
	for (size_t i = 0; i < n; i++) {
		/* The first and the last of two matches, and the values next to the one looked for. */
		size_t j = i + (n - i) / 2;

		if (i) s[i - 1] = 'b' - 1;
		s[i] = 'b';
		if (i + 1 < n) s[i + 1] = 'b' + 1;
		s[j] = 'b';
		CHECK("memchr", memchr(s, 'b' + wide, n) == s + i && !memchr(s, 'b', i));
		CHECK("memrchr", memrchr(s, 'b' + wide, n) == s + j);
		CHECK("strchr", strchr(t, 'b') == t + i);
		CHECK("strchrnul", strchrnul(t, 'b') == t + i);
		CHECK("strrchr", strrchr(t, 'b') == t + j);
		if (i) s[i - 1] = 'a';
		s[i] = s[j] = 'a';
		if (i + 1 < n) s[i + 1] = 'a';
	}
}

/* Two equal strings of n bytes, then with one byte changed. */
static void compare(unsigned char *x, unsigned char *y, size_t a, size_t n)
{
	char *s = (char *)x, *t = (char *)y;

	pattern(x, n, 3);
	pattern(y, n, 3);
	x[n] = y[n] = 0;
	CHECK("memcmp", !memcmp(x, y, n + 1) && !bcmp(x, y, n + 1));
	CHECK("strcmp", !strcmp(s, t));
	CHECK("strncmp", !strncmp(s, t, n) && !strncmp(s, t, n + 1) && !strncmp(s, t, -1));
	for (size_t i = 0; i < n; i += 1 + i / 24) {
		static const unsigned char other[] = {0, 1, 127, 128, 255};
		unsigned char old = y[i];

		for (size_t k = 0; k < sizeof other; k++) {
			int want = sign(old - other[k]);

			if (!want) continue;
			y[i] = other[k];
			/* What follows the difference must not count. */
			if (i + 1 < n) y[i + 1] ^= 0x80;
			CHECK("memcmp", sign(memcmp(x, y, n)) == want && sign(memcmp(y, x, n)) == -want && !memcmp(x, y, i));
			CHECK("strcmp", sign(strcmp(s, t)) == want && sign(strcmp(t, s)) == -want);
			CHECK("strncmp", sign(strncmp(s, t, n)) == want && !strncmp(s, t, i) &&
				sign(strncmp(t, s, i + 1)) == -want);
			if (i + 1 < n) y[i + 1] ^= 0x80;
		}
		y[i] = old;
	}
}

/* Copies of n bytes from s to d, whose surroundings (SIZE bytes at area) must stay. */
static void copy(unsigned char *area, size_t size, unsigned char *d, unsigned char *s, size_t a, size_t n)
{
	size_t before = d - area, after = size - before - n;

	pattern(s, n, 5);
	fill(area, 0xee, size);
	CHECK("memmove", memmove(d, s, n) == d && same(d, s, n) && all(area, 0xee, before) && all(d + n, 0xee, after));
	fill(area, 0xee, size);
	CHECK("memcpy", memcpy(d, s, n) == d && same(d, s, n) && all(area, 0xee, before) && all(d + n, 0xee, after));
	if (!n) return;
	s[n - 1] = 0;
	fill(area, 0xee, size);
	CHECK("strcpy", strcpy((char *)d, (char *)s) == (char *)d && same(d, s, n) && all(area, 0xee, before) &&
		all(d + n, 0xee, after));
	fill(area, 0xee, size);
	CHECK("stpcpy", stpcpy((char *)d, (char *)s) == (char *)d + n - 1 && same(d, s, n) && all(area, 0xee, before) &&
		all(d + n, 0xee, after));
}

/* memmove of n bytes from offset `from` to offset `to` of the page p. */
static void overlap(unsigned char *p, unsigned char *want, size_t from, size_t to, size_t n)
{
	size_t a = to;

	pattern(p, 2 * SPAN, 7);
	pattern(want, 2 * SPAN, 7);
	for (size_t i = 0; i < n; i++) want[to + i] = 1 + ((from + i) * 37 + 7) % 250;
	CHECK("memmove", memmove(p + to, p + from, n) == p + to && same(p, want, 2 * SPAN));
}

int main(void)
{
	page = sysconf(_SC_PAGESIZE);
	unsigned char *x = guarded(page), *y = guarded(page), *xe = x + page, *ye = y + page;
	static unsigned char want[2 * SPAN];

	for (size_t n = 0; n <= LONG; n++) {
		/* Ending at the page's end, which is every alignment as n grows, and starting at its beginning. */
		scan(xe - n - 1, (page - n - 1) % 64, n);
		scan(x, 0, n);
		compare(xe - n - 1, ye - n - 1, (page - n - 1) % 64, n);
		for (size_t a = 0; a < 16; a++) {
			scan(x + a, a, n);
			/* Both alignments differ, and one side ends at its page's end. */
			compare(x + a, ye - n - 1, a, n);
			compare(xe - n - 1, y + a, a, n);
			copy(ye - SPAN, SPAN, ye - n, x + a, a, n);
			copy(y, SPAN, y + a, xe - n, a, n);
		}
	}
	/* A string that ends before the limit, at the end of the page. */
	for (size_t n = 0; n <= 64; n++) {
		size_t a = (page - n - 1) % 64;
		char *s = (char *)xe - n - 1, *t = (char *)ye - n - 1;

		pattern((unsigned char *)s, n, 1);
		pattern((unsigned char *)t, n, 1);
		s[n] = t[n] = 0;
		for (size_t more = 0; more <= 300; more += 7)
			CHECK("strncmp", !strncmp(s, t, n + 1 + more) && strnlen(s, n + 1 + more) == n);
	}
	for (size_t n = 0; n <= 300; n += n < 140 ? 1 : 13)
		for (size_t from = 0; from <= 260; from += from < 36 ? 1 : 17)
			for (size_t to = 0; to <= 260; to += to < 36 ? 1 : 19)
				overlap(x, want, from, to, n);
	printf("%lu checks of the string functions passed\n", checks);
}
