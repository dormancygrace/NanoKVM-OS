#include "node/Constants.hpp"
#include "node/AES.hpp"
#include "node/Salsa20.hpp"
#include "node/Poly1305.hpp"
#include <cstdio>
#include <ctime>
using namespace ZeroTier;
static double now(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
int main(){
 static uint8_t in[1408],out[1408],key[32]={1,2,3},ks[1408+64],tag[16];
 AES k0(key),k1(key+0); 
 for(int r=0;r<2;r++){
 int n=0;double t=now();
 while(now()-t<1){AES::GMACSIVEncryptor e(k0,k1);e.init(n,out);e.update1(in,1400);e.finish1();e.update2(in,1400);e.finish2();n++;}
 printf("AES-GMAC-SIV 1400: %.1f MB/s\n",n*1400/1e6/(now()-t));
 n=0;t=now();
 while(now()-t<1){Salsa20 s(key,&n);s.crypt12(in,ks,64);s.crypt12(in,out,1400);Poly1305::compute(tag,out,1400,ks);n++;}
 printf("Salsa20/12-Poly1305 1400: %.1f MB/s\n",n*1400/1e6/(now()-t));}
}
