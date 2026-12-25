// EIP-130 raw measurement through mailbox 3 from user space (root).
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sched.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <sys/resource.h>
#include <time.h>
#include <signal.h>
#include <dirent.h>
#include <sys/ioctl.h>
#include <sys/random.h>
#include <linux/dma-heap.h>
#include <unistd.h>
// The library of the device itself, without its headers.
typedef struct c EVP_CIPHER_CTX;typedef struct m EVP_MD_CTX;typedef struct md EVP_MD;typedef struct ci EVP_CIPHER;
EVP_CIPHER_CTX*EVP_CIPHER_CTX_new(void);EVP_MD_CTX*EVP_MD_CTX_new(void);const EVP_MD*EVP_get_digestbyname(const char*);
EVP_CIPHER*EVP_CIPHER_fetch(void*,const char*,const char*);int EVP_CIPHER_CTX_set_padding(EVP_CIPHER_CTX*,int);
int EVP_EncryptInit_ex(EVP_CIPHER_CTX*,const EVP_CIPHER*,void*,const unsigned char*,const unsigned char*);
int EVP_EncryptUpdate(EVP_CIPHER_CTX*,unsigned char*,int*,const unsigned char*,int);
int EVP_EncryptFinal_ex(EVP_CIPHER_CTX*,unsigned char*,int*);int EVP_CIPHER_CTX_ctrl(EVP_CIPHER_CTX*,int,int,void*);
int EVP_DigestInit_ex(EVP_MD_CTX*,const EVP_MD*,void*);int EVP_DigestUpdate(EVP_MD_CTX*,const void*,size_t);
int EVP_DigestFinal_ex(EVP_MD_CTX*,unsigned char*,unsigned*);
unsigned char*HMAC(const EVP_MD*,const void*,int,const unsigned char*,size_t,unsigned char*,unsigned*);
#define BASE 0x4900000UL
#define MB 3
#define BOX ((MB-1)*0x400)
#define CTRL 0x3f00
#define SH ((MB-1)*4)
static volatile uint8_t *R;
#define RD(o) (*(volatile uint32_t*)(R+(o)))
static uint16_t seq=0x100;
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static double tw,te,tr; // write, engine, read
static int linked;
// The engine may still write: a child keeps the buffer until the reboot.
static void lost(void){printf("FATAL no answer, module %08x ctrl %08x\n",RD(0x3fe0),RD(CTRL));if(fork()==0){setsid();close(0);close(1);close(2);for(;;)pause();}exit(3);}
static void die(const char*s){printf("FATAL %s errno %d\n",s,errno);if(linked)RD(CTRL)=8u<<SH;exit(1);}
static int xchg(uint32_t*t,uint32_t*r,int words){
  __asm__("dsb sy");
  double a=now();
  if(RD(CTRL)&(3u<<SH))die("mailbox busy");
  t[0]=(t[0]&~0xffffu)|++seq;t[1]=0x4f5a3647;
  for(int i=0;i<64;i+=2)*(volatile uint64_t*)(R+BOX+i*4)=(uint64_t)t[i+1]<<32|t[i];
  __asm__("dsb sy");
  RD(CTRL)=1u<<SH;
  double b=now();
  while(!(RD(CTRL)&(2u<<SH)))if(now()-b>200000)lost();
  double c=now();
  for(int i=0;i<words;i++)r[i]=RD(BOX+i*4);
  RD(CTRL)=2u<<SH;
  double d=now();
  tw=b-a;te=c-b;tr=d-c;
  if((r[0]&0xffff)!=(t[0]&0xffff))die("sequence");
  return r[0]>>31?-(int)((r[0]>>24)&0x7f)-1:0;
}
static uint8_t *in,*out;static uint64_t pin,pout;static size_t cap;
static void flush(void*p,size_t n){uintptr_t a=(uintptr_t)p&~63ul,e=(uintptr_t)p+n;for(;a<e;a+=64)__asm__("dc civac,%0"::"r"(a));__asm__("dsb sy");}
// A buffer of the media CMA pool: contiguous and in place while its descriptor is open.
// Its physical address is found by content, looking only inside that pool.
static void alloc(int mem,size_t want){
  char d[300];struct dirent*e;int h=-1;DIR*D=opendir("/dev/dma_heap");
  while(D&&(e=readdir(D)))if(e->d_name[0]!='.'){snprintf(d,sizeof d,"/dev/dma_heap/%s",e->d_name);h=open(d,O_RDWR);printf("heap %s\n",d);if(h>=0)break;}
  if(h<0)die("dma_heap");
  struct dma_heap_allocation_data q={.len=2*want,.fd_flags=O_RDWR|O_CLOEXEC};
  if(ioctl(h,DMA_HEAP_IOCTL_ALLOC,&q))die("heap alloc");
  uint8_t*p=mmap(0,2*want,PROT_READ|PROT_WRITE,MAP_SHARED,q.fd,0);if(p==MAP_FAILED)die("heap mmap");
  uint64_t base=0,mib=0;char m[8192];int k=open("/dev/kmsg",O_RDONLY|O_NONBLOCK);
  for(;;){ssize_t n=read(k,m,sizeof m-1);if(n<0&&errno==EPIPE)continue;if(n<=0)break;m[n]=0;char*c=strstr(m,"CMA memory pool at 0x");if(c&&sscanf(c,"CMA memory pool at 0x%lx, size %lu MiB",&base,&mib)==2)break;}
  if(getenv("CMA"))sscanf(getenv("CMA"),"%lx,%lu",&base,&mib);
  if(!base||mib>256)die("CMA pool not in the kernel log");
  uint64_t magic[2];if(getrandom(magic,16,0)!=16)die("random");
  for(size_t i=0;i<2*want;i+=4096){memcpy(p+i,magic,16);*(uint64_t*)(p+i+16)=i;}
  uint64_t found=0;
  for(uint64_t o=0;o<mib&&!found;o+=1){uint8_t*w=mmap(0,1<<20,PROT_READ,MAP_SHARED,mem,base+(o<<20));if(w==MAP_FAILED)die("scan");
    for(size_t i=0;i<1<<20;i+=4096)if(!memcmp(w+i,magic,16)&&*(uint64_t*)(w+i+16)==0){found=base+(o<<20)+i;break;}
    munmap(w,1<<20);}
  if(!found||found+2*want>base+(mib<<20))die("buffer not found");
  uint8_t*w=mmap(0,2*want,PROT_READ,MAP_SHARED,mem,found);if(w==MAP_FAILED)die("check");
  for(size_t i=0;i<2*want;i+=4096)if(memcmp(w+i,magic,16)||*(uint64_t*)(w+i+16)!=i)die("not contiguous");
  munmap(w,2*want);
  in=p;out=p+want;pin=found;pout=found+want;cap=want;printf("buffer at %lx\n",found);
}
static uint8_t key[64]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19},iv[16]={9,8,7,6,5,4,3,2,1,0,1,2,0,0,0,1};
struct op{const char*n;int kind,algo,mode,klen;const char*ossl;};
static const struct op ops[]={
 {"aes128-ctr",0,0,2,16,"AES-128-CTR"},{"aes256-ctr",0,0,2,32,"AES-256-CTR"},{"aes128-ecb",0,0,0,16,"AES-128-ECB"},
 {"aes128-cbc-enc",0,0,1,16,"AES-128-CBC"},{"chacha20",0,7,0,32,"ChaCha20"},{"aes128-xts",0,0,6,32,"AES-128-XTS"},
 {"sha1",1,1,0,0,"SHA1"},{"sha224",1,2,0,0,"SHA224"},{"sha256",1,3,0,0,"SHA256"},{"sha384",1,4,0,0,"SHA384"},{"sha512",1,5,0,0,"SHA512"},
 {"hmac-sha1",2,1,0,20,"SHA1"},{"hmac-sha256",2,3,0,32,"SHA256"}};
