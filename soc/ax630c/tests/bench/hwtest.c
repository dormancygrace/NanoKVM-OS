// /dev/nanokvm-hwcrypto on any chip: results against OpenSSL, then time and freed CPU per size.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include "hwcrypto.h"
typedef struct c EVP_CIPHER_CTX;typedef struct m EVP_MD_CTX;typedef struct md EVP_MD;typedef struct ci EVP_CIPHER;
EVP_CIPHER_CTX*EVP_CIPHER_CTX_new(void);void EVP_CIPHER_CTX_free(EVP_CIPHER_CTX*);EVP_CIPHER*EVP_CIPHER_fetch(void*,const char*,const char*);
int EVP_CIPHER_CTX_set_padding(EVP_CIPHER_CTX*,int);int EVP_CIPHER_CTX_ctrl(EVP_CIPHER_CTX*,int,int,void*);
int EVP_CipherInit_ex(EVP_CIPHER_CTX*,const EVP_CIPHER*,void*,const unsigned char*,const unsigned char*,int);
int EVP_CipherUpdate(EVP_CIPHER_CTX*,unsigned char*,int*,const unsigned char*,int);
int EVP_CipherFinal_ex(EVP_CIPHER_CTX*,unsigned char*,int*);
unsigned char*HMAC(const EVP_MD*,const void*,int,const unsigned char*,size_t,unsigned char*,unsigned*);
const EVP_MD*EVP_get_digestbyname(const char*);int RAND_bytes(unsigned char*,int);
// the block functions of libcrypto: states and whole blocks, as the device takes them
typedef struct{unsigned h[5],nl,nh;unsigned char d[64];unsigned n;}SHA;typedef struct{unsigned h[8],nl,nh;unsigned char d[64];unsigned n,l;}SHA2;
typedef struct{unsigned k[60];int r;}AESK;int AES_set_encrypt_key(const unsigned char*,int,AESK*);void AES_encrypt(const unsigned char*,unsigned char*,const AESK*);int SHA1_Final(unsigned char*,SHA*);
int SHA1_Init(SHA*);int SHA1_Update(SHA*,const void*,size_t);int SHA256_Init(SHA2*);int SHA256_Update(SHA2*,const void*,size_t);
typedef uint8_t u8;static int fd,bad,all;
static u8 a[1<<20]__attribute__((aligned(64))),b[1<<20]__attribute__((aligned(64))),w[1<<20]__attribute__((aligned(64)));
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static void check(int ok,const char*f,unsigned x,unsigned y,unsigned z){all++;if(!ok&&bad++<40)printf("WRONG %s %u %u %u errno %d\n",f,x,y,z,errno);}
static EVP_CIPHER*ciph(int mode,int kl){static EVP_CIPHER*t[4][5];static const char*n[]={"ECB","CBC","CTR","GCM"};char s[32];if(!t[mode][kl/8]){sprintf(s,"AES-%d-%s",kl*8,n[mode]);t[mode][kl/8]=EVP_CIPHER_fetch(0,s,0);}return t[mode][kl/8];}
static void soft(int mode,int kl,const u8*k,const u8*iv,int enc,const u8*in,u8*out,int n){static EVP_CIPHER_CTX*c;int l;if(!c)c=EVP_CIPHER_CTX_new();EVP_CipherInit_ex(c,ciph(mode,kl),0,k,iv,enc);EVP_CIPHER_CTX_set_padding(c,0);EVP_CipherUpdate(c,out,&l,in,n);}
static int run(int alg,int mode,int kl,const u8*k,const u8*iv,int enc,const u8*in,u8*out,int n,u8*state){struct hwcrypto_request r={.version=1,.algorithm=alg,.mode=mode,.encrypt=enc,.key_length=kl,.length=n,.output_length=out?n:0,.input=(uintptr_t)in,.output=(uintptr_t)out};
  if(k)memcpy(r.key,k,kl);if(iv)memcpy(r.iv,iv,16);if(state)memcpy(r.state,state,32);int e=ioctl(fd,HWCRYPTO_RUN,&r);if(!e&&state)memcpy(state,r.state,32);return e;}
