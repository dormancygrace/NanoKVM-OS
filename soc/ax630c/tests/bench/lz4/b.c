#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sched.h>
#include <arm_acle.h>
int ulz4fn(const void *, size_t, void *, size_t *);
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
static uint32_t crc(const uint8_t *p,size_t n){uint32_t c=~0u;while(n>=8){uint64_t v;memcpy(&v,p,8);c=__crc32d(c,v);p+=8;n-=8;}while(n--)c=__crc32b(c,*p++);return ~c;}
int main(int c,char**v){cpu_set_t s;CPU_ZERO(&s);CPU_SET(1,&s);sched_setaffinity(0,sizeof s,&s);
 FILE*f=fopen(v[1],"rb");fseek(f,0,2);size_t n=ftell(f);rewind(f);uint8_t*in=aligned_alloc(4096,(n+8191)&~4095ul);if(fread(in,1,n,f)!=n)return 1;
 size_t cap=32<<20;uint8_t*out=aligned_alloc(4096,cap);memset(out,1,cap);
 for(int i=0;i<5;i++){size_t d=cap;double t=now();int r=ulz4fn(in,n,out,&d);double t2=now();uint32_t k=crc(in,n);double t3=now();
 printf("lz4 %zu -> %zu ret %d: %.1f ms, crc32 of the input %.1f ms (%08x), crc of output %08x\n",n,d,r,t2-t,t3-t2,k,crc(out,d));}}
