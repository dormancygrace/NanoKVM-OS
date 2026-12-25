// A program for U-Boot's `go`: how long the kernel partition's FIT takes to decode as LZ4, on the CPU as U-Boot leaves it.
// go A 0: the time now. go A 1 FIT SIZE: packs SIZE bytes at FIT like `lz4 -12`, decodes them with two decoders, compares.
// Results are 64-bit words at A + 0x40000 (md.q): [0] frequency of the counter, [1] ticks between the two last `go A 0`,
// [2] packed size, [3] ticks and [4] result of lz4 1.11.1, [5] and [6] of U-Boot's own, [7] ticks of the packing,
// [8] ticks of 75 million cycles of additions (the CPU's clock), [9] SCTLR of the level it runs at.
#include <stddef.h>
#include <stdint.h>
typedef uint64_t u64;
#define A 0x50000000ul
#define R ((volatile u64*)(A+0x40000))
#define STATE ((void*)0x51000000ul)
#define PACKED ((char*)0x52000000ul)
#define PLAIN ((char*)0x54000000ul)
int LZ4_compress_HC_extStateHC(void*,const char*,char*,int,int,int);int LZ4_decompress_safe(const char*,char*,int,int);int ustock_dec(const char*,char*,int,int);
static u64 now(void){u64 v;__asm__ volatile("isb;mrs %0,cntvct_el0":"=r"(v)::"memory");return v;}
static u64 num(const char*s){u64 v=0;for(;*s;s++)v=v<<4|(*s<='9'?*s-'0':(*s|32)-'a'+10);return v;}
static int same(const char*a,const char*b,u64 n){for(u64 i=0;i<n;i++)if(a[i]!=b[i])return 0;return 1;}
__attribute__((section(".text.entry"),used)) int entry(int c,char**v){
  u64 f,t,s;__asm__("mrs %0,cntfrq_el0":"=r"(f));R[0]=f;
  if(c<2||*v[1]=='0'){t=now();R[1]=t-R[15];R[15]=t;return 0;}
  const char*in=(const char*)num(v[2]);int n=(int)num(v[3]);
  t=now();u64 k=25000000;__asm__ volatile("1: add x9,x9,#1\n add x9,x9,#1\n add x9,x9,#1\n subs %0,%0,#1\n b.ne 1b":"+r"(k)::"x9","cc");R[8]=now()-t;
#ifndef TEST
  __asm__("mrs %0,currentel":"=r"(s));if(s==8)__asm__("mrs %0,sctlr_el2":"=r"(s));else if(s==4)__asm__("mrs %0,sctlr_el1":"=r"(s));else __asm__("mrs %0,sctlr_el3":"=r"(s));
#else
  s=0;
#endif
  R[9]=s;
  t=now();int p=LZ4_compress_HC_extStateHC(STATE,in,PACKED,n,0x2000000,12);R[7]=now()-t;R[2]=p;
  for(int d=0;d<2;d++)for(int i=0;i<3;i++){for(int j=0;j<n;j+=64)PLAIN[j]=1;t=now();int r=(d?ustock_dec:LZ4_decompress_safe)(PACKED,PLAIN,p,n);t=now()-t;R[3+2*d]=t;R[4+2*d]=r==n&&same(PLAIN,in,n);}
  return 0;}
void*memcpy(void*d,const void*s,size_t n){char*a=d;const char*b=s;for(;n>=8;n-=8,a+=8,b+=8)*(u64*)a=*(const u64*)b;while(n--)*a++=*b++;return d;}
void*memmove(void*d,const void*s,size_t n){char*a=d;const char*b=s;if(a<b)while(n--)*a++=*b++;else while(n--)a[n]=b[n];return d;}
void*memset(void*d,int v,size_t n){char*a=d;while(n--){*a++=v;__asm__("");}return d;}
void*malloc(size_t n){(void)n;return 0;}void free(void*p){(void)p;}void*calloc(size_t n,size_t m){(void)n;(void)m;return 0;}
