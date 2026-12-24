/*
 * Put the EIP-130 firmware of this device back into an update's OP-TEE image.
 *
 *   nkos-optee TEMPLATE SPL OUT
 *
 * The update carries the image without the firmware, as the installers do
 * (../tools/slot-optee.py): the offset of the firmware, two SHA-256 sums, the
 * signed header and the unpacked payload. The firmware lies in the first
 * stage, SPL. This fills it in and packs the payload with the encoder of
 * ../tools/axpack.py, step for step: the signed sum covers the packed bytes.
 * The caller compares OUT with the second SHA-256 sum of the template.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FW_SIZE		78528u
#define SPL_FW		0xcc00
#define TEMPLATE_HDR	(4 + 32 + 32)
#define IMAGE_HDR	1024u
#define MAX_RAW		(4u << 20)

#define LITS		512
#define DISTS		24
#define MINM		3
#define MAXM		258
#define MAXDIST		4095
#define CHAIN		24

struct token { uint16_t len, dist; };	/* len 0: dist is a literal */
struct code { uint32_t bits; int len; };
struct leaf { uint64_t weight; uint16_t count[LITS + 1]; };
struct out { uint8_t *p; size_t n; uint64_t acc; int bits; };

static const uint16_t dist_base[DISTS] = {
	1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385,
	513, 769, 1025, 1537, 2049, 3073,
};

static void die(const char *what)
{
	fprintf(stderr, "nkos-optee: %s\n", what);
	exit(1);
}

static void *alloc(size_t n)
{
	void *p = calloc(1, n);

	if (!p)
		die("out of memory");
	return p;
}

static int dist_symbol(unsigned d)
{
	int s = DISTS - 1;

	while (dist_base[s] > d)
		s--;
	return s;
}

static int dist_extra(int s)
{
	return s < 4 ? 0 : s / 2 - 1;
}

static uint32_t crc32(const uint8_t *p, size_t n)
{
	uint32_t c = ~0u;

	while (n--) {
		c ^= (uint32_t)*p++ << 24;
		for (int i = 0; i < 8; i++)
			c = c << 1 ^ (c >> 31 ? 0x04c11db7 : 0);
	}
	return c;
}

static uint8_t crc8(const uint8_t *p, size_t n)
{
	uint8_t c = 0;

	while (n--) {
		c ^= *p++;
		for (int i = 0; i < 8; i++)
			c = (uint8_t)(c << 1 ^ (c & 0x80 ? 0x07 : 0));
	}
	return c;
}

static void put(struct out *o, uint32_t v, int n)
{
	o->acc = o->acc << n | v;
	o->bits += n;
	while (o->bits >= 8) {
		o->bits -= 8;
		o->p[o->n++] = (uint8_t)(o->acc >> o->bits);
	}
}

static void flush(struct out *o, unsigned align)
{
	if (o->bits)
		put(o, 0, 8 - o->bits);
	while (o->n % align)
		o->p[o->n++] = 0;
}

static void le32(uint8_t *p, uint32_t v)
{
	for (int i = 0; i < 4; i++)
		p[i] = (uint8_t)(v >> 8 * i);
}

static size_t lz77(const uint8_t *d, int n, struct token *t)
{
	int *head = alloc(sizeof(int) << 24), *prev = alloc(sizeof(int) * (size_t)n);
	size_t count = 0;

	/* Positions are kept plus one: 0 is none. */
	for (int i = 0; i < n;) {
		int best = 0, dist = 0, step = 1;

		if (i + 2 < n) {
			int lim = n - i < MAXM ? n - i : MAXM;
			int c = head[d[i] | d[i + 1] << 8 | d[i + 2] << 16];

			for (int s = CHAIN; c && i - (c - 1) <= MAXDIST && s; s--) {
				int l = 0;

				while (l < lim && d[c - 1 + l] == d[i + l])
					l++;
				if (l > best) {
					best = l;
					dist = i - (c - 1);
					if (l == lim)
						break;
				}
				c = prev[c - 1];
			}
		}
		if (best >= MINM) {
			t[count++] = (struct token){ (uint16_t)best, (uint16_t)dist };
			step = best;
		} else {
			t[count++] = (struct token){ 0, d[i] };
		}
		for (; step--; i++) {
			if (i + 2 < n) {
				int *h = &head[d[i] | d[i + 1] << 8 | d[i + 2] << 16];

				prev[i] = *h;
				*h = i + 1;
			}
		}
	}
	free(head);
	free(prev);
	return count;
}

