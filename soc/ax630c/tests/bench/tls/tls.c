// TLS records through libssl as the web server makes them: time and CPU per record, and how much one CPU could carry.
// tls [ms per point]; run from /run as root (the engine's device is root's), pins itself to CPU 0.
#define _GNU_SOURCE
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static double thread_us(void){struct timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static volatile unsigned long left;static volatile int stop;
static void*idler(void*x){(void)x;struct sched_param p={0};pthread_setschedparam(pthread_self(),SCHED_IDLE,&p);while(!stop)left++;return 0;}
static void die(const char*s){printf("FATAL %s\n",s);ERR_print_errors_fp(stdout);exit(1);}
static X509*crt;static EVP_PKEY*key;
static void cert(void){key=EVP_EC_gen("P-256");crt=X509_new();ASN1_INTEGER_set(X509_get_serialNumber(crt),1);X509_gmtime_adj(X509_getm_notBefore(crt),0);X509_gmtime_adj(X509_getm_notAfter(crt),86400);X509_set_pubkey(crt,key);X509_sign(crt,key,EVP_sha256());}
struct pair{SSL*s,*c;BIO*toc,*tos;};
static struct pair connect_(int dtls,const char*suite){SSL_CTX*a=SSL_CTX_new(dtls?DTLS_server_method():TLS_server_method()),*b=SSL_CTX_new(dtls?DTLS_client_method():TLS_client_method());
  SSL_CTX_use_certificate(a,crt);SSL_CTX_use_PrivateKey(a,key);
  if(!strncmp(suite,"TLS_",4)){SSL_CTX_set_min_proto_version(a,TLS1_3_VERSION);SSL_CTX_set_ciphersuites(a,suite);SSL_CTX_set_ciphersuites(b,suite);}
  else{SSL_CTX_set_max_proto_version(a,TLS1_2_VERSION);if(!SSL_CTX_set_cipher_list(a,suite)||!SSL_CTX_set_cipher_list(b,suite))die(suite);}
  SSL_CTX_set_num_tickets(a,0);struct pair p={SSL_new(a),SSL_new(b),BIO_new(BIO_s_mem()),BIO_new(BIO_s_mem())};
  BIO_set_mem_eof_return(p.toc,-1);BIO_set_mem_eof_return(p.tos,-1);BIO_up_ref(p.toc);BIO_up_ref(p.tos);
  SSL_set_bio(p.s,p.tos,p.toc);SSL_set_bio(p.c,p.toc,p.tos);SSL_set_accept_state(p.s);SSL_set_connect_state(p.c);
  for(int i=0;i<20;i++){SSL_do_handshake(p.c);SSL_do_handshake(p.s);if(SSL_is_init_finished(p.s)&&SSL_is_init_finished(p.c)){if(strcmp(SSL_get_cipher_name(p.s),suite))die("another cipher");return p;}}
  die("handshake");return p;}
static double full;// idle counts per us
static unsigned char in[16384],out[16384];
// kind 0: the server seals n bytes; 1: it opens them. us and CPU us per record, least of the thread's own clock too.
static void measure(struct pair*p,int kind,int n,double ms,double*us,double*cpu,double*own){double t=0,o=0;unsigned long l=0;int c=0;double end=now()+ms*1000;
  do{int batch=16384/n<4?4:16384/n>16?16:16384/n;// as much as the server hands over at once
    if(!kind){double a=now(),q=thread_us();unsigned long x=left;for(int i=0;i<batch;i++)if(SSL_write(p->s,in,n)!=n)die("write");l+=left-x;o+=thread_us()-q;t+=now()-a;
      for(int i=0;i<batch;i++)if(SSL_read(p->c,out,n)!=n||memcmp(out,in,n))die("the client got other bytes");}
    else{for(int i=0;i<batch;i++)if(SSL_write(p->c,in,n)!=n)die("write");double a=now(),q=thread_us();unsigned long x=left;for(int i=0;i<batch;i++)if(SSL_read(p->s,out,n)!=n)die("read");l+=left-x;o+=thread_us()-q;t+=now()-a;}
    c+=batch;}while(now()<end);
  *us=t/c;*cpu=(t-l/full)/c;*own=o/c;}
static const char*suites[]={"TLS_CHACHA20_POLY1305_SHA256","TLS_AES_128_GCM_SHA256","TLS_AES_256_GCM_SHA384"};
static const int sizes[]={64,128,256,384,512,768,1024,1400,2048,4096,8192,16384};
static void table(double ms,const char*who){cert();for(size_t i=0;i<sizeof in;i++)in[i]=i*31;
  pthread_t t;pthread_create(&t,0,idler,0);usleep(100000);unsigned long l=left;double a=now();usleep(300000);full=(left-l)/(now()-a);
  for(int s=0;s<3;s++){struct pair p=connect_(0,suites[s]);for(unsigned i=0;i<sizeof sizes/sizeof*sizes;i++){int n=sizes[i];double v[6];measure(&p,0,n,ms,v,v+1,v+2);measure(&p,1,n,ms,v+3,v+4,v+5);
    printf("%-8s %-12s %6d | seal %7.2f / %7.2f us, %6.1f MB/s | open %7.2f / %7.2f us, %6.1f MB/s\n",who,s?s>1?"aes256-gcm":"aes128-gcm":"chacha20",n,v[0],v[1],n/v[0],v[3],v[4],n/v[3]);}}
  stop=1;pthread_join(t,0);}
int main(int c,char**v){double ms=c>1?atof(v[1]):60;setvbuf(stdout,0,_IOLBF,0);cpu_set_t s;CPU_ZERO(&s);CPU_SET(0,&s);sched_setaffinity(0,sizeof s,&s);
  printf("per record: whole / CPU busy\n");
  // Without root libcrypto cannot open the engine's device: the CPU alone.
  if(!fork()){if(setgid(65534)||setuid(65534))_exit(1);table(ms,"cpu");_exit(0);}wait(0);
  if(!fork()){table(ms,"system");_exit(0);}wait(0);return 0;}