static void be(u8*p,const unsigned*h,int n){for(int i=0;i<n;i++)for(int j=0;j<4;j++)p[4*i+j]=h[i]>>(24-8*j);}
static void gmul(u8*x,const u8*h){u8 z[16]={0},v[16];memcpy(v,h,16);for(int i=0;i<128;i++){if(x[i/8]>>(7-i%8)&1)for(int j=0;j<16;j++)z[j]^=v[j];int c=v[15]&1;for(int j=15;j;j--)v[j]=v[j]>>1|v[j-1]<<7;v[0]>>=1;if(c)v[0]^=0xe1;}memcpy(x,z,16);}
static void ghash(u8*x,const u8*h,const u8*p,int n){for(;n>0;n-=16,p+=16){for(int i=0;i<16&&i<n;i++)x[i]^=p[i];gmul(x,h);}}
static int gcm(int kl,const u8*k,const u8*h,u8*xi,u8*ctr,int enc,const u8*in,u8*out,int n){struct hwcrypto_gcm_request r={.version=1,.encrypt=enc,.key_length=kl,.length=n,.input=(uintptr_t)in,.output=(uintptr_t)out};
  memcpy(r.key,k,kl);memcpy(r.h,h,16);memcpy(r.xi,xi,16);memcpy(r.ctr,ctr,16);int e=ioctl(fd,HWCRYPTO_GCM,&r);if(e||r.length!=(unsigned)n)return -1;memcpy(xi,r.xi,16);memcpy(ctr,r.ctr,16);return 0;}