static void token(uint32_t*t,const struct op*o,size_t n){
  memset(t,0,256);t[2]=n;t[3]=pin;t[4]=pin>>32;t[5]=n;
  if(o->kind==0){t[0]=1u<<24;t[6]=pout;t[7]=pout>>32;t[8]=n;t[11]=o->algo|o->mode<<4|1<<15|(o->algo?0:((o->mode==6?16:o->klen)/8-1)<<16);
    if(o->mode||o->algo)memcpy(t+13,iv,16);memcpy(t+17,key,o->klen);}
  else if(o->kind==1){t[0]=2u<<24;t[6]=o->algo;t[24]=n;}
  else{t[0]=3u<<24;t[5]=(n+3)&~3;t[6]=o->algo|o->klen<<16;t[24]=n;memcpy(t+28,key,o->klen);}
}
static int dlen(const struct op*o){return (int[]){0,20,28,32,48,64}[o->algo];}
static uint8_t ref[1<<21];
static void cpu(const struct op*o,size_t n,EVP_CIPHER_CTX*c,EVP_MD_CTX*m,const EVP_MD*md){int l;unsigned u;
  if(o->kind==0){EVP_EncryptInit_ex(c,0,0,0,iv);EVP_EncryptUpdate(c,ref,&l,in,n);}
  else if(o->kind==1){EVP_DigestInit_ex(m,md,0);EVP_DigestUpdate(m,in,n);EVP_DigestFinal_ex(m,ref,&u);}
  else HMAC(md,key,o->klen,in,n,ref,&u);}
static int cmp(const void*a,const void*b){double x=*(double*)a-*(double*)b;return x<0?-1:x>0;}
static double med(double*v,int n){qsort(v,n,sizeof*v,cmp);return v[n/2];}
// --- queues, shorter tokens, authenticated modes ---
static void put(int m,uint32_t*t,int words){t[0]=(t[0]&~0xffffu)|++seq;t[1]=0x4f5a3647;__asm__("dsb sy");
  for(int i=0;i<words;i+=2)*(volatile uint64_t*)(R+(m-1)*0x400+i*4)=(uint64_t)t[i+1]<<32|t[i];__asm__("dsb sy");RD(CTRL)=1u<<(4*(m-1));}
static int full(int m){return RD(CTRL)>>(4*(m-1))&2;}
static uint32_t get(int m,uint32_t*r,int words){double b=now();while(!full(m))if(now()-b>200000)lost();for(int i=0;i<words;i++)r[i]=RD((m-1)*0x400+i*4);RD(CTRL)=2u<<(4*(m-1));return r[0];}
static const struct op ctr={"",0,0,2,16,""},ecb={"",0,0,0,16,""},hm={"",2,1,0,20,""},s1={"",1,1,0,0,""};
static double best(double(*f)(int),int x){double v[41];for(int i=0;i<41;i++)v[i]=f(x);return med(v,41);}
static double shortw(int words){uint32_t t[64],r[8];token(t,&ctr,1216);double a=now();put(MB,t,words);if(get(MB,r,1)>>31)return -1;return now()-a;}
static double pair(int k){uint32_t t[64],u[64],r[8];token(t,k==1?&hm:&ctr,1216);token(u,k==2?&ctr:&hm,1216);double a=now();put(3,t,64);put(4,u,64);get(3,r,1);get(4,r,7);return now()-a;}
static double chain(int depth){ // 32 packets: CTR, then HMAC of each, at most depth requests in flight
  uint32_t t[64],u[64],r[8];token(t,&ctr,1216);token(u,&hm,1216);double a=now();
  if(depth==1)for(int i=0;i<32;i++){put(3,t,64);get(3,r,1);put(3,u,64);get(3,r,7);}
  else{put(3,t,64);for(int i=0;i<32;i++){put(4,u,64);get(3,r,1);if(i<31)put(3,t,64);get(4,r,7);}}
  return (now()-a)/32;}
