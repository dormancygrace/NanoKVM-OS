"""gp.py: a loop for every prefix of the hot vector blocks of libraries, for neon-cost.c. The block's own order is kept."""
import sys,re,glob
sys.path.insert(0,'/tmp/ne'); exec(open('/tmp/ne/blk.py').read().split("a,b=blocks")[0])
def vec(b,n):
    r=[]
    for l in b:
        l=l.replace('\t',' ',1)
        if not re.search(r'\bv\d+\.|\b[qds]\d+\b',l): continue
        l=re.sub(r'\[(x\d+|sp)(, #-?0x[0-9a-f]+)?(, x\d+)?[^\]]*\](!|, #(0x)?[0-9a-f]+|, x\d+)?$',lambda m:'[x'+('2' if l.startswith('st') else '1')+(', #%d'%(int(re.sub('^, #-?','',m[2]),16)%256//16*16) if m[2] else '')+']',l)
        r.append(re.sub(r'\b([xw])(\d+)\b',lambda m:m[0] if m[0] in('x1','x2') else m[1]+'5',l))
    return r[:n]
want=[('jdcolor-neon','jsimd_ycc_rgb_convert_neon',30,54),('jidctint-neon','jsimd_idct_islow_neon',16,110),('jidctint-neon','jsimd_idct_islow_neon',19,80),('jccolor-neon','jsimd_rgb_ycc_convert_neon',19,70),('jdsample-neon','jsimd_h2v2_fancy_upsample_neon',7,60),('jfdctint-neon','jsimd_fdct_islow_neon',0,100)]
V=[]
for v in 'old','i5':
    for o,f,k,n in want:
        b=blocks(glob.glob('/tmp/ev/%s/j_*%s.c.o'%(v,o))[0])
        c=[b[x] for x in b if x[0].startswith(f) and x[1]==k]
        if not c: c=[max((b[x] for x in b if x[0].startswith(f)),key=len)]
        ls=vec(c[0],n)
        for i in range(2 if v=='i5' else 1,len(ls)+1): V.append(('%s:%s:%d:%d'%(v,o,k,i),ls[:i]))
if __name__=='__main__':
    save=[(8,0),(10,16),(12,32),(14,48)]
    with open('neon-cost.S','w') as f:
        f.write('\t.arch armv8-a+simd\n\t.text\n')
        for i,(n,ls) in enumerate([('add x',['add x4,x4,x3']*64)]+V):
            f.write('\t.balign 64\n\t.globl loop%d\nloop%d:\n\tsub sp,sp,#64\n'%(i,i)+''.join('\tstp d%d,d%d,[sp,#%d]\n'%(r,r+1,o) for r,o in save)+'\t.balign 16\n1:\n'+''.join('\t%s\n'%l for l in ls)+'\tsubs x0,x0,#1\n\tb.ne 1b\n'+''.join('\tldp d%d,d%d,[sp,#%d]\n'%(r,r+1,o) for r,o in save)+'\tadd sp,sp,#64\n\tret\n')
    with open('neon-cost.h','w') as f:
        for i in range(len(V)+1): f.write('extern void loop%d(long,void*,void*,long,long,void*,void*);\n'%i)
        f.write('static const struct { void (*run)(long,void*,void*,long,long,void*,void*); const char *name, *kind; int count; } loops[] = {\n\t{ loop0, "add x", "chain", 64 },\n')
        for i,(n,ls) in enumerate(V,1): f.write('\t{ loop%d, "%s | %s", "prefix", 1 },\n'%(i,n,ls[-1]))
        f.write('};\n')
    print(len(V))