static void wrap32(u8*c,unsigned add){unsigned v=(unsigned)c[12]<<24|c[13]<<16|c[14]<<8|c[15];v+=add;c[12]=v>>24;c[13]=v>>16;c[14]=v>>8;c[15]=v;}
static struct hwcrypto_ctr_sha1_packet pk[64];
static int chain(const u8*k,const u8*st,int count){struct hwcrypto_ctr_sha1_request r={.version=1,.count=count,.packets=(uintptr_t)pk};memcpy(r.key,k,16);memcpy(r.state,st,20);int e=ioctl(fd,HWCRYPTO_CTR_SHA1,&r);return e?e:(int)r.count-count;}
static struct hwcrypto_gcm_batch_record rec[16];
static int batch(int kl,const u8*k,const u8*h,int count){struct hwcrypto_gcm_batch_request r={.version=1,.count=count,.key_length=kl,.records=(uintptr_t)rec};memcpy(r.key,k,kl);memcpy(r.h,h,16);return ioctl(fd,HWCRYPTO_GCM_BATCH,&r);}
static unsigned rnd(unsigned n){unsigned v;RAND_bytes((u8*)&v,4);return v%n;}
static void correct(void){u8 k[32],iv[16],st[32],zero[16]={0};
  for(int t=0;t<600;t++){RAND_bytes(k,32);RAND_bytes(iv,16);if(t%5==0)memset(iv+(t%10?12:4),255,t%10?4:12);int kl=16+8*rnd(3),mode=rnd(3),n=1+rnd(t<400?5000:65536),enc=rnd(2);if(mode!=2)n=(n+15)&~15;if(n>65536)n=65536;int off=rnd(64),same=rnd(2);
    RAND_bytes(a+off,n);if(mode==1&&!enc)soft(1,kl,k,iv,0,a+off,w,n);else soft(mode,kl,k,iv,mode==2?1:enc,a+off,w,n);u8*o=same?a+off:b+off;int e=run(1,mode,kl,k,iv,enc,a+off,o,n,0);check(!e&&!memcmp(o,w,n),"aes mode,key,length",mode,kl,n);}
  for(int t=0;t<300;t++){int two=t&1,n=64*(1+rnd(t<200?70:1024));RAND_bytes(a,n);SHA s;SHA2 s2;SHA1_Init(&s);SHA256_Init(&s2);SHA1_Update(&s,a,64);SHA256_Update(&s2,a,64);
    memset(st,0,32);if(two)be(st,s2.h,8);else be(st,s.h,5);SHA1_Update(&s,a,n);SHA256_Update(&s2,a,n);u8 want[32]={0};if(two)be(want,s2.h,8);else be(want,s.h,5);int e=run(two?6:5,0,0,0,0,0,a,0,n,st);check(!e&&!memcmp(st,want,two?32:20),"sha,length",two,n,0);}
  for(int t=0;t<300;t++){RAND_bytes(k,32);int kl=16+8*rnd(3),n=16*(1+rnd(t<200?300:9000)),enc=t&1;u8 h[16],xi[16],x2[16],ctr[16],c2[16];soft(0,kl,k,0,1,zero,h,16);if(t%3)RAND_bytes(xi,16);else memset(xi,0,16);RAND_bytes(ctr,16);if(t%7==0)memset(ctr+12,255,4);if(t%7==1)memset(ctr+12,0,4);
    RAND_bytes(a,n);memcpy(x2,xi,16);memcpy(c2,ctr,16);unsigned room=0-((unsigned)ctr[12]<<24|ctr[13]<<16|ctr[14]<<8|ctr[15]);int f=room&&room<(unsigned)n/16?(int)room*16:n;soft(2,kl,k,c2,1,a,w,f);if(f<n){u8 c3[16];memcpy(c3,ctr,12);memset(c3+12,0,4);soft(2,kl,k,c3,1,a+f,w+f,n-f);}
    ghash(x2,h,enc?w:a,n);wrap32(c2,n/16);int e=gcm(kl,k,h,xi,ctr,enc,a,t&2?a:b,n);check(!e&&!memcmp(t&2?a:b,w,n)&&!memcmp(xi,x2,16)&&!memcmp(ctr,c2,16),"gcm key,length,enc",kl,n,enc);}
  for(int t=0;t<200;t++){int c=1+rnd(64);static u8 in[64][4096],wt[64][4096],ws[64][20];RAND_bytes(k,16);SHA base;SHA1_Init(&base);SHA1_Update(&base,k,32);SHA1_Update(&base,k,32);memset(st,0,32);be(st,base.h,5);memset(pk,0,sizeof pk);
    for(int i=0;i<c;i++){int n=64*(1+rnd(t<150?20:64)),o=4*rnd(n/8),l=16*(1+rnd((n-o)/16));RAND_bytes(in[i],n);RAND_bytes(pk[i].iv,16);if(t%4==0)memset(pk[i].iv+8,255,8);pk[i].data=(uintptr_t)in[i];pk[i].length=n;pk[i].crypt_offset=o;pk[i].crypt_length=l;memcpy(wt[i],in[i],n);soft(2,16,k,pk[i].iv,1,in[i]+o,wt[i]+o,l);SHA s=base;SHA1_Update(&s,wt[i],n);be(ws[i],s.h,5);}
    int e=chain(k,st,c),ok=!e;for(int i=0;i<c;i++)ok&=!memcmp(in[i],wt[i],pk[i].length)&&!memcmp(pk[i].state,ws[i],20);check(ok,"ctr+sha1 packets",c,e,0);}
  for(int t=0;t<200;t++){int c=1+rnd(15),kl=16+8*rnd(3);static u8 in[16][4112],wt[16][4112];u8 h[16];RAND_bytes(k,32);soft(0,kl,k,0,1,zero,h,16);memset(rec,0,sizeof rec);
    for(int i=0;i<c;i++){int n=1+rnd(t<20?64:4096);RAND_bytes(in[i],n);RAND_bytes(rec[i].j0,12);rec[i].j0[15]=1;rec[i].aad_length=rnd(17);RAND_bytes(rec[i].aad,16);rec[i].length=n;rec[i].data=(uintptr_t)in[i];EVP_CIPHER_CTX*x=EVP_CIPHER_CTX_new();int l;EVP_CipherInit_ex(x,ciph(3,kl),0,k,rec[i].j0,1);if(rec[i].aad_length)EVP_CipherUpdate(x,0,&l,rec[i].aad,rec[i].aad_length);EVP_CipherUpdate(x,wt[i],&l,in[i],n);EVP_CipherFinal_ex(x,wt[i]+n,&l);EVP_CIPHER_CTX_ctrl(x,16,16,wt[i]+n);EVP_CIPHER_CTX_free(x);}
    int e=batch(kl,k,h,c),ok=!e;int first=-1;for(int i=0;i<c;i++)if(memcmp(in[i],wt[i],rec[i].length+16)){ok=0;if(first<0)first=i;}check(ok,"gcm batch count,first wrong,its length",c,first,first<0?0:rec[first].length);}
  printf("checked %d requests, %d wrong\n",all,bad);}
