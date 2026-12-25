#include "node/Constants.hpp"
#include "node/AES.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
using namespace ZeroTier;
static double clk(int c){timespec t;clock_gettime((clockid_t)c,&t);return t.tv_sec+t.tv_nsec/1e9;}
int main(){ static uint8_t in[2800],out[2800],back[2800],key[64]; for(auto&b:in)b=rand();for(auto&b:key)b=rand(); AES k0(key),k1(key+32); uint32_t sum=0;
 for(int n=0;n<=2800;n+=(n<80?1:37)){ AES::GMACSIVEncryptor e(k0,k1);e.init(n*77ull,out);e.aad(key,11);e.update1(in,n/3);e.update1(in+n/3,n-n/3);e.finish1();e.update2(in,n/2);e.update2(in+n/2,n-n/2);const uint64_t*t=e.finish2();
  uint64_t tag[2]={t[0],t[1]}; AES::GMACSIVDecryptor d(k0,k1);d.init(tag,back);d.aad(key,11);d.update(out,n); if(!d.finish()||memcmp(back,in,n)){printf("bad %d\n",n);return 1;}
  for(int i=0;i<n;i++)sum=sum*31+out[i]; sum=sum*31+(uint32_t)tag[0]+(uint32_t)tag[1]; }
 printf("digest %08x\n",sum);
 for(int n:{100,500,1000,1400}){ double s=clk(CLOCK_MONOTONIC),c=clk(CLOCK_PROCESS_CPUTIME_ID);int k=0; while(clk(CLOCK_MONOTONIC)-s<.5){for(int i=0;i<20;i++){AES::GMACSIVEncryptor e(k0,k1);e.init(k,out);e.update1(in,n);e.finish1();e.update2(in,n);e.finish2();}k+=20;}
  double us=(clk(CLOCK_MONOTONIC)-s)*1e6/k; printf("AES-GMAC-SIV %4d B %6.2f us, cpu %6.2f us, %5.1f MB/s\n",n,us,(clk(CLOCK_PROCESS_CPUTIME_ID)-c)*1e6/k,n/us);} }
