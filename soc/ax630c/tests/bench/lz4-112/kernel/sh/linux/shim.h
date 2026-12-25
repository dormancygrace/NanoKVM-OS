#pragma once
#include <stdint.h>
#include <stddef.h>
void *memcpy(void*,const void*,size_t),*memmove(void*,const void*,size_t),*memset(void*,int,size_t);

#include <stdbool.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
#undef __always_inline
#define __always_inline inline __attribute__((always_inline))
#define noinline __attribute__((noinline))
#define likely(x) __builtin_expect(!!(x),1)
#define unlikely(x) __builtin_expect(!!(x),0)
#define get_unaligned(p) ({ __typeof_unqual__(*(p)) w_; __builtin_memcpy(&w_,p,sizeof w_); w_; })
#define put_unaligned(v,p) do { typeof(*(p)) v_=(v); __builtin_memcpy(p,&v_,sizeof v_);} while(0)
#define get_unaligned_le16(p) ({u16 w_; __builtin_memcpy(&w_,p,2); w_;})
static inline void put_unaligned_le16(u16 v,void*p){__builtin_memcpy(p,&v,2);}
#define min(a,b) ((a)<(b)?(a):(b))
#define min_t(t,a,b) ((t)(a)<(t)(b)?(t)(a):(t)(b))
#define BUILD_BUG_ON(c) _Static_assert(!(c),"")
#define __ffs __builtin_ctzl
#define __fls(x) (63-__builtin_clzl(x))
#define BITS_PER_LONG 64
#define EXPORT_SYMBOL(x)
#define MODULE_LICENSE(x)
#define MODULE_DESCRIPTION(x)
#define CONFIG_64BIT 1
#define __LITTLE_ENDIAN 1234
