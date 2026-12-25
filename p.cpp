#include "/tmp/wsh/platform/hwcrypto.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <cerrno>
typedef uint64_t u; 
static u K[80];
static void initk(){ // frac cube roots of primes
 int n=0; for(int p=2;n<80;p++){bool pr=true;for(int d=2;d*d<=p;d++)if(p%d==0)pr=false;if(!pr)continue; // floor(cbrt(p)*2^64) mod 2^64 by bisection
  unsigned __int128 lo=0,hi=(unsigned __int128)8<<64; while(hi-lo>1){unsigned __int128 m=(lo+hi)/2; // m^3 <= p*2^192 ?
   // big mul with 32-bit limbs
   uint32_t a[3]={(uint32_t)m,(uint32_t)(m>>32),(uint32_t)(m>>64)}; uint64_t r[10]={0}; 
   uint64_t s[7]={0}; for(int i=0;i<3;i++){uint64_t c=0;for(int j=0;j<3;j++){uint64_t t=s[i+j]+(uint64_t)a[i]*a[j]+c;s[i+j]=(uint32_t)t;c=t>>32;}s[i+3]+=c;}
   for(int i=0;i<6;i++){uint64_t c=0;for(int j=0;j<3;j++){uint64_t t=r[i+j]+s[i]*a[j]+c;r[i+j]=(uint32_t)t;c=t>>32;}r[i+3]+=c;}
   bool gt = r[8]||r[7]|| r[6]>(uint32_t)p || (r[6]==(uint32_t)p && (r[0]|r[1]|r[2]|r[3]|r[4]|r[5])); if(gt)hi=m; else lo=m;}
  K[n++]=(u)lo; } }
static u R(u x,int n){return x>>n|x<<(64-n);}
static u rd(const uint8_t*p){u v=0;for(int i=0;i<8;i++)v=v<<8|p[i];return v;}
static void wr(uint8_t*p,u v){for(int i=7;i>=0;i--,v>>=8)p[i]=v;}
static void comp(uint8_t*st,const uint8_t*b){u w[80],h[8];for(int i=0;i<16;i++)w[i]=rd(b+8*i);for(int i=16;i<80;i++)w[i]=w[i-16]+w[i-7]+(R(w[i-15],1)^R(w[i-15],8)^w[i-15]>>7)+(R(w[i-2],19)^R(w[i-2],61)^w[i-2]>>6);
 for(int i=0;i<8;i++)h[i]=rd(st+8*i); u a=h[0],B=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],H=h[7];
 for(int i=0;i<80;i++){u t=H+(R(e,14)^R(e,18)^R(e,41))+((e&f)^(~e&g))+K[i]+w[i],t2=(R(a,28)^R(a,34)^R(a,39))+((a&B)^(a&c)^(B&c));H=g;g=f;f=e;e=d+t;d=c;c=B;B=a;a=t+t2;}
 u n[8]={a,B,c,d,e,f,g,H};for(int i=0;i<8;i++)wr(st+8*i,h[i]+n[i]);}
// 1: bytes in 32; 2: halves of 64; 4: order of the 64-bit words; 8: halves of the state
static void perm(int k,const uint8_t*in,uint8_t*out,int len){for(int i=0;i<len;i++){int j=i;if(k&1)j^=3;if(k&2)j^=4;if(k&4)j^=0x38;if(k&8)j^=0x20;out[i]=in[j];}}
static void hex(const char*n,const uint8_t*p,int l){printf("%s ",n);for(int i=0;i<l;i++)printf("%02x",p[i]);puts("");}
int main(int c,char**){ initk(); if(K[0]!=0x428a2f98d728ae22ull||K[79]!=0x6c44198c4a475817ull){puts("bad K");return 1;}
 static const u iv5[8]={0x6a09e667f3bcc908,0xbb67ae8584caa73b,0x3c6ef372fe94f82b,0xa54ff53a5f1d36f1,0x510e527fade682d1,0x9b05688c2b3e6c1f,0x1f83d9abfb41bd6b,0x5be0cd19137e2179};
 static const u iv3[8]={0xcbbb9d5dc1059ed8,0x629a292a367cd507,0x9159015a3070dd17,0x152fecd8f70e5939,0x67332667ffc00b31,0x8eb44a8768581511,0xdb0c2e0d64f98fa7,0x47b5481dbefa4fa4};
 int fd=open("/dev/nanokvm-hwcrypto",O_RDWR|O_CLOEXEC); if(fd<0&&c<2){perror("open");return 1;}
 alignas(64) uint8_t data[256],din[256]; uint8_t st[64]; for(int i=0;i<256;i++)data[i]=i*73+(i>>3)*11+5; for(int i=0;i<8;i++)wr(st+8*i,iv5[i]);
 auto run=[&](const uint8_t*s,const uint8_t*d,int len,uint8_t*out){ if(c>1){ // emulated engine with an odd order
   uint8_t t[64],x[256]; perm(2,s,t,64); perm(3,d,x,len); for(int i=0;i<len;i+=128)comp(t,x+i); perm(6,t,out,64); return true;}
  hwcrypto_request r;memset(&r,0,sizeof r);r.version=HWCRYPTO_ABI;r.algorithm=HWCRYPTO_ALG_SHA512;r.length=len;r.input=(uintptr_t)d;memcpy(r.state,s,32);memcpy(r.key,s+32,32);
  if(ioctl(fd,HWCRYPTO_RUN,&r)){printf("run errno %d\n",errno);return false;}memcpy(out,r.state,32);memcpy(out+32,r.key,32);return true;};
 uint8_t out[64],sp[64],o2[64],want[64]; int found=0;
 for(int len:{128,256}) for(int d=0;d<4;d++) for(int s=0;s<16;s++){ perm(s,st,sp,64);perm(d,data,din,len); if(!run(sp,din,len,out))return 1; 
   if(len==128&&d<4&&(s==0||s==2||s==1||s==3)){char n[40];sprintf(n,"raw d%d s%d",d,s);hex(n,out,64);}
   struct{const char*n;const u*iv;bool two;}T[]={{"given state",iv5,len==256},{"first block only",iv5,false},{"sha384 state",iv3,len==256}};
   for(auto&t:T){ if(&t==&T[1]&&len==128)continue; for(int q=0;q<8;q++){ uint8_t dd[256]; perm(q,data,dd,len); // software over data in another order too
      for(int i=0;i<8;i++)wr(want+8*i,t.iv[i]); comp(want,dd); if(t.two)comp(want,dd+128);
      for(int o=0;o<16;o++){perm(o,out,o2,64); int m=0;for(int i=0;i<64;i+=8)m+=!memcmp(o2+i,want+i,8); if(m>=2){printf("MATCH len %d data-in %d state-in %d out %d: %s, software data order %d, words %d/8\n",len,d,s,o,t.n,q,m);found++;}}}}}
 uint8_t z[256]={0},zs[64]={0}; run(zs,z,128,out);hex("zero",out,64); hex("data",data,128); hex("state",st,64);
 // each state word's influence: does the answer change?
 uint8_t base[64]; run(st,data,128,base); printf("influence "); for(int w=0;w<16;w++){memcpy(sp,st,64);sp[4*w]^=1;run(sp,data,128,out);int m=0;for(int i=0;i<64;i+=4)m|=(memcmp(out+i,base+i,4)!=0)<<(i/4);printf("%04x ",m);}puts("");
 printf("again same %d, matches %d\n",(run(st,data,128,out),!memcmp(out,base,64)),found);}
