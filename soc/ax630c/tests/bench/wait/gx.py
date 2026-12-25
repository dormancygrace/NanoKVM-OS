"""gx.py: how long each kind of instruction waits for the result of each other kind. A loop is 8 times
"producer writes v0; consumer reads v0; eor of other registers"; @ is the read of v0, and v21 in the loop without the dependence."""
P={'add':'add v0.8h,v20.8h,v21.8h','eor':'eor v0.16b,v20.16b,v21.16b','smin':'smin v0.8h,v20.8h,v21.8h','abs':'abs v0.8h,v20.8h','cmgt':'cmgt v0.8h,v20.8h,v21.8h','addp':'addp v0.8h,v20.8h,v21.8h',
'uabd':'uabd v0.16b,v20.16b,v21.16b','uhadd':'uhadd v0.16b,v20.16b,v21.16b','sqadd':'sqadd v0.8h,v20.8h,v21.8h','uaddl':'uaddl v0.8h,v20.8b,v21.8b','uaddw':'uaddw v0.8h,v20.8h,v21.8b','uaddw2':'uaddw2 v0.8h,v20.8h,v21.16b',
'addhn':'addhn v0.4h,v20.4s,v21.4s','raddhn':'raddhn v0.4h,v20.4s,v21.4s','uaddlp':'uaddlp v0.4s,v20.8h','bsl':'bit v0.16b,v20.16b,v21.16b','cnt':'cnt v0.16b,v20.16b','addv':'addv h0,v20.8h',
'ushr':'ushr v0.8h,v20.8h,#3','ushl':'ushl v0.8h,v20.8h,v21.8h','urshr':'urshr v0.8h,v20.8h,#3','ushll':'ushll v0.8h,v20.8b,#0','ushll2':'ushll2 v0.8h,v20.16b,#1','shrn':'shrn v0.8b,v20.8h,#4','rshrn':'rshrn v0.8b,v20.8h,#4','sqshrun':'sqshrun v0.8b,v20.8h,#4','sqxtun':'sqxtun v0.8b,v20.8h','xtn':'xtn v0.8b,v20.8h',
'shrn2':'shrn2 v0.16b,v20.8h,#4','rshrn2':'rshrn2 v0.16b,v20.8h,#4','sqxtun2':'sqxtun2 v0.16b,v20.8h','xtn2':'xtn2 v0.16b,v20.8h','usra':'usra v0.8h,v20.8h,#3',
'mul':'mul v0.8h,v20.8h,v21.8h','mla':'mla v0.8h,v20.8h,v21.8h','umull':'umull v0.8h,v20.8b,v21.8b','umull2':'umull2 v0.8h,v20.16b,v21.16b','umlal':'umlal v0.8h,v20.8b,v21.8b','sqrdmulh':'sqrdmulh v0.8h,v20.8h,v21.8h','sqdmulh':'sqdmulh v0.8h,v20.8h,v13.h[1]','pmull':'pmull v0.8h,v20.8b,v21.8b',
'zip1':'zip1 v0.16b,v20.16b,v21.16b','ext':'ext v0.16b,v20.16b,v21.16b,#3','rev64':'rev64 v0.16b,v20.16b','tbl1':'tbl v0.16b,{v20.16b},v21.16b','tbl2':'tbl v0.16b,{v20.16b,v21.16b},v22.16b','dup':'dup v0.8h,v20.h[1]','dupx':'dup v0.8h,w3','ins':'mov v0.s[1],v20.s[0]','insx':'mov v0.s[1],w3','fmov':'fmov d0,x3','movi':'movi v0.16b,#3','mov':'mov v0.16b,v20.16b',
'fadd':'fadd v0.4s,v20.4s,v21.4s','fmul':'fmul v0.4s,v20.4s,v21.4s','fmla':'fmla v0.4s,v20.4s,v21.4s','fcvt':'fcvtzs v0.4s,v20.4s','fmax':'fmax v0.4s,v20.4s,v21.4s',
'ldrq':'ldr q0,[x1]','ldrd':'ldr d0,[x1]','ldrs':'ldr s0,[x1]','ldpq':'ldp q0,q28,[x1]','ldpq-2':'ldp q28,q0,[x1]','ldpd':'ldp d0,d28,[x1]','ldpd-2':'ldp d28,d0,[x1]','ld1':'ld1 {v0.16b},[x1]','ld1x2-2':'ld1 {v31.16b,v0.16b},[x1]','ld2':'ld2 {v0.16b,v1.16b},[x1]','ld2-2':'ld2 {v31.16b,v0.16b},[x1]','ld3':'ld3 {v0.16b,v1.16b,v2.16b},[x1]','ld3-3':'ld3 {v30.16b,v31.16b,v0.16b},[x1]','ld1r':'ld1r {v0.8h},[x1]','ld1l':'ld1 {v0.s}[1],[x1]',
'add.d':'add v0.8b,v20.8b,v21.8b','eor.d':'eor v0.8b,v20.8b,v21.8b','ushr.d':'ushr v0.4h,v20.4h,#3','mul.d':'mul v0.4h,v20.4h,v21.4h','zip1.d':'zip1 v0.8b,v20.8b,v21.8b','fadd.d':'fadd d0,d20,d21'}
C={'add':'add v5.8h,@.8h,v22.8h','add-b':'add v5.8h,v22.8h,@.8h','eor':'eor v5.16b,@.16b,v22.16b','smin':'smin v5.8h,@.8h,v22.8h','abs':'abs v5.8h,@.8h','cmgt':'cmgt v5.8h,@.8h,v22.8h','addp':'addp v5.8h,@.8h,v22.8h','uabd':'uabd v5.16b,@.16b,v22.16b','uhadd':'uhadd v5.16b,@.16b,v22.16b','sqadd':'sqadd v5.8h,@.8h,v22.8h',
'uaddl':'uaddl v5.8h,@.8b,v22.8b','uaddl2':'uaddl2 v5.8h,@.16b,v22.16b','uaddw-w':'uaddw v5.8h,@.8h,v22.8b','uaddw-n':'uaddw v5.8h,v22.8h,@.8b','uaddw2-n':'uaddw2 v5.8h,v22.8h,@.16b','addhn':'addhn v5.4h,@.4s,v22.4s','raddhn2-s':'raddhn2 v5.8h,@.4s,v22.4s','raddhn2-d':'raddhn2 @.8h,v22.4s,v23.4s','uaddlp':'uaddlp v5.4s,@.8h','uadalp-a':'uadalp @.4s,v22.8h','bit-d':'bit @.16b,v22.16b,v23.16b','bit-n':'bit v5.16b,@.16b,v23.16b','cnt':'cnt v5.16b,@.16b','addv':'addv h5,@.8h','uaba-a':'uaba @.16b,v22.16b,v23.16b',
'ushr':'ushr v5.8h,@.8h,#3','ushl':'ushl v5.8h,@.8h,v22.8h','ushl-b':'ushl v5.8h,v22.8h,@.8h','urshr':'urshr v5.8h,@.8h,#3','ushll':'ushll v5.8h,@.8b,#0','ushll2':'ushll2 v5.8h,@.16b,#1','shrn':'shrn v5.8b,@.8h,#4','rshrn':'rshrn v5.8b,@.8h,#4','sqshrun':'sqshrun v5.8b,@.8h,#4','sqxtun':'sqxtun v5.8b,@.8h','xtn':'xtn v5.8b,@.8h',
'shrn2-s':'shrn2 v5.16b,@.8h,#4','shrn2-d':'shrn2 @.16b,v22.8h,#4','rshrn2-s':'rshrn2 v5.16b,@.8h,#4','rshrn2-d':'rshrn2 @.16b,v22.8h,#4','sqxtun2-s':'sqxtun2 v5.16b,@.8h','sqxtun2-d':'sqxtun2 @.16b,v22.8h','xtn2-s':'xtn2 v5.16b,@.8h','xtn2-d':'xtn2 @.16b,v22.8h','usra-a':'usra @.8h,v22.8h,#3','usra-s':'usra v5.8h,@.8h,#3',
'mul':'mul v5.8h,@.8h,v22.8h','mul-x':'mul v5.8h,v22.8h,@.h[1]','mla-a':'mla @.8h,v22.8h,v23.8h','mla-n':'mla v5.8h,@.8h,v22.8h','umull':'umull v5.8h,@.8b,v22.8b','umull2':'umull2 v5.8h,@.16b,v22.16b','umlal-a':'umlal @.8h,v22.8b,v23.8b','umlal2-a':'umlal2 @.8h,v22.16b,v23.16b','umlal-n':'umlal v5.8h,@.8b,v22.8b','umlal2-n':'umlal2 v5.8h,@.16b,v22.16b','sqrdmulh':'sqrdmulh v5.8h,@.8h,v22.8h','sqdmulh-x':'sqdmulh v5.8h,v22.8h,@.h[1]','pmull':'pmull v5.8h,@.8b,v22.8b',
'zip1':'zip1 v5.16b,@.16b,v22.16b','ext':'ext v5.16b,@.16b,v22.16b,#3','ext-b':'ext v5.16b,v22.16b,@.16b,#3','rev64':'rev64 v5.16b,@.16b','tbl1-t':'tbl v5.16b,{@.16b},v22.16b','tbl1-i':'tbl v5.16b,{v22.16b},@.16b','tbl2-i':'tbl v5.16b,{v22.16b,v23.16b},@.16b','tbx1-d':'tbx @.16b,{v22.16b},v23.16b','dup':'dup v5.8h,@.h[1]','ins-d':'mov @.s[1],v22.s[0]','ins-n':'mov v5.s[1],@.s[0]','insx-d':'mov @.s[1],w3','mov':'mov v5.16b,@.16b','umov':'umov w5,@.h[1]','fmovx':'fmov x5,%d',
'fadd':'fadd v5.4s,@.4s,v22.4s','fmul':'fmul v5.4s,@.4s,v22.4s','fmul-x':'fmul v5.4s,v22.4s,@.s[1]','fmla-a':'fmla @.4s,v22.4s,v23.4s','fmla-n':'fmla v5.4s,@.4s,v22.4s','fcvt':'fcvtzs v5.4s,@.4s','fmax':'fmax v5.4s,@.4s,v22.4s',
'strq':'str %q,[x2]','strd':'str %d,[x2]','stpq':'stp %q,q22,[x2]','stpq-2':'stp q22,%q,[x2]','stpd-2':'stp d22,%d,[x2]','st1':'st1 {@.16b},[x2]','st1l':'st1 {@.s}[1],[x2]','st2':None,'st2-2':None,'st3':None,'st3-3':None,'st4-4':None,
'add.d':'add v5.8b,@.8b,v22.8b','eor.d':'eor v5.8b,@.8b,v22.8b','ushr.d':'ushr v5.4h,@.4h,#3','mul.d':'mul v5.4h,@.4h,v22.4h','zip1.d':'zip1 v5.8b,@.8b,v22.8b','fadd.d':'fadd d5,%d,d22'}
def regs(k,n,p):
    first=n-(p-1); return ','.join('v%d.16b'%((first+i)%32) for i in range(k))
