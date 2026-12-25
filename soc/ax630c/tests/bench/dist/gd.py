"""gd.py: whether a result that is taken early stays available: a loop is 8 times "producer writes v0; K other
operations; consumer reads v0; one other operation", with K from 0 to 5, and the same without the dependence."""
import sys; sys.path.insert(0,'/tmp/ne/x')
from gx import P,C,cons,F
PAIRS=[('umull','umlal-a'),('umull2','umlal-a'),('umull','umlal2-a'),('mul','mla-a'),('fmul','fmla-a'),('fadd','fmla-a'),('uaddl','uadalp-a'),('add','uadalp-a'),('uaddl','umlal-a'),('add','usra-a'),('ushr','usra-a'),('uabd','uaba-a'),
('shrn','shrn2-d'),('sqxtun','sqxtun2-d'),('raddhn','raddhn2-d'),('umull','add'),('umull','shrn'),('umull','addhn'),('add','add'),('add','ushr'),('ushr','add'),('ushr','tbl2-i'),('ushll','mla-n'),('ushll','umlal-n'),('ushll2','umlal-n'),('ld3','ushll'),('ld3-3','ushll'),('ld1','ushll'),('fmul','fadd'),('fmla','fadd')]
SELF=['umlal v0.8h,v20.8b,v21.8b','umlal2 v0.8h,v20.16b,v21.16b','umlal v0.4s,v20.4h,v13.h[1]','umlsl2 v0.4s,v20.8h,v13.h[1]','mla v0.8h,v20.8h,v21.8h','mla v0.8h,v20.8h,v13.h[1]','fmla v0.4s,v20.4s,v21.4s','fmla v0.4s,v20.4s,v13.s[1]','uadalp v0.4s,v20.8h','uaba v0.16b,v20.16b,v21.16b','uabal v0.8h,v20.8b,v21.8b','usra v0.8h,v20.8h,#3']
MERGE={'bsl','usra','mla','umlal','fmla'}
V=[]
for p,c in PAIRS:
    for k in range(6):
        for dep in (1,0): V.append(('%s > %s +%d%s'%(p,c,k,'' if dep else ' free'),[P[p]]+[F]*k+[cons(c,dep),F]))
for s in SELF:
    for k in range(6):
        V.append(('%s +%d'%(s,k),[s]+[F]*k)); 
import itertools
D='umlal v0.4s,v20.4h,v21.4h'
def r(l,n): return l.replace('v0.','v%d.'%n)
# interleaved accumulators, as compiled loops have them
for n in (2,3,4,5,6): V.append(('umlal on %d accumulators'%n,[r(D,i) for i in range(n)])); V.append(('mla on %d accumulators'%n,[r('mla v0.8h,v20.8h,v21.8h',i) for i in range(n)])); V.append(('fmla on %d accumulators'%n,[r('fmla v0.4s,v20.4s,v21.4s',i) for i in range(n)]))
save=[(8,0),(10,16),(12,32),(14,48)]
with open('neon-cost.S','w') as f:
    f.write('\t.arch armv8-a+simd\n\t.text\n')
    for i,(n,ls) in enumerate([('add x',['add x4,x4,x3']*8)]+V):
        f.write('\t.balign 64\n\t.globl loop%d\nloop%d:\n\tsub sp,sp,#64\n'%(i,i)+''.join('\tstp d%d,d%d,[sp,#%d]\n'%(a,a+1,o) for a,o in save)+'\t.balign 16\n1:\n'+''.join('\t%s\n'%l for l in ls*8)+'\tsubs x0,x0,#1\n\tb.ne 1b\n'+''.join('\tldp d%d,d%d,[sp,#%d]\n'%(a,a+1,o) for a,o in save)+'\tadd sp,sp,#64\n\tret\n')
with open('neon-cost.h','w') as f:
    for i in range(len(V)+1): f.write('extern void loop%d(long,void*,void*,long,long,void*,void*);\n'%i)
    f.write('static const struct { void (*run)(long,void*,void*,long,long,void*,void*); const char *name, *kind; int count; } loops[] = {\n\t{ loop0, "add x", "chain", 64 },\n')
    for i,(n,ls) in enumerate(V,1): f.write('\t{ loop%d, "%s", "wait", 8 },\n'%(i,n))
    f.write('};\n')
print(len(V))
