#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
void neon_salsa(const uint32_t*,uint8_t*,size_t);struct five{uint64_t v[5];};struct two{uint64_t v[2];};struct five neon_poly(const uint64_t*,const uint8_t*,size_t);
void plain_xor(uint32_t*,const uint8_t*,uint8_t*,size_t);
struct five plain_tag(const uint8_t*,const uint8_t*,size_t);
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
int main(void){static uint8_t d[131072],f[64],k[64];uint32_t s[16]={1,2,3,4,5,6,7,8,9};uint64_t r[5]={1234567,2345678,3456789,456789,56789};
 memset(k,5,64);size_t z[]={320,1280,4096,16384,131072};puts("MB/s: bytes, salsa plain, neon, poly1305 plain, neon");
 for(int i=0;i<5;i++){size_t n=z[i];double b[4]={1e9,1e9,1e9,1e9};int reps=2000000/n;
  for(int q=0;q<5;q++)for(int w=0;w<4;w++){double a=now();for(int j=0;j<reps;j++){if(w==0)plain_xor(s,f,d,n);else if(w==1)neon_salsa(s,d,n);else if(w==2)plain_tag(k,d,n);else neon_poly(r,d,n);}a=(now()-a)/reps;if(a<b[w])b[w]=a;}
  printf("%7zu %7.1f %7.1f %7.1f %7.1f\n",n,n/b[0],n/b[1],n/b[2],n/b[3]);}}