/*
 * Package-merge with one spare leaf, symbol 0 here, that keeps the all-ones
 * code free. Fills the entries of the table and the codes; returns the number
 * of symbols in list, in code order.
 */
static int huffman(const uint32_t *freq, int symbols, int maxlen,
		   uint32_t (*entry)[2], int *list, struct code *codes)
{
	struct leaf *orig = alloc(sizeof(*orig) * (size_t)(symbols + 1));
	struct leaf *cur = alloc(sizeof(*cur) * (size_t)(2 * symbols + 2));
	struct leaf *next = alloc(sizeof(*next) * (size_t)(2 * symbols + 2));
	int length[LITS + 1] = { 0 }, n = 0, m, used = 0;
	uint32_t lim = 0;

	/* By weight, then by symbol; the spare one is first among equals. */
	for (int s = 0; s <= symbols; s++) {
		uint32_t f = s ? freq[s - 1] : 1;
		int i = n;

		if (!f)
			continue;
		for (; i && orig[i - 1].weight > f; i--)
			orig[i] = orig[i - 1];
		memset(&orig[i], 0, sizeof(*orig));
		orig[i].weight = f;
		orig[i].count[s] = 1;
		n++;
	}
	memcpy(cur, orig, sizeof(*cur) * (size_t)n);
	m = n;
	for (int round = 1; round < maxlen; round++) {
		int i = 0, j = 0, k = 0;
		struct leaf *swap;

		for (; i < n || j + 1 < m; k++) {
			uint64_t w = j + 1 < m ? cur[j].weight + cur[j + 1].weight : 0;

			if (j + 1 >= m || (i < n && orig[i].weight <= w)) {
				next[k] = orig[i++];
				continue;
			}
			next[k] = cur[j];
			next[k].weight = w;
			for (int s = 0; s <= symbols; s++)
				next[k].count[s] += cur[j + 1].count[s];
			j += 2;
		}
		swap = cur;
		cur = next;
		next = swap;
		m = k;
	}
	for (int i = 0; i < 2 * n - 2; i++)
		for (int s = 0; s <= symbols; s++)
			length[s] += cur[i].count[s];
	for (int l = 0; l <= maxlen; l++) {
		lim *= 2;
		for (int s = 0; s < symbols; s++) {
			if (!l || length[s + 1] != l)
				continue;
			codes[s] = (struct code){ lim++, l };
			list[used++] = s;
		}
		entry[l][0] = lim;
		entry[l][1] = (uint32_t)used;
	}
	free(orig);
	free(cur);
	free(next);
	return used;
}

/* The unused slots of a symbol list hold the first symbol without a code. */
static void put_list(struct out *o, const int *list, int used, int slots,
		     const struct code *codes, int bits)
{
	int fill = 0;

	while (used < slots && codes[fill].len)
		fill++;
	for (int i = 0; i < slots; i++)
		put(o, (uint32_t)(i < used ? list[i] : fill), bits);
}