// ---- time, and what is left of the CPU for a thread that takes only idle time ----
static volatile unsigned long left;static volatile int stop;
static void*idler(void*x){struct sched_param p={0};pthread_setschedparam(pthread_self(),SCHED_IDLE,&p);while(!stop)left++;return x;}
struct job{const char*name;int alg,mode,kl;};static u8 K[32]={1,2,3},V[16]={9,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2},H[16];
static int small(const struct job*,int,int);static int srtp(const struct job*,int);
static int one(const struct job*j,int hw,int n){if(j->alg==15)return srtp(j,n);if(j->alg>12)return small(j,hw,n);static u8 st[32],xi[16];u8 ctr[16];int l;unsigned u;
  if(j->alg==1)return hw?run(1,j->mode,j->kl,K,V,1,a,b,n,0):(soft(j->mode,j->kl,K,V,1,a,b,n),0);
  if(j->alg==5||j->alg==6){if(hw)return run(j->alg,0,0,0,0,0,a,0,n,st);if(j->alg==5){static SHA s;SHA1_Update(&s,a,n);}else{static SHA2 s;SHA256_Update(&s,a,n);}return 0;}
  if(j->alg==10){memcpy(ctr,V,16);if(hw)return gcm(j->kl,K,H,xi,ctr,1,a,b,n);static EVP_CIPHER_CTX*x;if(!x)x=EVP_CIPHER_CTX_new();EVP_CipherInit_ex(x,ciph(3,j->kl),0,K,V,1);EVP_CipherUpdate(x,b,&l,a,n);EVP_CipherFinal_ex(x,b+n,&l);return 0;}
  if(j->alg==11){for(int i=0;i<n;i++){pk[i]=(struct hwcrypto_ctr_sha1_packet){.data=(uintptr_t)(a+2048*i),.length=1216,.crypt_offset=12,.crypt_length=1184};memcpy(pk[i].iv,V,16);}
    if(hw)return chain(K,K,n);for(int i=0;i<n;i++){soft(2,16,K,V,1,a+2048*i+12,a+2048*i+12,1184);HMAC(EVP_get_digestbyname("SHA1"),K,20,a+2048*i,1200,st,&u);}return 0;}
  for(int i=0;i<n;i++){rec[i]=(struct hwcrypto_gcm_batch_record){.aad_length=13,.length=1200,.data=(uintptr_t)(a+2048*i)};memcpy(rec[i].j0,V,16);rec[i].j0[15]=1;}
  if(hw)return batch(j->kl,K,H,n);static EVP_CIPHER_CTX*x;if(!x)x=EVP_CIPHER_CTX_new();for(int i=0;i<n;i++){EVP_CipherInit_ex(x,ciph(3,j->kl),0,K,V,1);EVP_CipherUpdate(x,0,&l,K,13);EVP_CipherUpdate(x,a+2048*i,&l,a+2048*i,1200);EVP_CipherFinal_ex(x,b,&l);}return 0;}
