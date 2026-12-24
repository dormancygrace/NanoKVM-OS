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
int main(int argc,char**argv){
  signal(SIGINT,SIG_IGN);signal(SIGTERM,SIG_IGN);signal(SIGHUP,SIG_IGN);signal(SIGPIPE,SIG_IGN);setvbuf(stdout,0,_IOLBF,0);
  if(argc<2){printf("eip130-bench info | all | more\n");return 0;}
  int f=open("/dev/mem",O_RDWR|O_SYNC);int mem=open("/dev/mem",O_RDONLY);if(f<0||mem<0)die("open");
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