static double keystream(int n){uint32_t t[64],u[64],r[8];token(t,&ecb,n*1216);token(u,&hm,1216);double a=now();put(3,t,64);get(3,r,1);for(int i=0;i<n;i++){put(3,u,64);get(3,r,7);}return (now()-a)/n;}
static void probe(const char*name,int algo,int mode,const uint8_t*want,const uint8_t*tag,int klen){
  int seen[256]={0};uint32_t r[64];
  for(uint32_t w12=0;w12<3;w12++)for(uint32_t v=0;v<(1u<<16);v++){
    uint32_t t[64];memset(t,0,256);t[0]=1u<<24;t[2]=t[5]=t[8]=64;t[3]=pin;t[6]=pout;t[9]=pout+0x8000;
    t[11]=algo|mode<<4|1u<<15|(v&3)<<13|(v>>2)<<18|(algo?0:1u<<16);t[12]=w12==0?0:w12==1?16:12;
    memcpy(t+13,iv,16);memcpy(t+17,key,klen);put(MB,t,64);uint32_t s=get(MB,r,1);int c=s>>24;
    if(seen[c]++<(c<128?6:2)){put(MB,t,64);get(MB,r,40);flush(out,96);
      printf("%s w11 %08x w12 %x: %02x, text %s, tag at",name,t[11],t[12],c,memcmp(out,want,64)?"no":"yes");
      for(int i=1;i<37;i++)if(!memcmp(r+i,tag,16))printf(" r%d",i);if(!memcmp(out+64,tag,16))printf(" out");
      printf(" r");for(int i=0;i<10;i++)printf(" %08x",r[i]);puts("");}}
  printf("%s codes:",name);for(int i=0;i<256;i++)if(seen[i])printf(" %02x*%d",i,seen[i]);puts("");}
static void more(int mem){
  RD(CTRL)=4u<<12;if(!(RD(CTRL)&(4u<<12)))die("link 4");if(RD(CTRL)&(2u<<12))RD(CTRL)=2u<<12;
  if(!in)alloc(mem,1<<20);for(size_t i=0;i<cap;i++)in[i]=i*131+(i>>8);flush(in,cap);flush(out,cap);
  static const int w[]={64,32,24,22};for(int i=0;i<4;i++)printf("ctr 1216 with %d token words: %.2f us\n",w[i],best(shortw,w[i]));
  printf("ctr+hmac 1216 in two mailboxes %.2f, hmac+hmac %.2f, ctr+ctr %.2f us\n",best(pair,0),best(pair,1),best(pair,2));
  printf("packet of 1216, ctr then hmac: one at a time %.2f, two in flight %.2f us\n",best(chain,1),best(chain,2));
  printf("packet of 1216, one ecb for a frame then hmac each: 8 packets %.2f, 32 packets %.2f us\n",best(keystream,8),best(keystream,32));
  uint8_t c[80],tag[16];int l;EVP_CIPHER_CTX*g=EVP_CIPHER_CTX_new();EVP_EncryptInit_ex(g,EVP_CIPHER_fetch(0,"AES-128-GCM",0),0,key,iv);EVP_EncryptUpdate(g,c,&l,in,64);EVP_EncryptFinal_ex(g,c+64,&l);EVP_CIPHER_CTX_ctrl(g,0x10,16,tag);
  probe("gcm",0,7,c,tag,16);
  uint8_t cv[16];memcpy(cv,iv,16);g=EVP_CIPHER_CTX_new();EVP_EncryptInit_ex(g,EVP_CIPHER_fetch(0,"ChaCha20",0),0,key,cv);EVP_EncryptUpdate(g,c,&l,in,64);
  probe("chacha",7,0,c,tag,32);
  RD(CTRL)=8u<<12;}
// --- GCM with every form that a TLS record or the ABI request needs ---
static void aesb(const uint8_t*k,int kl,const uint8_t*i,uint8_t*o){int l;EVP_CIPHER_CTX*c=EVP_CIPHER_CTX_new();EVP_EncryptInit_ex(c,EVP_CIPHER_fetch(0,kl==16?"AES-128-ECB":"AES-256-ECB",0),0,k,0);EVP_CIPHER_CTX_set_padding(c,0);EVP_EncryptUpdate(c,o,&l,i,16);}
static void gmul(uint8_t*x,const uint8_t*h){uint8_t z[16]={0},v[16];memcpy(v,h,16);
  for(int i=0;i<128;i++){if(x[i/8]>>(7-i%8)&1)for(int j=0;j<16;j++)z[j]^=v[j];int c=v[15]&1;for(int j=15;j;j--)v[j]=v[j]>>1|v[j-1]<<7;v[0]>>=1;if(c)v[0]^=0xe1;}memcpy(x,z,16);}