// packets and records of j->kl bytes as the server makes them: srtp_frame.cpp software(), dtls_seal.cpp
static int small(const struct job*j,int hw,int n){int len=j->kl;static AESK k;static SHA in;int l;if(!k.r){AES_set_encrypt_key(K,128,&k);SHA1_Init(&in);SHA1_Update(&in,a+900000,64);}
  if(j->alg==13){int t=(len+4+9+63)&~63;for(int i=0;i<n;i++){pk[i]=(struct hwcrypto_ctr_sha1_packet){.data=(uintptr_t)(a+2048*i),.length=t,.crypt_offset=12,.crypt_length=(len-12)&~15};memcpy(pk[i].iv,V,16);}
    if(hw){int e=chain(K,K,n);for(int i=0;i<n;i++){SHA c=in;SHA1_Update(&c,pk[i].state,64);}return e;}
    for(int i=0;i<n;i++){u8 c[16],s[16],d[20];memcpy(c,V,16);u8*p=a+2048*i+12;for(int o=0;o<len-12;o+=16){AES_encrypt(c,s,&k);for(int q=0;q<16&&o+q<len-12;q++)p[o+q]^=s[q];for(int q=15;q>=0&&++c[q]==0;q--);}
      SHA h=in;SHA1_Update(&h,a+2048*i,len);SHA1_Update(&h,V,4);SHA1_Final(d,&h);h=in;SHA1_Update(&h,pk[i].state,64);}return 0;}
  for(int i=0;i<n;i++){rec[i]=(struct hwcrypto_gcm_batch_record){.aad_length=13,.length=len,.data=(uintptr_t)(a+2048*i)};memcpy(rec[i].j0,V,16);rec[i].j0[15]=1;}
  if(hw)return batch(16,K,H,n);for(int i=0;i<n;i++){EVP_CIPHER_CTX*x=EVP_CIPHER_CTX_new();EVP_CipherInit_ex(x,ciph(3,16),0,K,V,1);EVP_CipherUpdate(x,0,&l,K,13);EVP_CipherUpdate(x,a+2048*i,&l,a+2048*i,len);EVP_CipherFinal_ex(x,b,&l);EVP_CIPHER_CTX_ctrl(x,16,16,b);EVP_CIPHER_CTX_free(x);}return 0;}
// real SRTP packets of j->kl bytes with a 12-byte header, before the tag: mode 0 the server's software of before, 1 AES-CTR of the
// library and SHA-1, 2 the engine's CTR and SHA-1 with the outer hash here, 3 AES-GCM of the library, 4 of the engine
static int srtp(const struct job*j,int n){int len=j->kl,l;static AESK k;static SHA in;static EVP_CIPHER_CTX*ctr,*g;
  if(!ctr){AES_set_encrypt_key(K,128,&k);SHA1_Init(&in);SHA1_Update(&in,a+900000,64);ctr=EVP_CIPHER_CTX_new();EVP_CipherInit_ex(ctr,ciph(2,16),0,K,V,1);g=EVP_CIPHER_CTX_new();EVP_CipherInit_ex(g,ciph(3,16),0,K,V,1);}
  if(j->mode==0){struct job o=*j;o.alg=13;return small(&o,0,n);}
  if(j->mode==2){struct job o=*j;o.alg=13;return small(&o,1,n);}
  if(j->mode==4){for(int i=0;i<n;i++){rec[i]=(struct hwcrypto_gcm_batch_record){.aad_length=12,.length=len-12,.data=(uintptr_t)(a+2048*i+12)};memcpy(rec[i].aad,a+2048*i,12);memcpy(rec[i].j0,V,12);rec[i].j0[15]=1;}return batch(16,K,H,n);}
  for(int i=0;i<n;i++){u8*p=a+2048*i;if(j->mode==1){u8 d[20];EVP_CipherInit_ex(ctr,0,0,0,V,-1);EVP_CipherUpdate(ctr,p+12,&l,p+12,len-12);SHA h=in;SHA1_Update(&h,p,len);SHA1_Update(&h,V,4);SHA1_Final(d,&h);h=in;SHA1_Update(&h,d,20);SHA1_Final(p+len,&h);}
    else{EVP_CipherInit_ex(g,0,0,0,V,-1);EVP_CipherUpdate(g,0,&l,p,12);EVP_CipherUpdate(g,p+12,&l,p+12,len-12);EVP_CipherFinal_ex(g,b,&l);EVP_CIPHER_CTX_ctrl(g,16,16,p+len);}}return 0;}
