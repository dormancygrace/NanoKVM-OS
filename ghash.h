// GHASH candidates. acc: big-endian state as two host-order words {lo, hi} ( like zt_ghash_blocks_c906 ).
#include <arm_neon.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
static inline uint64_t be(const uint8_t*p){uint64_t v;memcpy(&v,p,8);return __builtin_bswap64(v);}
// 8-bit table, 4 KiB, as the C906's.
static uint64_t rem8[256];
static void mktable(uint64_t *t,uint64_t hi,uint64_t lo){
 t[0]=t[256]=0;
 for(unsigned bit=128;bit;bit>>=1){t[bit]=lo;t[256+bit]=hi;uint64_t r=(0-(lo&1))&0xe100000000000000ull;lo=hi<<63|lo>>1;hi=hi>>1^r;}
 for(unsigned bit=2;bit<256;bit<<=1)for(unsigned l=1;l<bit;l++){t[bit+l]=t[bit]^t[l];t[256+bit+l]=t[256+bit]^t[256+l];}
 for(unsigned i=0;i<256;i++){uint64_t h=0,l=i;for(int k=0;k<8;k++){uint64_t r=(0-(l&1))&0xe100000000000000ull;l=h<<63|l>>1;h=h>>1^r;}rem8[i]=h;}
}
static void __attribute__((noinline)) gh_table(uint64_t acc[2],const uint64_t*t,const uint8_t*in,size_t n){
 uint64_t lo=acc[0],hi=acc[1];
 while(n--){ hi^=be(in);lo^=be(in+8);in+=16;
  uint64_t zl=0,zh=0,x=lo;
  for(int w=0;w<2;w++){ for(int i=0;i<8;i++){ unsigned b=x&255;x>>=8; uint64_t r=rem8[zl&255]; zl=zl>>8|zh<<56; zh=zh>>8^r; zl^=t[b];zh^=t[256+b]; } x=hi; }
  lo=zl;hi=zh; }
 acc[0]=lo;acc[1]=hi;}
// NEON, 8-bit polynomial multiplication; H is stored times x (reversed representation), Karatsuba, reduction once for 4 blocks.
typedef uint8x16_t V; typedef struct{V lo,hi;} P;
static inline V v64(uint64x2_t a){return vreinterpretq_u8_u64(a);} static inline uint64x2_t u(V a){return vreinterpretq_u64_u8(a);}
static inline V mulp8(uint8x8_t a,uint8x8_t b){return vreinterpretq_u8_p16(vmull_p8(vreinterpret_p8_u8(a),vreinterpret_p8_u8(b)));}
// 64x64 -> 128 carry-less (Camara, Gouvea, Lopez, Dahab 2013)
static inline V clmul(uint8x8_t a,uint8x8_t b){
 const uint8x16_t k48=v64(vcombine_u64(vcreate_u64(0x0000ffffffffffffull),vcreate_u64(0))),k32=v64(vcombine_u64(vcreate_u64(0x00000000ffffffffull),vcreate_u64(0))),k16=v64(vcombine_u64(vcreate_u64(0x000000000000ffffull),vcreate_u64(0)));
 V D=mulp8(a,b);
 V L=veorq_u8(mulp8(vext_u8(a,a,1),b),mulp8(a,vext_u8(b,b,1)));
 V M=veorq_u8(mulp8(vext_u8(a,a,2),b),mulp8(a,vext_u8(b,b,2)));
 V N=veorq_u8(mulp8(vext_u8(a,a,3),b),mulp8(a,vext_u8(b,b,3)));
 V K=mulp8(a,vext_u8(b,b,4));
 #define FIX(X,k) ({ uint8x8_t t=veor_u8(vget_low_u8(X),vand_u8(vget_high_u8(X),vget_low_u8(k))); 0; })
 // t = (hi & k) folded: P0 ^= P1<<..; follow the paper: X.lo ^= X.hi; X.hi &= k; X.lo ^= X.hi
 #define FOLD(X,k) do{ uint8x8_t l_=vget_low_u8(X),h_=vget_high_u8(X); l_=veor_u8(l_,h_); h_=vand_u8(h_,k); l_=veor_u8(l_,h_); X=vcombine_u8(l_,h_);}while(0)
 FOLD(L,vget_low_u8(k48)); FOLD(M,vget_low_u8(k32)); FOLD(N,vget_low_u8(k16));
 { uint8x8_t l_=vget_low_u8(K),h_=vget_high_u8(K); l_=veor_u8(l_,h_); h_=vdup_n_u8(0); l_=veor_u8(l_,h_); K=vcombine_u8(l_,h_);}
 L=vextq_u8(L,L,15);M=vextq_u8(M,M,14);N=vextq_u8(N,N,13);K=vextq_u8(K,K,12);
 return veorq_u8(D,veorq_u8(veorq_u8(L,M),veorq_u8(N,K)));}
