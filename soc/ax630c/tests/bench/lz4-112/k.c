#define CAT(a,b) a##b
#define N(a,b) CAT(a,b)
#include "lz4_decompress.c"
int N(V,_dec)(const char *s, char *d, int n, int c) { return LZ4_decompress_safe(s, d, n, c); }