static double free1;// idle thread's counts per us on an empty CPU
static void measure(const struct job*j,int hw,int n,double*us,double*cpu){one(j,hw,n);unsigned long l0=left;double t=now(),e;int c=0;do{if(one(j,hw,n)){*us=*cpu=-1;return;}c++;}while((e=now())-t<120000);*us=(e-t)/c;*cpu=*us-(left-l0)/free1/c;}
static void spin(int v){FILE*f=fopen("/sys/module/axera_eip130_user/parameters/spin_ns","w");if(f){fprintf(f,"%d",v);fclose(f);}}
int main(int c,char**v){fd=open("/dev/nanokvm-hwcrypto",O_RDWR|O_CLOEXEC);if(fd<0){perror("device");return 1;}
  // Without root libcrypto cannot open the device: the reference is the CPU alone.
  if(c>1&&!strcmp(v[1],"check")){if(setgid(65534)||setuid(65534)){perror("setuid");return 1;}correct();struct hwcrypto_info i;ioctl(fd,HWCRYPTO_INFO,&i);printf("poisoned %u\n",i.poisoned);return bad>0;}
  cpu_set_t s;CPU_ZERO(&s);CPU_SET(0,&s);sched_setaffinity(0,sizeof s,&s);u8 z[16]={0};soft(0,16,K,0,1,z,H,16);memset(a,7,sizeof a);
  pthread_t t;pthread_create(&t,0,idler,0);usleep(200000);unsigned long l0=left;double t0=now();usleep(400000);free1=(left-l0)/(now()-t0);
  if(c>1&&!strcmp(v[1],"small")){printf("bytes x count, us per request: software | loop | sleeping, whole / CPU\n");static const int L[]={96,160,224,320,480,640,960,1216},N[]={1,2,4,16};
    for(int g=13;g<15;g++)for(int q=0;q<4;q++)for(int i=0;i<8;i++){struct job j={g==13?"packet":"record",g,0,L[i]};double x[6];measure(&j,0,N[q],x,x+1);spin(100000000);measure(&j,1,N[q],x+2,x+3);spin(0);measure(&j,1,N[q],x+4,x+5);printf("%s %5d x%2d %8.1f /%8.1f | %8.1f /%8.1f | %8.1f /%8.1f\n",j.name,L[i],N[q],x[0],x[1],x[2],x[3],x[4],x[5]);}
    spin(15000);stop=1;pthread_join(t,0);return 0;}
  if(c>1&&!strcmp(v[1],"srtp")){printf("us per packet, whole / CPU: %-17s | %-15s | %-15s | %-15s | %s\n","ctr+sha1 before","ctr+sha1 cpu","ctr+sha1 engine","gcm cpu","gcm engine");static const int L[]={96,172,240,320,400,480,600,1216},N[]={1,2,4,8,16};
    for(int i=0;i<8;i++)for(int q=0;q<5;q++){printf("%5d x%2d ",L[i],N[q]);for(int m=0;m<5;m++){struct job j={"srtp",15,m,L[i]};double x,y;measure(&j,0,N[q],&x,&y);printf(" | %6.2f / %6.2f",x/N[q],y/N[q]);}puts("");}
    stop=1;pthread_join(t,0);return 0;}
  static const struct job jobs[]={{"aes128-ctr",1,2,16},{"aes256-ctr",1,2,32},{"aes128-cbc",1,1,16},{"sha1",5,0,0},{"sha256",6,0,0},{"aes128-gcm",10,0,16},{"aes256-gcm",10,0,32},{"packets",11,0,16},{"records",12,0,16}};
  static const int sz[]={64,256,512,1024,2048,4096,8192,16384,65536},cn[]={1,2,4,8,16,32,64};
  printf("us per request: whole time / CPU time. software | device, waiting in a loop | device, sleeping\n");
  for(unsigned k=0;k<sizeof jobs/sizeof*jobs;k++){int many=jobs[k].alg>10;for(int i=0;i<(many?7:9);i++){int n=many?cn[i]:sz[i];if(jobs[k].alg==12&&n>16)break;double x[6];
    measure(jobs+k,0,n,x,x+1);spin(100000000);measure(jobs+k,1,n,x+2,x+3);spin(0);measure(jobs+k,1,n,x+4,x+5);
    printf("%-11s %6d  %8.1f /%8.1f | %8.1f /%8.1f | %8.1f /%8.1f\n",jobs[k].name,n,x[0],x[1],x[2],x[3],x[4],x[5]);}}
  spin(15000);stop=1;pthread_join(t,0);return 0;}
