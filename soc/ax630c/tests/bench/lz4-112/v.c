/* One LZ4 version under names of its own. */
#define LZ4_HEAPMODE 0
#define LZ4HC_HEAPMODE 0
#include <stddef.h>
#include "lz4.c"
#define CAT(a,b) a##b
#define N(a,b) CAT(a,b)
int N(V,_dec)(const char *s, char *d, int n, int c) { return LZ4_decompress_safe(s, d, n, c); }
int N(V,_fast)(void *st, const char *s, char *d, int n, int c) { return LZ4_compress_fast_extState(st, s, d, n, c, 1); }
