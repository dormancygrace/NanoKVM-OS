/* lzbench: the LZ4 decoders and page compressors on a kernel image. No libc: the same file for both chips. */
#include <stdint.h>
#include <stddef.h>
typedef uint8_t u8; typedef uint32_t u32;
#ifdef __riscv
static long sys(long n,long a,long b,long c,long d,long e,long f){register long a7 asm("a7")=n,a0 asm("a0")=a,a1 asm("a1")=b,a2 asm("a2")=c,a3 asm("a3")=d,a4 asm("a4")=e,a5 asm("a5")=f;asm volatile("ecall":"+r"(a0):"r"(a7),"r"(a1),"r"(a2),"r"(a3),"r"(a4),"r"(a5):"memory");return a0;}
#define CHIP "SG2002"
#else
static long sys(long n,long a,long b,long c,long d,long e,long f){register long x8 asm("x8")=n,x0 asm("x0")=a,x1 asm("x1")=b,x2 asm("x2")=c,x3 asm("x3")=d,x4 asm("x4")=e,x5 asm("x5")=f;asm volatile("svc 0":"+r"(x0):"r"(x8),"r"(x1),"r"(x2),"r"(x3),"r"(x4),"r"(x5):"memory");return x0;}
#define CHIP "AX630C"
#endif
__attribute__((used)) void *memcpy(void *restrict d,const void *restrict s,size_t n){u8*a=d;const u8*b=s;while(n>=8){__builtin_memcpy(a,b,8);a+=8;b+=8;n-=8;}while(n--)*a++=*b++;return d;}
__attribute__((used)) void *memmove(void *d,const void *s,size_t n){u8*a=d;const u8*b=s;if(a<=b)while(n--)*a++=*b++;else while(n--)a[n]=b[n];return d;}
__attribute__((used)) void *memset(void *d,int c,size_t n){u8*a=d;while(n--)*a++=c;return d;}
__attribute__((used)) int memcmp(const void *x,const void *y,size_t n){const u8*a=x,*b=y;while(n--){if(*a!=*b)return *a-*b;a++;b++;}return 0;}
static char line[256]; static int ll;
static void ps(const char*s){while(*s)line[ll++]=*s++;}
static void pn(uint64_t v,int w){char t[24];int i=0;do t[i++]='0'+v%10;while(v/=10);while(w-->i)line[ll++]=' ';while(i)line[ll++]=t[--i];}
static void nl(void){line[ll++]='\n';sys(64,1,(long)line,ll,0,0,0);ll=0;}
static uint64_t now(void){long t[2];sys(113,1,(long)t,0,0,0,0);return t[0]*1000000ull+t[1]/1000;}
/* data: blocks, then per block: raw size, packed size, bytes; then the pages */
extern const u8 data[],data_end[];
extern const u8 pages[],pages_end[];
#define D(v) int v##_dec(const char*,char*,int,int);
#define C(v) D(v) int v##_fast(void*,const char*,char*,int,int);
DECS CMPS
static const struct{const char*n;int(*f)(const char*,char*,int,int);}decs[]={
#undef D
#undef C
#define D(v) {#v,v##_dec},
#define C(v)
DECS
};
static const struct{const char*n;int(*f)(void*,const char*,char*,int,int);int(*d)(const char*,char*,int,int);}cmps[]={
#undef D
#undef C
#define D(v)
#define C(v) {#v,v##_fast,v##_dec},
CMPS
};
static u32 le(const u8*p){u32 v;__builtin_memcpy(&v,p,4);return v;}
static uint64_t hash(uint64_t h,const u8*p,size_t n){for(;n>=8;n-=8,p+=8){uint64_t v;__builtin_memcpy(&v,p,8);h=(h^v)*0x9E3779B97F4A7C15ull;h^=h>>29;}while(n--)h=(h^*p++)*0x100000001B3ull;return h;}
static _Alignas(4096) char out[(4<<20)+4096], st[65536], pk[3<<20]; static int pl[2048];
int main_(void){
	uint64_t m=2;sys(122,0,8,(long)&m,0,0,0);
	ps(CHIP);ps(" LZ4: kernel image and 4 KiB pages");nl();
	__builtin_memset(out,1,sizeof out);
	for(unsigned i=0;i<sizeof decs/sizeof*decs;i++){uint64_t best=~0ull,h=0,raw=0;
		for(int r=0;r<3;r++){uint64_t t=0;h=0;raw=0;for(const u8*p=data;p<data_end;){u32 n=le(p),c=le(p+4);uint64_t a=now();int k=decs[i].f((const char*)p+8,out,c,n);t+=now()-a;if(k!=(int)n)h=1;h=hash(h,(u8*)out,n);raw+=n;p+=8+((c+7)&~7u);}
			if(t<best)best=t;}
		ps("decode  ");ps(decs[i].n);while(ll<30)line[ll++]=' ';pn(best,8);ps(" us ");pn(raw/best,5);ps(" MB/s  sum ");pn(h&0xffffffff,10);nl();}
	int np=(pages_end-pages)/4096;
	for(unsigned i=0;i<sizeof cmps/sizeof*cmps;i++){uint64_t bc=~0ull,bd=~0ull;long tot=0,bad=0,huge=0;
		for(int r=0;r<4;r++){char*q=pk;tot=huge=0;uint64_t a=now();for(int j=0;j<np;j++){int n=cmps[i].f(st,(const char*)pages+4096l*j,q,4096,4200);pl[j]=n;q+=n;tot+=n;if(n>3072)huge++;}
			uint64_t b=now();q=pk;for(int j=0;j<np;j++){cmps[i].d(q,out+4096*(j&255),pl[j],4096);q+=pl[j];}uint64_t c=now();
			if(b-a<bc)bc=b-a;if(c-b<bd)bd=c-b;}
		char*q=pk;for(int j=0;j<np;j++){if(cmps[i].d(q,out,pl[j],4096)!=4096||memcmp(out,pages+4096l*j,4096))bad++;q+=pl[j];}
		ps("pages   ");ps(cmps[i].n);while(ll<30)line[ll++]=' ';pn(bc*1000/np,7);ps(" ns to pack ");pn(bd*1000/np,6);ps(" ns to unpack  size ");pn(tot,8);ps(" huge ");pn(huge,4);ps(" bad ");pn(bad,1);nl();}
	{char*q=pk;for(int j=0;j<np;j++){pl[j]=cmps[0].f(st,(const char*)pages+4096l*j,q,4096,4200);q+=pl[j];}}
	for(unsigned i=0;i<sizeof decs/sizeof*decs;i++){uint64_t bd=~0ull;long bad=0;
		for(int r=0;r<6;r++){char*q=pk;uint64_t b=now();for(int j=0;j<np;j++){decs[i].f(q,out+4096*(j&255),pl[j],4096);q+=pl[j];}uint64_t c=now();if(c-b<bd)bd=c-b;}
		char*q=pk;for(int j=0;j<np;j++){if(decs[i].f(q,out,pl[j],4096)!=4096||memcmp(out,pages+4096l*j,4096))bad++;q+=pl[j];}
		ps("unpack  ");ps(decs[i].n);while(ll<30)line[ll++]=' ';pn(bd*1000/np,7);ps(" ns a page  bad ");pn(bad,1);nl();}
	return 0;}
#ifdef __riscv
asm(".globl _start\n_start: .option push\n.option norelax\nla gp,__global_pointer$\n.option pop\nandi sp,sp,-16\ncall main_\nli a7,93\necall\n");
#else
asm(".globl _start\n_start: mov x29,xzr\nmov x9,sp\nand sp,x9,#-16\nbl main_\nmov x8,#93\nsvc 0\n");
#endif