static void gh(uint8_t*x,const uint8_t*h,const uint8_t*p,size_t n){while(n){size_t k=n<16?n:16;for(size_t i=0;i<k;i++)x[i]^=p[i];gmul(x,h);p+=k;n-=k;}}
static void gref(const uint8_t*k,int kl,const uint8_t*j0,const uint8_t*aad,size_t al,const uint8_t*p,size_t n,uint8_t*c,uint8_t*tag){
  uint8_t h[16]={0},b[16],e[16],x[16]={0},L[16]={0};aesb(k,kl,h,h);memcpy(b,j0,16);
  for(size_t o=0;o<n;o+=16){for(int i=15;i>11&&!++b[i];i--);aesb(k,kl,b,e);for(size_t i=0;i<16&&o+i<n;i++)c[o+i]=p[o+i]^e[i];}
  gh(x,h,aad,al);gh(x,h,c,n);for(int i=0;i<4;i++){L[7-i]=al*8>>(8*i);L[15-i]=n*8>>(8*i);}gh(x,h,L,16);aesb(k,kl,j0,e);for(int i=0;i<16;i++)tag[i]=x[i]^e[i];}
static void gcm(int mem,int exact){
  if(mem>=0)alloc(mem,1<<20);static const int al[]={0,5,13,16,32};static const uint32_t cn[]={1,7,0xfffffffe,0xffffffff};
  static uint8_t p[8192],c[8192];uint8_t tag[16],aad[32],j[16];uint32_t t[64],r[64];int bad=0,all=0;
  for(int i=0;i<32;i++)aad[i]=200-i*3;for(int i=0;i<8192;i++)p[i]=i*7+(i>>8);memcpy(j,iv,12);
  {uint8_t w[80],wt[16],J[16];memcpy(J,iv,16);int l;EVP_CIPHER_CTX*g=EVP_CIPHER_CTX_new();EVP_EncryptInit_ex(g,EVP_CIPHER_fetch(0,"AES-128-GCM",0),0,key,iv);EVP_EncryptUpdate(g,0,&l,aad,13);EVP_EncryptUpdate(g,w,&l,p,60);EVP_EncryptFinal_ex(g,w+60,&l);EVP_CIPHER_CTX_ctrl(g,0x10,16,wt);
   gref(key,16,J,aad,13,p,60,c,tag);printf("own reference %s\n",memcmp(c,w,60)||memcmp(tag,wt,16)?"WRONG":"right");}
  if(mem<0)return;
  // whole blocks first; exact is asked for by name: it says each request before it, an engine that hangs tells which
  static const int whole[]={16,64,1216,4096},odd[]={60,1217,20,17,3,1};const int*len=exact?odd:whole;int nl=exact?6:4;
  for(int N=0;N<nl;N++)for(int kl=16;kl<=32;kl+=16)for(int dec=0;dec<2;dec++)for(int A=0;A<5;A++)for(int C=0;C<4;C++){
    size_t n=len[N],m=(n+15)&~15ul;for(int i=0;i<4;i++)j[15-i]=cn[C]>>(8*i);
    if(exact&&!A&&!C)printf("len %zu key %d %s ...\n",n,kl,dec?"dec":"enc");
    gref(key,kl,j,aad,al[A],p,n,c,tag);memset(in,0,8192);memset(out,0x55,8192);memcpy(in,dec?c:p,n);memcpy(in+0x10000,aad,32);flush(in,8192);flush(in+0x10000,64);flush(out,8192);
    memset(t,0,256);t[0]=1u<<24;t[2]=n;t[3]=pin;t[5]=m;t[6]=pout;t[8]=m;if(al[A])t[9]=pin+0x10000;t[12]=al[A];
    t[11]=7<<4|(dec?0:1u<<15)|3u<<13|(kl/8-1)<<16|16u<<24;memcpy(t+13,j,16);memcpy(t+17,key,kl);
    put(MB,t,64);uint32_t s=get(MB,r,40);flush(out,8192);all++;
    int tx=!memcmp(out,dec?p:c,n),tg=!memcmp(r+6,tag,16),over=0;for(size_t i=m;i<8192;i++)if(out[i]!=0x55)over++;
    if(s>>31||!tx||!tg||over){bad++;if(bad<40)printf("key %d %s aad %d len %zu ctr %x: %08x text %d tag %d over %d, r2 %08x r6 %08x want %02x%02x%02x%02x\n",kl,dec?"dec":"enc",al[A],n,cn[C],s,tx,tg,over,r[2],r[6],tag[3],tag[2],tag[1],tag[0]);}}
  printf("gcm %d of %d differ\n",bad,all);if(exact)return;
  // time of a whole message, and which words of the token are enough
  for(int kl=16;kl<=32;kl+=16)for(size_t n=64;n<=65536;n*=4){double v[21];for(int i=0;i<21;i++){memset(t,0,256);t[0]=1u<<24;t[2]=t[5]=t[8]=n;t[3]=pin;t[6]=pout;t[9]=pin+0x10000;t[12]=13;t[11]=7<<4|1u<<15|3u<<13|(kl/8-1)<<16|16u<<24;memcpy(t+13,j,16);memcpy(t+17,key,kl);double a=now();put(MB,t,26);uint32_t s=get(MB,r,10);v[i]=s>>31?-1:now()-a;}printf("gcm%d %zu: %.2f us\n",kl*8,n,med(v,21));}
  // hash of whole blocks from a given state, the state back: words 8.. in, 2.. out
  for(int al2=1;al2<=3;al2+=2){int w=al2==1?5:8;for(int i=0;i<8192;i++)in[i]=i*3;flush(in,8192);memset(t,0,256);t[0]=2u<<24;t[2]=t[5]=1024;t[3]=pin;t[6]=al2|1u<<5;put(MB,t,26);uint32_t a=get(MB,r,12);
    uint32_t mid[16];memcpy(mid,r,64);memset(t,0,256);t[0]=2u<<24;t[2]=t[5]=1024;t[3]=pin+1024;t[6]=al2|3u<<4;memcpy(t+8,mid+2,w*4);put(MB,t,26);uint32_t b=get(MB,r,12);
    memset(t,0,256);t[0]=2u<<24;t[2]=t[5]=2048;t[3]=pin;t[6]=al2|1u<<5;uint32_t q[64];put(MB,t,26);uint32_t c2=get(MB,q,12);
    printf("hash %d in two parts: %08x %08x %08x %s, state",al2,a,b,c2,memcmp(r+2,q+2,w*4)?"DIFF":"same");for(int i=0;i<w;i++)printf(" %08x",mid[2+i]);puts("");}
}
// The five resets and the firmware again, as boot/optee/main.c does: does a hung engine come back?
static int recover(int f,const char*name){static uint32_t fw[78528/4];FILE*q=fopen(name,"rb");if(!q||fread(fw,1,78528,q)!=78528||fw[0]!=0xcf000000)die("firmware file");
  volatile uint8_t*P=mmap(0,0x1000,PROT_READ|PROT_WRITE,MAP_SHARED,f,0x4870000);volatile uint8_t*E=mmap(0,0x18000,PROT_READ|PROT_WRITE,MAP_SHARED,f,BASE);if(P==MAP_FAILED||E==MAP_FAILED)die("mmap");
#define W(b,o) (*(volatile uint32_t*)((b)+(o)))
  double a=now();printf("before: status %08x ctrl %08x resets %08x\n",W(E,0x3fe0),W(E,CTRL),W(P,0x18));
  W(P,0xd8)=0x1f0;printf("in reset: %08x\n",W(P,0x18));usleep(20);W(P,0xdc)=0x1f0;usleep(20);
  uint32_t s;double b=now();while((s=W(E,0x3fe0))&0x100||!(s&(0x200|1u<<31)))if(now()-b>200000){printf("no start: %08x\n",s);return 1;}
  printf("after reset: status %08x ctrl %08x\n",s,W(E,CTRL));if((s&(1u<<31|0x200))!=0x200)return 1;
  if(!(s&(1<<20|1<<22|1<<23))){W(E,CTRL)=4;if(!(W(E,CTRL)&4)||W(E,CTRL)&3){printf("mailbox 1: %08x\n",W(E,CTRL));return 1;}
    for(int o=0;o<256;o+=4)W(E,o)=fw[o/4];__asm__("dsb sy");W(E,CTRL)=1;W(E,CTRL)=8;
    for(int o=0x4000;o<0x17800;o+=4){int i=256+o-0x4000;W(E,o)=i<78528?fw[i/4]:0;}__asm__("dsb sy");W(E,0x3fe0)=1<<20;}
  b=now();while(!((s=W(E,0x3fe0))&(1u<<22|1u<<31)))if(now()-b>500000)break;
  printf("recovered: status %08x ctrl %08x, %s, %.0f us\n",s,W(E,CTRL),(s&0x80c00200)==0xc00200?"accepted":"REJECTED",now()-a);return (s&0x80c00200)!=0xc00200;}
