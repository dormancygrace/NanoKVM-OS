#define LZ4_decompress_safe K_safe
#define LZ4_decompress_safe_partial K_partial
#define LZ4_decompress_fast K_fast
#define LZ4_setStreamDecode K_set
#define LZ4_decompress_safe_continue K_cont
#define LZ4_decompress_fast_continue K_fcont
#define LZ4_decompress_safe_usingDict K_dict
#define LZ4_decompress_fast_usingDict K_fdict
#include "SRC/lz4_decompress.c"
