#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lz4.h"
#include "lz4hc.h"
int K_safe(const char*,char*,int,int),K_partial(const char*,char*,int,int,int),K_fast(const char*,char*,int),K_dict(const char*,char*,int,int,const char*,int),K_fdict(const char*,char*,int,const char*,int);
int K_set(LZ4_streamDecode_t*,const char*,int),K_cont(LZ4_streamDecode_t*,const char*,char*,int,int);
static unsigned long s=1;static unsigned R(void){s^=s<<13;s^=s>>7;s^=s<<17;return s>>11;}
#define CK(c) do{if(!(c)){printf("FAIL %s it %d n %d\n",#c,it,n);return 1;}}while(0)
int main(int ac,char**av){int N=atoi(av[1]);long rej=0,diff=0;
for(int it=0;it<N;it++){int n=1+R()%(it%8?6000:200000);char*src=malloc(n);int m=R()%5;
 for(int i=0;i<n;){int l=1+R()%(m<2?20:300);if(l>n-i)l=n-i;if(i&&R()%4){int o=1+R()%(R()%2?8:(i>65535?65535:i));if(o>i)o=i;while(l--){src[i]=src[i-o];i++;}}else while(l--)src[i++]=R();}
 int cap=LZ4_compressBound(n);char*c=malloc(cap);int k=it&1?LZ4_compress_default(src,c,n,cap):LZ4_compress_HC(src,c,n,cap,9);
 char*in=malloc(k);memcpy(in,c,k);char*o=malloc(n);memset(o,7,n);
 CK(K_safe(in,o,k,n)==n&&!memcmp(o,src,n));memset(o,7,n);CK(K_fast(in,o,n)==k&&!memcmp(o,src,n));
 int t=1+R()%n;char*p=malloc(t);CK(K_partial(in,p,k,t,t)==t&&!memcmp(p,src,t));free(p);
 /* in place, as erofs does */
 {int mg=(k>>8)+32;if(k<n){char*b=malloc(n+mg);memcpy(b+n+mg-k,in,k);CK(K_safe(b+n+mg-k,b,k,n)==n&&!memcmp(b,src,n));free(b);}}
 /* dictionary, apart and just ahead */
 if(n>200){int d=n/3;LZ4_stream_t*st=LZ4_createStream();LZ4_loadDict(st,src,d);int kk=LZ4_compress_fast_continue(st,src+d,c,n-d,cap,1);LZ4_freeStream(st);
  char*ii=malloc(kk);memcpy(ii,c,kk);char*dd=malloc(d);memcpy(dd,src,d);char*oo=malloc(n-d);
  CK(K_dict(ii,oo,kk,n-d,dd,d)==n-d&&!memcmp(oo,src+d,n-d));CK(K_fdict(ii,oo,n-d,dd,d)==kk&&!memcmp(oo,src+d,n-d));
  char*w=malloc(n);memcpy(w,src,d);CK(K_dict(ii,w+d,kk,n-d,w,d)==n-d&&!memcmp(w,src,n));
  LZ4_streamDecode_t sd;K_set(&sd,w,d);memset(w+d,1,n-d);CK(K_cont(&sd,ii,w+d,kk,n-d)==n-d&&!memcmp(w,src,n));free(w);free(oo);free(dd);
  for(int z=0;z<4;z++){ii[R()%kk]=R();} char*a=malloc(n-d);char*dd2=malloc(d);memcpy(dd2,src,d);int x=K_dict(ii,a,kk,n-d,dd2,d);free(a);free(dd2);free(ii);(void)x;}
 /* broken input: same answer as upstream, nothing read or written outside */
 for(int z=0;z<6;z++){memcpy(in,c,0);int kk=k;char*b;{char*full=malloc(k);LZ4_compress_default(src,c,n,cap);kk=1+R()%(k<cap?k:cap);if(z&1)kk=k;b=malloc(kk);memcpy(b,c,kk<=cap?kk:cap);free(full);}
  for(int q=R()%4;q>=0;q--)b[R()%kk]=R();int oc=R()%3?n:1+R()%n;char*a=malloc(oc),*u=malloc(oc);memset(a,3,oc);memset(u,3,oc);
  int x=K_safe(b,a,kk,oc),y=LZ4_decompress_safe(b,u,kk,oc);CK(x==y||(x<0&&y<0));if(x<0)rej++;else CK(!memcmp(a,u,x));
  int tt=1+R()%oc;memset(a,3,oc);memset(u,3,oc);x=K_partial(b,a,kk,tt,oc);y=LZ4_decompress_safe_partial(b,u,kk,tt,oc);CK(x==y||(x<0&&y<0));if(x>0)CK(!memcmp(a,u,x));
  free(a);free(u);free(b);}
 free(in);free(o);free(c);free(src);}
printf("ok %d, refused %ld\n",N,rej);}
