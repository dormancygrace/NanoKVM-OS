import sys
out=b''
def add(name,mode,data=b'',rdev=(0,0),ino=[1]):
    global out
    n=name.encode()+b'\0'; ino[0]+=1
    h=b'070701'+b''.join(b'%08x'%x for x in (ino[0],mode,0,0,1,0,len(data),0,0,rdev[0],rdev[1],len(n),0))+n
    out+=h+b'\0'*(-len(h)%4)+data+b'\0'*(-len(data)%4)
add('dev',0o40755); add('dev/console',0o20600,rdev=(5,1)); add('sys',0o40755); add('init',0o100755,open(sys.argv[1],'rb').read()); add('a.ko',0o100644,open(sys.argv[3],'rb').read()); add('TRAILER!!!',0)
open(sys.argv[2],'wb').write(out+b'\0'*(-len(out)%512))