#undef FIX
static inline void sw_mul_x(uint64_t*hi,uint64_t*lo){} 
typedef struct{uint64_t h[4],l[4];uint8x8_t H[4],L[4],X[4];} NK;
static void gh_mul_ref(uint64_t*yh,uint64_t*yl,uint64_t hh,uint64_t hl){uint64_t zh=0,zl=0,vh=hh,vl=hl;for(int i=0;i<128;i++){uint64_t b=i<64?(*yh>>(63-i))&1:(*yl>>(127-i))&1;zh^=vh&(0-b);zl^=vl&(0-b);uint64_t r=(0-(vl&1))&0xe100000000000000ull;vl=vh<<63|vl>>1;vh=vh>>1^r;}*yh=zh;*yl=zl;}
static void nk_init(NK*k,uint64_t hi,uint64_t lo){uint64_t h=hi,l=lo;for(int i=0;i<4;i++){k->h[i]=h;k->l[i]=l;
  // times x in the reflected field: (h:l) << 1 with reduction, so the 255-bit product is aligned
  uint64_t c=0-(h>>63);uint64_t nh=h<<1|l>>63,nl=l<<1;nh^=c&0xc200000000000000ull;nl^=c&1;
  k->H[i]=vcreate_u8(nh);k->L[i]=vcreate_u8(nl);k->X[i]=veor_u8(k->H[i],k->L[i]);gh_mul_ref(&h,&l,hi,lo);}}
static inline __attribute__((always_inline)) void mul_acc(V in,const NK*k,int i,V*lo,V*mi,V*hi){
  uint8x8_t l=vget_low_u8(in),h=vget_high_u8(in);
  *lo=veorq_u8(*lo,clmul(l,k->L[i]));*hi=veorq_u8(*hi,clmul(h,k->H[i]));*mi=veorq_u8(*mi,clmul(veor_u8(l,h),k->X[i]));}
static inline __attribute__((always_inline)) V reduce(V lo,V mi,V hi){
  mi=veorq_u8(mi,veorq_u8(lo,hi)); V z=vdupq_n_u8(0);
  lo=veorq_u8(lo,vextq_u8(z,mi,8)); hi=veorq_u8(hi,vextq_u8(mi,z,8));
  // Reduction modulo x^128+x^127+x^126+x^121+1 (shifts only, as in OpenSSL's ghashv8 for ARMv7 without PMULL)
  uint64x2_t q0=u(lo);
  uint64x2_t t1=vshlq_n_u64(q0,57),t2=vshlq_n_u64(q0,62); t2=veorq_u64(t2,t1); t1=vshlq_n_u64(q0,63); t2=veorq_u64(t2,t1);
  q0=veorq_u64(q0,vcombine_u64(vdup_n_u64(0),vget_low_u64(t2))); uint64x2_t q14=u(hi); q14=veorq_u64(q14,vcombine_u64(vget_high_u64(t2),vdup_n_u64(0)));
  uint64x2_t r=vshrq_n_u64(q0,1); q14=veorq_u64(q14,q0); q0=veorq_u64(q0,r); r=vshrq_n_u64(r,6); q0=vshrq_n_u64(q0,1); q0=veorq_u64(q0,q14); q0=veorq_u64(q0,r);
  return v64(q0);}
static inline V ld(const uint8_t*p){V x=vrev64q_u8(vld1q_u8(p));return vextq_u8(x,x,8);}
static void __attribute__((noinline)) gh_neon(uint64_t acc[2],const NK*k,const uint8_t*in,size_t n){
  V y=v64(vld1q_u64(acc)),z=vdupq_n_u8(0);
  while(n>=4){V lo=z,mi=z,hi=z;mul_acc(veorq_u8(y,ld(in)),k,3,&lo,&mi,&hi);mul_acc(ld(in+16),k,2,&lo,&mi,&hi);mul_acc(ld(in+32),k,1,&lo,&mi,&hi);mul_acc(ld(in+48),k,0,&lo,&mi,&hi);y=reduce(lo,mi,hi);in+=64;n-=4;}
  while(n--){V lo=z,mi=z,hi=z;mul_acc(veorq_u8(y,ld(in)),k,0,&lo,&mi,&hi);y=reduce(lo,mi,hi);in+=16;}
  vst1q_u64(acc,u(y));}
