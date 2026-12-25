/* The decoder of the C906 from our U-Boot (the kernel's too), or U-Boot's own one with -DU=ustock. */
#define CAT(a,b) a##b
#define N(a,b) CAT(a,b)
#include "lz4_wrapper.c"
#ifdef OURS
int N(V,_dec)(const char *s, char *d, int n, int c) { return LZ4_decompress_safe_full(s, d, n, c); }
#else
int N(V,_dec)(const char *s, char *d, int n, int c) { return LZ4_decompress_generic(s, d, n, c, endOnInputSize, decode_full_block, noDict, (BYTE*)d, NULL, 0); }
#endif
