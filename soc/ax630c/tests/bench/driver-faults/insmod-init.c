static long sys(long n,long a,long b,long c,long d,long e){register long x8 asm("x8")=n,x0 asm("x0")=a,x1 asm("x1")=b,x2 asm("x2")=c,x3 asm("x3")=d,x4 asm("x4")=e;asm volatile("svc 0":"+r"(x0):"r"(x8),"r"(x1),"r"(x2),"r"(x3),"r"(x4):"memory");return x0;}
static void one(const char*p){long f=sys(56,-100,(long)"/a.ko",0,0,0);long r=sys(273,f,(long)p,0,0,0);const char*m=r==-11?"INSMOD EAGAIN\n":"INSMOD OTHER\n";sys(64,1,(long)m,14-(r!=-11),0,0);sys(57,f,0,0,0,0);}
__attribute__((used))void m(void){one("");one("seconds=2 which=0");one("seconds=2 which=1");one("seconds=2 which=1 software=1");sys(142,0xfee1dead,672274793,0x4321fedc,0,0);for(;;);}
asm(".globl _start\n_start: mov x9,sp\nand sp,x9,#-16\nbl m\n");
