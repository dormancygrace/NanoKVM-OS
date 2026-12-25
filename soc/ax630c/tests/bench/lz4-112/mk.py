"""mk.py IMAGE CLI OUT: the image as raw LZ4 blocks of 4 MiB, from an LZ4 frame that the command made."""
import sys,subprocess,struct
raw=open(sys.argv[1],'rb').read(); f=subprocess.run([sys.argv[2],'-12','-B7','-BI','--no-frame-crc','-c','-q',sys.argv[1]],capture_output=True,check=True).stdout
flg=f[4]; p=7+(8 if flg&8 else 0); out=b''; off=0; tot=0
while True:
    n=struct.unpack_from('<I',f,p)[0]; p+=4
    if not n: break
    assert not n>>31; b=f[p:p+n]; p+=n; r=min(4<<20,len(raw)-off); off+=r; tot+=n
    out+=struct.pack('<II',r,n)+b+bytes(-n%8)
assert off==len(raw); open(sys.argv[3],'wb').write(out); print(sys.argv[2],len(raw),tot)