static size_t pack(const uint8_t *raw, uint32_t size, uint8_t *dst)
{
	struct token *t = alloc(sizeof(*t) * (size + 1));
	uint32_t lfreq[LITS] = { 0 }, dfreq[DISTS] = { 0 }, entry[22][2];
	struct code lcode[LITS] = { 0 }, dcode[DISTS] = { 0 };
	struct out table = { .p = dst + 32 }, data = { .p = dst + 32 + 720 };
	size_t n = lz77(raw, (int)size, t);
	int list[LITS], used, matches = 0;

	t[n++] = (struct token){ 3, 4096 };	/* the end of the stream */
	for (size_t i = 0; i < n; i++) {
		lfreq[t[i].len ? t[i].len - MINM + 256 : t[i].dist]++;
		if (t[i].len) {
			dfreq[dist_symbol(t[i].dist)]++;
			matches++;
		}
	}
	if (!matches)
		die("nothing to pack");
	used = huffman(lfreq, LITS, 21, entry, list, lcode);
	for (int i = 0; i < 22; i++)
		put(&table, entry[i][0] << 10 | entry[i][1], 32);
	put_list(&table, list, used, LITS, lcode, 9);
	used = huffman(dfreq, DISTS, 14, entry, list, dcode);
	for (int i = 0; i < 15; i++)
		put(&table, entry[i][0] << 6 | entry[i][1], 20);
	put(&table, (uint32_t)(n - 1) / 4096, 20);
	put_list(&table, list, used, DISTS, dcode, 5);
	flush(&table, 1);
	if (table.n != 719)
		die("wrong table size");
	table.p[719] = crc8(table.p, 719);

	for (size_t i = 0; i < n; i++) {
		int s = t[i].len ? t[i].len - MINM + 256 : t[i].dist;

		put(&data, lcode[s].bits, lcode[s].len);
		if (t[i].len) {
			s = dist_symbol(t[i].dist);
			put(&data, dcode[s].bits, dcode[s].len);
			put(&data, (uint32_t)t[i].dist - dist_base[s], dist_extra(s));
		}
	}
	flush(&data, 8);
	free(t);

	le32(dst + 16, (uint32_t)data.n - 1);
	le32(dst + 20, crc32(data.p, data.n));
	le32(dst + 24, size / 8 - 1);
	le32(dst + 28, crc32(raw, size));
	n = 32 + 720 + data.n;
	memcpy(dst, "20\1\0", 4);
	le32(dst + 4, size);
	le32(dst + 8, (uint32_t)n);
	le32(dst + 12, crc32(dst + 16, n - 16));
	return n;
}

int main(int argc, char **argv)
{
	uint8_t *in = alloc(TEMPLATE_HDR + IMAGE_HDR + MAX_RAW + 8), *raw, *out;
	size_t size, offset;
	FILE *f;

	if (argc != 4)
		die("usage: nkos-optee TEMPLATE SPL OUT");
	f = fopen(argv[1], "rb");
	if (!f)
		die("cannot open the template");
	size = fread(in, 1, TEMPLATE_HDR + IMAGE_HDR + MAX_RAW, f);
	fclose(f);
	if (size < TEMPLATE_HDR + IMAGE_HDR + FW_SIZE ||
	    size == TEMPLATE_HDR + IMAGE_HDR + MAX_RAW)
		die("wrong template size");
	size -= TEMPLATE_HDR + IMAGE_HDR;
	raw = in + TEMPLATE_HDR + IMAGE_HDR;
	offset = in[0] | in[1] << 8 | in[2] << 16 | (size_t)in[3] << 24;
	if (offset > size - FW_SIZE)
		die("wrong firmware offset");
	f = fopen(argv[2], "rb");
	if (!f || fseek(f, SPL_FW, SEEK_SET) != 0 ||
	    fread(raw + offset, 1, FW_SIZE, f) != FW_SIZE)
		die("cannot read the firmware from the first stage");
	fclose(f);
	size = (size + 7) / 8 * 8;
	/* A literal takes at most 21 bits. */
	out = alloc(IMAGE_HDR + 1024 + size * 3);
	memcpy(out, in + TEMPLATE_HDR, IMAGE_HDR);
	size = IMAGE_HDR + pack(raw, (uint32_t)size, out + IMAGE_HDR);
	f = fopen(argv[3], "wbx");
	if (!f || fwrite(out, 1, size, f) != size || fclose(f) != 0)
		die("cannot write the image");
	return 0;
}