// --- where the token takes the associated data and, for decryption, the expected tag ---
static uint32_t gsend(uint32_t*t,uint32_t*r){put(MB,t,64);return get(MB,r,40);}
static void gbase(uint32_t*t,int dec){memset(t,0,256);t[0]=1u<<24;t[2]=t[5]=t[8]=64;t[3]=pin;t[6]=pout;t[11]=7<<4|(dec?0:1u<<15)|3u<<13|1u<<16|16u<<24;memcpy(t+13,iv,12);t[16]=1u<<24;memcpy(t+17,key,16);}
static void scan(int mem){alloc(mem,1<<20);uint8_t p[64],c[64],t0[16],t1[16],j[16],aad[16];uint32_t t[64],r[64],b[64];int n=0;
  for(int i=0;i<64;i++)p[i]=i*5;for(int i=0;i<16;i++)aad[i]=77+i;memcpy(j,iv,12);j[12]=j[13]=j[14]=0;j[15]=1;gref(key,16,j,aad,0,p,64,c,t0);gref(key,16,j,aad,16,p,64,c,t1);
  memcpy(in,p,64);memcpy(in+64,c,64);memcpy(in+0x10000,aad,16);flush(in,4096);flush(in+0x10000,64);uint32_t A=pin+0x10000;
#define SAY(...) do{if(n++<120)printf(__VA_ARGS__);}while(0)
  gbase(t,0);gsend(t,b);printf("no aad: %08x tag %s\n",b[0],memcmp(b+6,t0,16)?"WRONG":"right");
  // encryption: anything that changes the status or the tag
#define TRY(name,x,y) do{uint32_t s=gsend(t,r);if(!memcmp(r+6,t1,16))SAY("AAD FOUND: %s %d %d\n",name,x,y);else if(s>>24||memcmp(r+6,b+6,16))SAY("%s %d %d: %08x tag %08x\n",name,x,y,s,r[6]);}while(0)
  static const int bits[]={0,8,9,10,12,18,19,20,21,22,23,29,30,31};
  for(int k=0;k<14;k++){int e=bits[k];gbase(t,0);t[11]|=e?1u<<e:0;t[9]=A;TRY("bit alone",e,0);t[12]=16;TRY("bit, w12=16",e,0);t[12]=16u<<16;TRY("bit, w12 high",e,0);t[12]=0;for(int i=25;i<64;i++)t[i]=16;TRY("bit, w25+ =16",e,0);for(int i=25;i<64;i++)t[i]=i&1?A:0;TRY("bit, w25+ odd = address",e,0);for(int i=25;i<64;i++)t[i]=i&1?0:A;TRY("bit, w25+ even = address",e,0);}
  for(int w=2;w<64;w++){if((w>1&&w<9)||(w>12&&w<21)||w==11)continue;for(int s=0;s<32;s+=4){gbase(t,0);t[9]=A;t[w]=(w==9?A:0)|16u<<s;TRY("16 in word, shift",w,s);}}
  for(int m=0;m<4;m++)for(int e=0;e<16;e++){gbase(t,0);t[11]=(t[11]&~(3u<<13))|m<<13|e<<20;t[9]=A;t[12]=16;TRY("mode, w11 20-23",m,e);}
  // decryption: does it give the tag, or take one
  memcpy(in,c,64);flush(in,64);int seen[256]={0};
  for(uint32_t v=0;v<65536;v++){gbase(t,1);t[11]=7<<4|1u<<16|(v&3)<<13|(v>>2)<<18;uint32_t s=gsend(t,r);int hit=0;for(int i=1;i<37;i++)if(!memcmp(r+i,t0,16))hit=i;if(seen[s>>24]++<2||hit)SAY("dec w11 %08x: %08x tag at r%d\n",t[11],s,hit);}
  for(int i=0;i<256;i++)if(seen[i])printf(" %02x*%d",i,seen[i]);puts(" (codes of decryption)");
  for(int w=20;w<61;w++){if(w<25)continue;gbase(t,1);memcpy(t+w,t0,16);uint32_t s=gsend(t,r);if(!(s>>24))SAY("dec takes the tag at word %d: %08x\n",w,s);}
  gbase(t,1);memcpy(in+0x20000,t0,16);flush(in+0x20000,64);t[9]=pin+0x20000;printf("dec, tag address in word 9: %08x\n",gsend(t,r));
  for(int w=25;w<63;w++){gbase(t,1);t[w]=pin+0x20000;uint32_t s=gsend(t,r);if(!(s>>24))SAY("dec takes the tag address at word %d: %08x\n",w,s);}
  // the text and the tag together, as one input
  memcpy(in+64,t0,16);flush(in,128);gbase(t,1);t[5]=80;printf("dec, tag behind the text: %08x\n",gsend(t,r));t[2]=80;t[8]=80;printf("dec, tag in the length too: %08x\n",gsend(t,r));}