def cons(c,dep):
    n=0 if dep else 13 if c.endswith('-x') else 21
    if C[c] is None:
        k=int(c[2]); p=int(c.split('-')[1]) if '-' in c else 1
        return 'st%d {%s},[x2]'%(k,regs(k,n if dep else 21+p-1,p))
    return C[c].replace('@','v%d'%n).replace('%q','q%d'%n).replace('%d','d%d'%n)
MERGE={'bsl','shrn2','rshrn2','sqxtun2','xtn2','usra','mla','umlal','ins','insx','fmla','ld1l'}
F='eor v28.16b,v29.16b,v29.16b'
V=[(p+' > '+c,[P[p],cons(c,1),F]*8) for p in P for c in C if not(p in MERGE and c[-2:] in('-d','-a'))]
V+=[(p+' > (none)',[P[p],F]*8) for p in P]+[('(none) > '+c,[P['eor'],cons(c,0),F]*8) for c in C]
if __name__=='__main__':
    save=[(8,0),(10,16),(12,32),(14,48)]
    with open('neon-cost.S','w') as f:
        f.write('\t.arch armv8-a+simd\n\t.text\n')
        for i,(n,ls) in enumerate([('add x',['add x4,x4,x3']*64)]+V):
            f.write('\t.balign 64\n\t.globl loop%d\nloop%d:\n\tsub sp,sp,#64\n'%(i,i)+''.join('\tstp d%d,d%d,[sp,#%d]\n'%(r,r+1,o) for r,o in save)+'\t.balign 16\n1:\n'+''.join('\t%s\n'%l for l in ls)+'\tsubs x0,x0,#1\n\tb.ne 1b\n'+''.join('\tldp d%d,d%d,[sp,#%d]\n'%(r,r+1,o) for r,o in save)+'\tadd sp,sp,#64\n\tret\n')
    with open('neon-cost.h','w') as f:
        for i in range(len(V)+1): f.write('extern void loop%d(long,void*,void*,long,long,void*,void*);\n'%i)
        f.write('static const struct { void (*run)(long,void*,void*,long,long,void*,void*); const char *name, *kind; int count; } loops[] = {\n\t{ loop0, "add x", "chain", 64 },\n')
        for i,(n,ls) in enumerate(V,1): f.write('\t{ loop%d, "%s", "wait", 8 },\n'%(i,n))
        f.write('};\n')
    print(len(V),len(P),len(C))
