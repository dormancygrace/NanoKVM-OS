#include "node/Constants.hpp"
#include "node/AES.hpp"
extern "C" {
#include "ghash.h"
}
#include <openssl/aes.h>
extern "C" void ossl_bsaes_ctr32_encrypt_blocks(const unsigned char*,unsigned char*,size_t,const AES_KEY*,const unsigned char[16]);
#include "hwcrypto.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <fcntl.h>
#include <sys/ioctl.h>
static double clk(int c){struct timespec t;clock_gettime((clockid_t)c,&t);return t.tv_sec+t.tv_nsec/1e9;}
template<class F> static void bench(const char*n,int bytes,F f){ f(); int k=0;double s=clk(CLOCK_MONOTONIC),c=clk(CLOCK_PROCESS_CPUTIME_ID),e; do{for(int i=0;i<20;i++)f();k+=20;e=clk(CLOCK_MONOTONIC);}while(e-s<.4); double us=(e-s)*1e6/k; printf("%-22s %5d B  %7.2f us  cpu %7.2f us  %6.1f MB/s\n",n,bytes,us,(clk(CLOCK_PROCESS_CPUTIME_ID)-c)*1e6/k,bytes/us);}
int main(){ static uint8_t in[2048],o1[2048],o2[2048],o3[2048],key[32],iv[16]; for(auto&b:in)b=rand();for(auto&b:key)b=rand();for(int i=0;i<12;i++)iv[i]=rand();
 ZeroTier::AES a(key); AES_KEY ek; AES_set_encrypt_key(key,256,&ek);
 int fd=open("/dev/nanokvm-hwcrypto",O_RDWR); printf("engine fd %d\n",fd);
 auto hw=[&](int n){hwcrypto_request r{};r.version=HWCRYPTO_ABI;r.algorithm=HWCRYPTO_ALG_AES;r.mode=HWCRYPTO_MODE_CTR;r.encrypt=1;r.key_length=32;r.length=n;r.output_length=n;r.input=(uintptr_t)in;r.output=(uintptr_t)o3;memcpy(r.iv,iv,16);memcpy(r.key,key,32);return ioctl(fd,HWCRYPTO_RUN,&r)==0;};
 for(int n:{128,336,512,768,1024,1392,2032}){
  bench("CTR ZeroTier",n,[&]{ZeroTier::AES::CTR c(a);c.init(iv,(uint32_t)0,o1);c.crypt(in,n);c.finish();});
  bench("CTR NEON (OpenSSL)",n,[&]{ossl_bsaes_ctr32_encrypt_blocks(in,o2,n/16,&ek,iv);});
  printf("  same %d",!memcmp(o1,o2,n)); if(fd>=0){bench("CTR engine",n,[&]{hw(n);});printf("  same %d",!memcmp(o1,o3,n));} puts("");
 }
 uint64_t hi=0x66e94bd4ef8a2c3bull,lo=0x884cfa59ca342b2eull; static uint64_t t[512]; mktable(t,hi,lo); NK k; nk_init(&k,hi,lo); uint64_t acc[2]={1,2}; uint8_t tag[16];
 for(int n:{128,1392}){ bench("GHASH table",n,[&]{gh_table(acc,t,in,n/16);}); bench("GHASH NEON",n,[&]{gh_neon(acc,&k,in,n/16);});
  bench("GMAC ZeroTier",n,[&]{ZeroTier::AES::GMAC g(a);g.init(iv);g.update(in,n);g.finish(tag);}); }
 bench("table setup",0,[&]{mktable(t,hi,lo);}); bench("NEON setup",0,[&]{nk_init(&k,hi,lo);});
}