static void scan2(int mem){alloc(mem,1<<20);uint8_t p[64],c[64],t0[16],t1[16],j[16],aad[32];uint32_t t[64],r[64];
  for(int i=0;i<64;i++)p[i]=i*5;for(int i=0;i<32;i++)aad[i]=77+i;memcpy(j,iv,12);j[12]=j[13]=j[14]=0;j[15]=1;gref(key,16,j,aad,0,p,64,c,t0);
  memcpy(in,p,64);memcpy(in+0x10000,aad,32);flush(in,4096);flush(in+0x10000,64);uint32_t A=pin+0x10000;
#define DEAD(s) do{if((s)>>24==0x81){printf("dead at this one\n");return;}}while(0)
  static const int al[]={16,32,4,12,13,5,1};
  for(int i=0;i<7;i++){printf("aad %d ...",al[i]);gref(key,16,j,aad,al[i],p,64,c,t1);gbase(t,0);t[9]=A;t[25]=al[i];uint32_t s=gsend(t,r);printf(" %08x tag %s\n",s,memcmp(r+6,t1,16)?"WRONG":"right");DEAD(s);}
  memcpy(in,c,64);flush(in,64);gref(key,16,j,aad,16,p,64,c,t1);int n=0;
  for(int a=0;a<2;a++)for(int w=26;w<61;w++)for(int swap=0;swap<2;swap++){gbase(t,1);if(a){t[9]=A;t[25]=16;}uint8_t x[16];for(int i=0;i<16;i++)x[i]=(a?t1:t0)[swap?i^3:i];memcpy(t+w,x,16);flush(out,64);uint32_t s=gsend(t,r);flush(out,64);
    if(!(s>>24)){printf("dec aad %d: tag at word %d swap %d: %08x text %s",a*16,w,swap,s,memcmp(out,p,64)?"WRONG":"right");((uint8_t*)(t+w))[5]^=1;s=gsend(t,r);printf(", a wrong tag: %08x\n",s);}else if(s>>24!=0x92&&n++<20)printf("dec aad %d word %d: %08x\n",a*16,w,s);DEAD(s);}
  // no tag asked for: what comes back
  for(int m=0;m<4;m++)for(int l=0;l<17;l+=(l?4:4)){gbase(t,1);t[11]=7<<4|1u<<16|m<<13|(uint32_t)l<<24;uint32_t s=gsend(t,r);flush(out,64);printf("dec mode %d tag length %d: %08x text %s r2 %08x r6 %08x %08x %08x %08x (tag %08x)\n",m,l,s,memcmp(out,p,64)?"WRONG":"right",r[2],r[6],r[7],r[8],r[9],*(uint32_t*)t0);DEAD(s);}}
// --- HMAC-SHA1 of a packet without hashing the key each time: from the inner state, and with the key in the engine's asset store ---
static double hrun(uint32_t*t,uint32_t*r){double v[41];for(int i=0;i<41;i++){double a=now();put(MB,t,64);uint32_t s=get(MB,r,16);v[i]=now()-a;if(s>>24)return -(double)(s>>24);}return med(v,41);}
typedef struct{unsigned h[5],nl,nh;unsigned char d[64];unsigned n;}SHA1C;int SHA1_Init(SHA1C*);int SHA1_Update(SHA1C*,const void*,size_t);
static void hmacs(int mem){alloc(mem,1<<20);static const int len[]={64,192,1216,4096};uint32_t t[64],r[64];uint8_t k[64],ref[64],pad[64];unsigned u;
  for(int i=0;i<8192;i++)in[i]=i*13+(i>>8);memset(k,0,64);for(int i=0;i<20;i++)k[i]=key[i]+3;memcpy(in+0x10000,k,20);flush(in,8192);flush(in+0x10000,64);
  SHA1C ic,oc;for(int i=0;i<64;i++)pad[i]=k[i]^0x36;SHA1_Init(&ic);SHA1_Update(&ic,pad,64);for(int i=0;i<64;i++)pad[i]=k[i]^0x5c;SHA1_Init(&oc);SHA1_Update(&oc,pad,64);
  uint32_t asset=0;memset(t,0,256);t[0]=7u<<24|1u<<28;t[2]=1|1u<<26|1u<<27;t[4]=20|1u<<28;put(MB,t,64);uint32_t s=get(MB,r,16);printf("asset create %08x id %08x\n",s,r[1]);
  if(!(s>>31)){asset=r[1];memset(t,0,256);t[0]=7u<<24|2u<<28;t[2]=asset;t[3]=1u<<27|20;t[4]=pin+0x10000;put(MB,t,64);s=get(MB,r,16);printf("asset load %08x\n",s);}
  for(int l=0;l<4;l++){int n=len[l];const EVP_MD*md=EVP_get_digestbyname("SHA1");HMAC(md,k,20,in,n,ref,&u);
#define H(name) do{double x=hrun(t,r);printf("%5d %-46s %7.2f us %s\n",n,name,x,x<0?"rejected":!memcmp(r+2,ref,20)?"right":"WRONG");if(x==-0x81)return;}while(0)
#define BASE_(f) memset(t,0,256);t[0]=3u<<24;t[2]=t[5]=n;t[3]=pin;t[6]=1|(f);t[24]=n
#define STATE for(int i=0;i<5;i++)t[8+i]=__builtin_bswap32(ic.h[i])
    memset(t,0,256);t[0]=2u<<24;t[2]=t[5]=n;t[3]=pin;t[6]=1|3u<<4;STATE;{double x=hrun(t,r);printf("%5d %-46s %7.2f us\n",n,"sha1 of whole blocks from the inner state",x);}
    BASE_(20u<<16);memcpy(t+28,k,20);H("hmac, key in the token");
    for(int add=0;add<=64;add+=64){char m[64];BASE_(20u<<16|1u<<4);STATE;memcpy(t+28,k,20);t[24]=n+add;sprintf(m,"hmac from the inner state, key, total +%d",add);H(m);
      BASE_(1u<<4);STATE;t[24]=n+add;sprintf(m,"hmac from the inner state, no key, total +%d",add);H(m);}
    if(asset){BASE_(1u<<8);t[28]=asset;H("hmac, key in the asset store");BASE_(20u<<16|1u<<8);t[28]=asset;H("hmac, key in the asset store, its length");
      for(int add=0;add<=64;add+=64){char m[64];BASE_(20u<<16|1u<<8|1u<<4);STATE;t[28]=asset;t[24]=n+add;sprintf(m,"hmac from the inner state, asset key, +%d",add);H(m);}}
    memset(t,0,256);t[0]=2u<<24;t[2]=t[5]=64;t[3]=pin;t[6]=1|3u<<4;for(int i=0;i<5;i++)t[8+i]=__builtin_bswap32(oc.h[i]);if(!l){double x=hrun(t,r);printf("%5d %-46s %7.2f us\n",64,"the outer hash as a request of its own",x);
      double v[41];for(int i=0;i<41;i++){double a=now();for(int j=0;j<100;j++){SHA1C c=oc;SHA1_Update(&c,ref,64);__asm__(""::"r"(&c):"memory");}v[i]=(now()-a)/100;}printf("%5d %-46s %7.2f us\n",64,"the outer hash on the CPU",med(v,41));}}
  if(asset){memset(t,0,256);t[0]=7u<<24|3u<<28;t[2]=asset;put(MB,t,64);printf("asset delete %08x\n",get(MB,r,16));}}
int main(int argc,char**argv){
  signal(SIGINT,SIG_IGN);signal(SIGTERM,SIG_IGN);signal(SIGHUP,SIG_IGN);signal(SIGPIPE,SIG_IGN);setvbuf(stdout,0,_IOLBF,0);
  if(argc<2){printf("eip130-bench info | all | more | gcm | gcmx | recover FIRMWARE\n");return 0;}
  if(!strcmp(argv[1],"ref")){gcm(-1,0);return 0;}
  int f=open("/dev/mem",O_RDWR|O_SYNC);int mem=open("/dev/mem",O_RDONLY);if(f<0||mem<0)die("open");
  if(!strcmp(argv[1],"recover"))return recover(f,argv[2]);
  R=mmap(0,0x4000,PROT_READ|PROT_WRITE,MAP_SHARED,f,BASE);if(R==MAP_FAILED)die("mmap");
  uint32_t st=RD(0x3fe0);printf("module %08x ctrl %08x lockout %08x options %08x %08x\n",st,RD(CTRL),RD(0x3f10),RD(0x3ff8),RD(0x3ffc));
  if((st&0xc00200)!=0xc00200||st>>31)die("firmware");
  RD(CTRL)=4u<<SH;if(!(RD(CTRL)&(4u<<SH)))die("link");linked=1;
  if(RD(CTRL)&(2u<<SH))RD(CTRL)=2u<<SH;
  uint32_t t[64],r[64];
  memset(t,0,256);t[0]=15u<<24;printf("sysinfo %d:",xchg(t,r,64));for(int i=0;i<16;i++)printf(" %08x",r[i]);puts("");
  double a[64],b[64],c[64];
  for(int i=0;i<64;i++){memset(t,0,256);xchg(t,r,1);a[i]=tw;b[i]=te;c[i]=tr;}
  printf("nop token: write %.2f engine %.2f read1 %.2f us\n",med(a,64),med(b,64),med(c,64));
  if(!strcmp(argv[1],"info")){RD(CTRL)=8u<<SH;return 0;}
  if(!strcmp(argv[1],"more")){more(mem);printf("end module %08x ctrl %08x\n",RD(0x3fe0),RD(CTRL));RD(CTRL)=8u<<SH;return 0;}
  if(!strncmp(argv[1],"gcm",3)){gcm(mem,argv[1][3]);printf("end module %08x ctrl %08x\n",RD(0x3fe0),RD(CTRL));RD(CTRL)=8u<<SH;return 0;}
  if(!strcmp(argv[1],"hmac")){hmacs(mem);printf("end module %08x ctrl %08x\n",RD(0x3fe0),RD(CTRL));RD(CTRL)=8u<<SH;return 0;}
  if(!strcmp(argv[1],"scan2")){scan2(mem);printf("end module %08x ctrl %08x\n",RD(0x3fe0),RD(CTRL));RD(CTRL)=8u<<SH;return 0;}
  if(!strcmp(argv[1],"scan")){scan(mem);printf("end module %08x ctrl %08x\n",RD(0x3fe0),RD(CTRL));RD(CTRL)=8u<<SH;return 0;}
  alloc(mem,1<<20);
  for(size_t i=0;i<cap;i++)in[i]=i*131+(i>>8);
  static const size_t sz[]={16,64,256,512,1024,1216,2048,4096,8192,16384,65536,262144,1<<20};
  printf("%-15s %8s %8s %8s %8s %8s %8s %8s  ok\n","op","bytes","write","engine","read","cache","total","cpu");
  for(size_t k=0;k<sizeof ops/sizeof*ops;k++){const struct op*o=ops+k;
    EVP_CIPHER_CTX*cc=EVP_CIPHER_CTX_new();EVP_MD_CTX*mc=EVP_MD_CTX_new();const EVP_MD*md=o->kind?EVP_get_digestbyname(o->ossl):0;
    uint8_t ks[64];memcpy(ks,key,64);if(!o->kind){EVP_CIPHER*e=EVP_CIPHER_fetch(0,o->ossl,0);if(!EVP_EncryptInit_ex(cc,e,0,ks,iv)){printf("%s: no CPU version\n",o->n);continue;}EVP_CIPHER_CTX_set_padding(cc,0);}
    for(size_t s=0;s<sizeof sz/sizeof*sz&&sz[s]<=cap;s++){size_t n=sz[s];int N=n<=4096?41:n<=65536?11:5;double w[64],e[64],d[64],h[64],q[64];int rc=0;
      for(int i=0;i<N;i++){token(t,o,n);
        // the CPU owns the output: clean and drop its lines before the engine writes
        double t0=now();flush(in,n);if(!o->kind)flush(out,n);double t1=now();
        rc=xchg(t,r,o->kind?2+dlen(o)/4:1);if(rc)break;
        double t2=now();if(!o->kind)flush(out,n);h[i]=t1-t0+now()-t2;w[i]=tw;e[i]=te;d[i]=tr;}
      if(rc){printf("%-15s %8zu rejected %d (%08x)\n",o->n,n,rc,r[0]);break;}
      cpu(o,n,cc,mc,md);
      for(int i=0;i<N;i++){double t0=now();cpu(o,n,cc,mc,md);q[i]=now()-t0;}
      int ok=!memcmp(ref,o->kind?(uint8_t*)(r+2):out,o->kind?(size_t)dlen(o):n);
      double W=med(w,N),E=med(e,N),D=med(d,N),H=med(h,N);
      printf("%-15s %8zu %8.2f %8.2f %8.2f %8.2f %8.2f %8.2f  %s\n",o->n,n,W,E,D,H,W+E+D+H,med(q,N),ok?"ok":"DIFF");
    }}
  // GCM and CCM: which form of the token this firmware takes, no associated data
  for(int g=0;g<4;g++){struct op o={"",0,0,7,16,""};token(t,&o,64);t[11]|=g<<13;flush(in,64);flush(out,64);int rc=xchg(t,r,64);flush(out,64);
    printf("gcm mode bits %d: %d r",g,rc);for(int i=0;i<12;i++)printf(" %08x",r[i]);printf(" out %02x%02x%02x%02x\n",out[0],out[1],out[2],out[3]);}
  uint8_t tag[16];int l;EVP_CIPHER_CTX*g=EVP_CIPHER_CTX_new();EVP_EncryptInit_ex(g,EVP_CIPHER_fetch(0,"AES-128-GCM",0),0,key,iv);EVP_EncryptUpdate(g,ref,&l,in,64);EVP_EncryptFinal_ex(g,ref+64,&l);EVP_CIPHER_CTX_ctrl(g,0x10,16,tag);
  printf("gcm expected out %02x%02x%02x%02x tag",ref[0],ref[1],ref[2],ref[3]);for(int i=0;i<16;i++)printf("%02x",tag[i]);puts("");
  printf("end module %08x ctrl %08x\n",RD(0x3fe0),RD(CTRL));RD(CTRL)=8u<<SH;return 0;}
