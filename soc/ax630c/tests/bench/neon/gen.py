#!/usr/bin/env python3
"""Cycle costs of NEON instructions on an in-order AArch64 core: writes neon-cost.S and the table of its loops.

Each loop is timed against a loop of dependent integer adds, one cycle each. "chain" feeds the result into one operand,
"free" uses independent registers, "pair" is two different instructions that could issue together."""
import re, sys
REG = 7   # sources v8-v11 (an element .h[i] must be in v0-v15), results elsewhere
FREE = [0, 1, 2, 3, 4, 5, 6, 7, 16, 17, 18, 19, 20, 21, 22, 23]
V = []   # name, kind, asm lines, instructions per line set
def chain(name, *lines): V.append((name, 'chain', lines, 1))
def free(name, lines, n): V.append((name, 'free', lines, n))
def fix(t): return re.sub(r'\b([bhsdBHSD])v(\d)', r'\1\2', t)   # scalar names
def op(text, chains=(1,), free_too=True, dst=1):
    """text: 'add {0}.16b,{1}.16b,{2}.16b'; chains: the operands that take the result in turn."""
    n = max(int(x) for x in re.findall(r'\{(\d)\}', text)) + 1
    tag = text.replace('{', 'v').replace('}', '')
    for c in chains:
        r = ['v0'] + ['v%d' % (REG + i) for i in range(1, n)]
        if c: r[c] = 'v0'
        chain(tag + ' <- %s' % ('acc' if c == 0 else 'op%d' % c), fix(text.format(*r)))
    if free_too:
        free(tag, [fix(text.format(*(['v%d' % d] + ['v%d' % (REG + i) for i in range(1, n)]))) for d in FREE], 16)

def neon():
    for w in ('8b', '16b', '4s', '2d'): op('add {0}.%s,{1}.%s,{2}.%s' % (w, w, w))
    for i in ('orr', 'eor', 'bic', 'uqadd', 'sqsub', 'uhadd', 'urhadd', 'uabd', 'cmeq', 'cmhi', 'cmgt', 'smax', 'umin', 'addp', 'umaxp',
              'ushl', 'sshl', 'uqshl', 'cmtst'):
        op('%s {0}.16b,{1}.16b,{2}.16b' % i)
    op('eor {0}.8b,{1}.8b,{2}.8b'); op('uabd {0}.8b,{1}.8b,{2}.8b'); op('urhadd {0}.8b,{1}.8b,{2}.8b'); op('sub {0}.8h,{1}.8h,{2}.8h')
    for i in ('mvn {0}.16b,{1}.16b', 'neg {0}.16b,{1}.16b', 'abs {0}.16b,{1}.16b', 'cnt {0}.16b,{1}.16b', 'rev64 {0}.16b,{1}.16b', 'rev32 {0}.16b,{1}.16b',
              'mov {0}.16b,{1}.16b', 'cmeq {0}.16b,{1}.16b,#0', 'uaddlp {0}.8h,{1}.16b', 'addv {0:}b,{1}.16b', 'uaddlv {0:}h,{1}.16b', 'umaxv {0:}b,{1}.16b',
              'addv {0:}s,{1}.4s', 'addv {0:}h,{1}.8h', 'dup {0}.16b,{1}.b[0]', 'dup {0}.4s,{1}.s[1]'):
        op(re.sub(r'\{0:\}(.)', r'\1{0}', i))
    for b in ('bsl', 'bit', 'bif'): op(b + ' {0}.16b,{1}.16b,{2}.16b', (0, 1, 2))
    for i in ('shl {0}.4s,{1}.4s,#7', 'ushr {0}.4s,{1}.4s,#7', 'sshr {0}.8h,{1}.8h,#3', 'urshr {0}.8h,{1}.8h,#3', 'ushr {0}.2d,{1}.2d,#7', 'shl {0}.8b,{1}.8b,#1',
              'shrn {0}.8b,{1}.8h,#4', 'rshrn {0}.8b,{1}.8h,#4', 'sqrshrun {0}.8b,{1}.8h,#4', 'xtn {0}.8b,{1}.8h', 'xtn2 {0}.16b,{1}.8h', 'sqxtun {0}.8b,{1}.8h',
              'uqxtn {0}.8b,{1}.8h', 'ushll {0}.8h,{1}.8b,#0', 'ushll2 {0}.8h,{1}.16b,#0', 'sshll {0}.4s,{1}.4h,#3'):
        op(i)
    for i in ('usra {0}.4s,{1}.4s,#7', 'sri {0}.4s,{1}.4s,#7', 'sli {0}.4s,{1}.4s,#7', 'ursra {0}.8h,{1}.8h,#3', 'uadalp {0}.8h,{1}.16b'): op(i, (0, 1))
    for i in ('uaddl {0}.8h,{1}.8b,{2}.8b', 'uaddw {0}.8h,{1}.8h,{2}.8b', 'usubl {0}.8h,{1}.8b,{2}.8b', 'uabdl {0}.8h,{1}.8b,{2}.8b', 'addhn {0}.8b,{1}.8h,{2}.8h',
              'umull {0}.8h,{1}.8b,{2}.8b', 'umull2 {0}.8h,{1}.16b,{2}.16b', 'smull {0}.4s,{1}.4h,{2}.4h', 'umull {0}.2d,{1}.2s,{2}.2s', 'smull {0}.4s,{1}.4h,{2}.h[1]',
              'mul {0}.16b,{1}.16b,{2}.16b', 'mul {0}.8b,{1}.8b,{2}.8b', 'mul {0}.8h,{1}.8h,{2}.8h', 'mul {0}.4h,{1}.4h,{2}.4h', 'mul {0}.4s,{1}.4s,{2}.4s', 'mul {0}.8h,{1}.8h,{2}.h[1]',
              'sqdmulh {0}.8h,{1}.8h,{2}.8h', 'sqrdmulh {0}.4s,{1}.4s,{2}.s[0]', 'pmul {0}.16b,{1}.16b,{2}.16b', 'pmull {0}.8h,{1}.8b,{2}.8b'):
        op(i)
    for i in ('uaba {0}.16b,{1}.16b,{2}.16b', 'uabal {0}.8h,{1}.8b,{2}.8b', 'mla {0}.8h,{1}.8h,{2}.8h', 'mla {0}.4s,{1}.4s,{2}.4s', 'mls {0}.8h,{1}.8h,{2}.h[1]', 'umlal {0}.8h,{1}.8b,{2}.8b',
              'smlal {0}.4s,{1}.4h,{2}.4h', 'umlal {0}.2d,{1}.2s,{2}.2s', 'fmla {0}.4s,{1}.4s,{2}.4s', 'fmla {0}.2s,{1}.2s,{2}.2s', 'fmla {0}.2d,{1}.2d,{2}.2d', 'fmla {0}.4s,{1}.4s,{2}.s[1]'):
        op(i, (0, 1))
    for i in ('ext {0}.16b,{1}.16b,{2}.16b,#5', 'zip1 {0}.16b,{1}.16b,{2}.16b', 'zip2 {0}.8h,{1}.8h,{2}.8h', 'uzp1 {0}.16b,{1}.16b,{2}.16b', 'trn1 {0}.4s,{1}.4s,{2}.4s', 'zip1 {0}.2d,{1}.2d,{2}.2d',
              'tbl {0}.16b,{{{1}.16b}},{2}.16b', 'tbl {0}.8b,{{{1}.16b}},{2}.8b'):
        op(i, (1, 2))
    for k in (2, 3, 4):
        regs = ','.join('v%d.16b' % (24 + i) for i in range(k))
        op('tbl {0}.16b,{{%s}},{1}.16b' % regs)
    op('tbx {0}.16b,{{v24.16b}},{1}.16b', (0, 1))
    op('ins {0}.b[3],{1}.b[2]', (0, 1)); op('ins {0}.d[1],{1}.d[0]', (0, 1))
    free('ins v.s[1],w', ['ins v%d.s[1],w3' % d for d in range(16)], 16); chain('ins v.s[1],w <- acc', 'ins v0.s[1],w3')
    free('dup v.16b,w', ['dup v%d.16b,w3' % d for d in range(16)], 16); free('dup v.4s,w', ['dup v%d.4s,w3' % d for d in FREE], 16)
    free('movi v.16b', ['movi v%d.16b,#5' % d for d in FREE], 16)
    free('umov w,v.b', ['umov w%d,v20.b[1]' % d for d in range(4, 12)], 8); free('umov x,v.d', ['umov x%d,v20.d[1]' % d for d in range(4, 12)], 8)
    free('fmov x,d', ['fmov x%d,d20' % d for d in range(4, 12)], 8); free('fmov d,x', ['fmov d%d,x3' % d for d in FREE], 16)
    chain('fmov d,x + fmov x,d', 'fmov d0,x4', 'fmov x4,d0'); chain('ins d[0],x + umov x,d[0]', 'ins v0.d[0],x4', 'umov x4,v0.d[0]'); chain('dup 16b,w + umov w,b', 'dup v0.16b,w4', 'umov w4,v0.b[0]')
    chain('dup 4s,w + umov w,s', 'dup v0.4s,w4', 'umov w4,v0.s[0]')
    for i in ('fadd', 'fsub', 'fmul', 'fmax', 'fabd', 'fcmgt', 'faddp', 'frecps'): op(i + ' {0}.4s,{1}.4s,{2}.4s')
    for i in ('fadd', 'fmul'): op(i + ' {0}.2s,{1}.2s,{2}.2s'); op(i + ' {0}.2d,{1}.2d,{2}.2d')
    for i in ('scvtf', 'fcvtzs', 'fcvtns', 'frintn', 'frecpe', 'frsqrte', 'fneg'): op(i + ' {0}.4s,{1}.4s')
    op('fdiv {0}.4s,{1}.4s,{2}.4s'); op('fsqrt {0}.4s,{1}.4s')
    S = lambda t: t.replace('{', 'S{')
    for i in ('fadd', 'fmul', 'fdiv'): op('%s S{0},S{1},S{2}' % i)
    op('fmadd S{0},S{1},S{2},S{3}', (1, 3)); op('fmadd D{0},D{1},D{2},D{3}', (1, 3)); op('fcvt D{0},S{1}'); op('scvtf S{0},S{1}')
    free('fcvtzs w,s', ['fcvtzs w%d,s20' % d for d in range(4, 12)], 8); free('scvtf s,w', ['scvtf s%d,w3' % d for d in FREE], 16)
    free('fcmp s', ['fcmp s20,s21'] * 8, 8)
    # memory: x1 a buffer in the first-level cache
    def mem(name, one, n=8, off=0):
        free(name, [one.format(*[('%d' % ((i * 4 + k) % 20)) for k in range(4)], o=(i * 64) % 512) for i in range(n)], n)
    mem('ldr q', 'ldr q{0},[x1,#{o}]'); mem('ldr d', 'ldr d{0},[x1,#{o}]'); mem('ldr s', 'ldr s{0},[x1,#{o}]'); mem('ldp q,q', 'ldp q{0},q{1},[x1,#{o}]'); mem('ldp d,d', 'ldp d{0},d{1},[x1,#{o}]')
    free('ldr x', ['ldr x%d,[x1,#%d]' % (4 + i, 8 * i) for i in range(8)], 8); free('ldp x,x', ['ldp x%d,x%d,[x1,#%d]' % (4 + 2 * i, 5 + 2 * i, 16 * i) for i in range(4)], 4)
    free('ldr q unaligned', ['ldr q%d,[x5]' % i for i in range(8)], 8); free('ldr q over a line', ['ldr q%d,[x6]' % i for i in range(8)], 8)
    LISTS = lambda k, w: '{{' + ','.join('v{%d}.%s' % (i, w) for i in range(k)) + '}}'
    for k in (1, 2, 3, 4): mem('ld1 %dx16b' % k, 'ld1 ' + LISTS(k, '16b') + ',[x1]')
    mem('ld1 1x8b', 'ld1 ' + LISTS(1, '8b') + ',[x1]'); mem('ld1 2x8b', 'ld1 ' + LISTS(2, '8b') + ',[x1]'); mem('ld1 4x8b', 'ld1 ' + LISTS(4, '8b') + ',[x1]')
    for w in ('8b', '16b', '4s', '2d'):
        for k in (2, 3, 4): mem('ld%d %s' % (k, w), 'ld%d ' % k + LISTS(k, w) + ',[x1]')
    mem('ld1r 16b', 'ld1r ' + LISTS(1, '16b') + ',[x1]'); mem('ld1 lane s', 'ld1 {{v{0}.s}}[1],[x1]')
    mem('str q', 'str q{0},[x1,#{o}]'); mem('str d', 'str d{0},[x1,#{o}]'); mem('stp q,q', 'stp q{0},q{1},[x1,#{o}]'); mem('stp d,d', 'stp d{0},d{1},[x1,#{o}]')
    free('str x', ['str x3,[x1,#%d]' % (8 * i) for i in range(8)], 8); free('stp x,x', ['stp x3,x4,[x1,#%d]' % (16 * i) for i in range(8)], 8)
    for k in (1, 2, 3, 4): mem('st1 %dx16b' % k, 'st1 ' + LISTS(k, '16b') + ',[x1]')
    for w in ('8b', '16b', '4s', '2d'):
        for k in (2, 3, 4): mem('st%d %s' % (k, w), 'st%d ' % k + LISTS(k, w) + ',[x1]')
    mem('st1 lane s', 'st1 {{v{0}.s}}[1],[x1]')
    chain('ldr x,[x]', 'ldr x2,[x2]'); chain('ldr q + fmov x,d', 'ldr q0,[x1,x4]', 'fmov x4,d0'); chain('ldr d + fmov x,d', 'ldr d0,[x1,x4]', 'fmov x4,d0'); chain('ld1 1x16b + fmov x,d', 'add x5,x1,x4', 'ld1 {v0.16b},[x5]', 'fmov x4,d0')
    chain('ldp q,q + fmov x,d(2nd)', 'add x5,x1,x4', 'ldp q1,q0,[x5]', 'fmov x4,d0'); chain('ld2 16b + fmov x,d', 'add x5,x1,x4', 'ld2 {v0.16b,v1.16b},[x5]', 'fmov x4,d0'); chain('ld4 16b + fmov x,d', 'add x5,x1,x4', 'ld4 {v0.16b-v3.16b},[x5]', 'fmov x4,d0')
    chain('add x,x + fmov x,d baseline', 'add x5,x1,x4', 'fmov d0,x5', 'fmov x4,d0')
    # two different instructions, no dependence: 1 cycle for both if they issue together
    A = {'add.16b': 'add v{0}.16b,v20.16b,v21.16b', 'add.8b': 'add v{0}.8b,v20.8b,v21.8b', 'eor.16b': 'eor v{0}.16b,v20.16b,v21.16b', 'mul.8h': 'mul v{0}.8h,v20.8h,v21.8h', 'mul.4h': 'mul v{0}.4h,v20.4h,v21.4h',
         'umlal.8h': 'umlal v{0}.8h,v20.8b,v21.8b', 'fmla.4s': 'fmla v{0}.4s,v20.4s,v21.4s', 'fadd.4s': 'fadd v{0}.4s,v20.4s,v21.4s', 'fmul.2s': 'fmul v{0}.2s,v20.2s,v21.2s', 'zip1.16b': 'zip1 v{0}.16b,v20.16b,v21.16b', 'zip1.8b': 'zip1 v{0}.8b,v20.8b,v21.8b', 'tbl.16b': 'tbl v{0}.16b,{{v20.16b}},v21.16b',
         'ushr.4s': 'ushr v{0}.4s,v20.4s,#3', 'ushr.2s': 'ushr v{0}.2s,v20.2s,#3', 'ext.16b': 'ext v{0}.16b,v20.16b,v21.16b,#3', 'xtn.8b': 'xtn v{0}.8b,v20.8h', 'ushll.8h': 'ushll v{0}.8h,v20.8b,#0',
         'ldr q': 'ldr q{0},[x1]', 'ldr d': 'ldr d{0},[x1]', 'str q': 'str q20,[x1,#64]', 'str d': 'str d20,[x1,#64]', 'ldr x': 'ldr x{1},[x1]', 'add x': 'add x{1},x3,x3', 'mul x': 'mul x{1},x3,x3', 'fmov x,d': 'fmov x{1},d20', 'mov v': 'mov v{0}.16b,v20.16b'}
    PAIRS = [('add.16b', o) for o in A if o != 'add.16b'] + [('add.8b', o) for o in ('mul.4h', 'mul.8h', 'zip1.8b', 'ushr.2s', 'fmul.2s', 'add.8b', 'ldr d', 'ldr q', 'str d', 'xtn.8b', 'add x')] + \
            [('mul.8h', o) for o in ('ldr q', 'ldr d', 'str q', 'add x', 'eor.16b', 'ldr x')] + [('fmla.4s', o) for o in ('ldr q', 'ldr d', 'add x', 'fadd.4s', 'ldr x', 'str q')] + \
            [('zip1.8b', o) for o in ('zip1.8b', 'mul.4h', 'ushr.2s')] + [('ushr.2s', o) for o in ('ushr.2s', 'mul.4h')] + [('mul.4h', 'mul.4h'), ('fmul.2s', 'fmul.2s'), ('xtn.8b', 'xtn.8b'), ('ldr q', 'add x'), ('ldr d', 'add x'), ('str q', 'add x'), ('ldr x', 'add x'), ('add x', 'add x'), ('mul x', 'add x')]
    for a, b in PAIRS:
        ls = []
        for i in range(8): ls += [A[a].format(i, 4 + i), A[b].format(8 + i, 4 + i)]
        V.append((a + ' & ' + b, 'pair', ls, 8))


def integer():
    """What a result costs its reader: every line set brings x4 back to 0."""
    z = 'add x4,x4,xzr'
    steps = {'add': z, 'add #0': 'add x4,x4,#0', 'add lsl': 'add x4,xzr,x4,lsl #3', 'add uxtw': 'add x4,x3,w4,uxtw', 'lsl': 'lsl x4,x4,#3', 'ubfx': 'ubfx x4,x4,#3,#9', 'sxtw': 'sxtw x4,w4',
             'lslv': 'lsl x4,x4,x3', 'extr': 'extr x4,x4,x4,#7', 'clz': 'clz x4,x4', 'rev': 'rev x4,x4', 'csel': 'csel x4,x4,x3,ne', 'and #': 'and x4,x4,#0xff',
             'mul w': 'mul w4,w4,w3', 'mul x': 'mul x4,x4,x3', 'madd w op': 'madd w4,w4,w3,w3', 'madd w acc': 'madd w4,w3,w3,w4', 'madd x acc': 'madd x4,x3,x3,x4', 'umull': 'umull x4,w4,w3', 'umaddl acc': 'umaddl x4,w3,w3,x4', 'umulh': 'umulh x4,x4,x3',
             'bfi acc': 'bfi x4,x3,#3,#5', 'bfi op': 'bfi x4,x4,#3,#5', 'crc32x': 'crc32x w4,w4,x3', 'udiv w': 'udiv w4,w4,w3', 'udiv x': 'udiv x4,x4,x3'}
    for n, l in steps.items(): chain(n, l)
    load = 'ldr x4,[x1,x4]'
    chain('ldr x', load); chain('ldr w', 'ldr w4,[x1,x4]'); chain('ldrb', 'ldrb w4,[x1,x4]'); chain('ldrsw', 'ldrsw x4,[x1,x4]'); chain('ldr x lsl', 'ldr x4,[x1,x4,lsl #3]')
    chain('ldp x 2nd', 'add x5,x1,x4', 'ldp x6,x4,[x5]'); chain('ldr x post', 'ldr x5,[x1],#0' ); chain('ldr x post + add', 'ldr x5,[x1],#0', 'add x1,x1,xzr')
    for n in ('add', 'add #0', 'add lsl', 'lsl', 'csel', 'mul w', 'mul x', 'umull', 'bfi op', 'and #'):
        zero = {'csel': 'csel x4,x4,xzr,ne', 'bfi op': 'bfi x4,x4,#3,#5'}.get(n, steps[n])
        chain(n + ' + ldr x', zero, load)
        if n not in ('add', 'mul x'): chain(n + ' + add', zero, z)
        chain(n + ' + add lsl', zero, steps['add lsl'])
    for n in ('mul w', 'csel', 'madd w acc'): chain('add + ' + n, z, steps[n].replace('x3,ne', 'xzr,ne').replace('madd w4,w3,w3', 'madd w4,w3,wzr'))
    chain('str x + ldr x', 'str x4,[x1]', 'ldr x4,[x1]'); chain('add + str x + ldr x', z, 'str x4,[x1]', 'ldr x4,[x1]'); chain('str q + ldr q', 'str q0,[x1]', 'ldr q0,[x1]')
    chain('subs + csel', 'subs x5,x4,x3', 'csel x4,x4,xzr,ne'); chain('subs + cset', 'subs x5,x4,xzr', 'cset x4,ne')
    chain('fmov d,x + add.16b + fmov x,d', 'fmov d0,x4', 'add v0.16b,v0.16b,v31.16b', 'fmov x4,d0'); chain('ldr q + add.16b + fmov x,d', 'ldr q0,[x1,x4]', 'orr v0.16b,v0.16b,v0.16b', 'fmov x4,d0')
    chain('ldr d + orr.8b + fmov x,d', 'ldr d0,[x1,x4]', 'orr v0.8b,v0.8b,v0.8b', 'fmov x4,d0'); chain('add + fmov d,x + fmov x,d', z, 'fmov d0,x4', 'fmov x4,d0'); chain('fmov x,d + add', 'fmov d0,x4', 'fmov x4,d0', z)
    ops = {'add': 'add x{0},x3,x3', 'add lsl': 'add x{0},x3,x3,lsl #3', 'lsl': 'lsl x{0},x3,#3', 'ubfx': 'ubfx x{0},x3,#1,#2', 'lslv': 'lsl x{0},x3,x3', 'extr': 'extr x{0},x3,x3,#3', 'clz': 'clz x{0},x3', 'rev': 'rev x{0},x3', 'rbit': 'rbit x{0},x3', 'csel': 'csel x{0},x3,xzr,ne',
           'bfi': 'bfi x{0},x3,#3,#5', 'and #': 'and x{0},x3,#0xff', 'movz': 'mov x{0},#5', 'subs': 'subs x{0},x3,x3', 'mul w': 'mul w{0},w3,w3', 'umull': 'umull x{0},w3,w3', 'umulh': 'umulh x{0},x3,x3', 'madd w': 'madd w{0},w3,w3,w3', 'crc32x': 'crc32x w{0},w3,x3', 'udiv w': 'udiv w{0},w3,w3',
           'ldr x': 'ldr x{0},[x1]', 'ldrb': 'ldrb w{0},[x1]', 'str x': 'str x3,[x1,#64]', 'ldr x post': 'ldr x{0},[x5],#0', 'ldp x': 'ldp x{0},x17,[x1]', 'stp x': 'stp x3,x3,[x1,#64]', 'adrp': 'adrp x{0},loop0', 'nop': 'nop'}
    regs = (4, 7, 8, 9, 10, 11, 12, 13)
    for n, l in ops.items(): free(n, [l.format(r) for r in regs], 8)
    pairs = [('add', o) for o in ops if o != 'add'] + [(a, b) for a in ('mul w', 'ldr x', 'str x') for b in ops if b not in ('add', a)] + [('lsl', 'csel'), ('lsl', 'add lsl'), ('bfi', 'lsl'), ('bfi', 'csel')]
    for a, b in pairs:
        V.append((a + ' & ' + b, 'pair', [x for i in range(4) for x in (ops[a].format(regs[2 * i]), ops[b].format(regs[2 * i + 1]))], 4))

PRE = {}
def base(at): return ['add x7,x1,#%d' % (at % 4096)] + ['add x7,x7,#%d' % 4096] * (at // 4096)
def unaligned():
    """Accesses at each offset from a page: inside 8 and 16 bytes, over 16, over a line of 64 and over a page."""
    places = {4: (('aligned', 0), ('in 8', 1), ('over 8', 6), ('over 16', 14), ('over a line', 62), ('over a page', 8190)),
              8: (('aligned', 0), ('in 16', 1), ('over 16', 12), ('over a line', 60), ('over a page', 8188)),
              16: (('aligned', 0), ('over 16', 1), ('by 8', 8), ('over a line', 56), ('over a page', 8184)),
              32: (('aligned', 0), ('over 16', 1), ('by 8', 8), ('over a line', 40), ('over a page', 8176), ('over a page, odd', 8177))}
    r = (8, 9, 10, 11, 12, 13)
    kinds = [(4, 'w', 'ldr w{0},[x7]', 'str w3,[x7]'), (8, 'x', 'ldr x{0},[x7]', 'str x3,[x7]'), (8, 'd', 'ldr d{0},[x7]', 'str d20,[x7]'), (16, 'x,x', 'ldp x{0},x{1},[x7]', 'stp x3,x3,[x7]'),
             (16, 'q', 'ldr q{0},[x7]', 'str q20,[x7]'), (16, '16b', 'ld1 {{v{0}.16b}},[x7]', 'st1 {{v20.16b}},[x7]'), (32, 'q,q', 'ldp q{0},q{1},[x7]', 'stp q20,q21,[x7]')]
    for size, n, load, store in kinds:
        for where, at in places[size]:
            for what, l in (('load', load), ('store', store)):
                name = '%s %s %s' % (what, n, where)
                PRE[name] = base(at)
                free(name, [l.format(a, b) for a, b in ((8, 9), (10, 11), (12, 13), (14, 15))], 4)
    for n, l in (('w', 'ldr w4,[x7,x4]'), ('x', 'ldr x4,[x7,x4]')):
        for where, at in places[4 if n == 'w' else 8]:
            name = 'load %s %s, waited for' % (n, where)
            PRE[name] = base(at); chain(name, l)
    for where, at in places[16]:
        name = 'load q %s, waited for + fmov' % where
        PRE[name] = base(at); chain(name, 'ldr q0,[x7,x4]', 'fmov x4,d0')
    for name, at, ls in (('store x, load x', 0, ('str x4,[x7]', 'ldr x4,[x7]')), ('store x, load x over a line', 60, ('str x4,[x7]', 'ldr x4,[x7]')), ('store 2 w, load x', 0, ('str w4,[x7]', 'str w4,[x7,#4]', 'ldr x4,[x7]')),
                         ('store x, load b', 0, ('str x4,[x7]', 'ldrb w4,[x7,#1]')), ('4 bytes one by one', 1, ('ldrb w8,[x7,x4]', 'ldrb w9,[x7,#1]', 'ldrb w10,[x7,#2]', 'ldrb w11,[x7,#3]', 'orr w8,w8,w9,lsl #8', 'orr w10,w10,w11,lsl #8', 'orr w4,w8,w10,lsl #16'))):
        PRE[name] = base(at); chain(name, *ls)

{'neon': neon, 'int': integer, 'unaligned': unaligned}[sys.argv[1] if len(sys.argv) > 1 else 'neon']()

with open('neon-cost.S', 'w') as f:
    f.write('\t.arch armv8-a+simd+crc\n\t.text\n')
    def loop(i, lines, rep, pre=()):
        f.write('\t.balign 64\n\t.globl loop%d\nloop%d:\n' % (i, i))
        save = [(8, 0), (10, 16), (12, 32), (14, 48)]   # the caller's d8-d15
        f.write('\tsub sp,sp,#64\n' + ''.join('\tstp d%d,d%d,[sp,#%d]\n' % (r, r + 1, o) for r, o in save))
        f.write(''.join('\t%s\n' % l for l in pre) + '1:\n' + ''.join('\t%s\n' % l for _ in range(rep) for l in lines) + '\tsubs x0,x0,#1\n\tb.ne 1b\n')
        f.write(''.join('\tldp d%d,d%d,[sp,#%d]\n' % (r, r + 1, o) for r, o in save) + '\tadd sp,sp,#64\n\tret\n')
    loop(0, ['add x4,x4,x3'], 64)
    for i, (n, k, ls, c) in enumerate(V, 1): loop(i, ls, 64 if k == 'chain' else max(1, 64 // len(ls)), PRE.get(n, ()))
with open('neon-cost.h', 'w') as f:
    for i in range(len(V) + 1): f.write('extern void loop%d(long,void*,void*,long,long,void*,void*);\n' % i)
    f.write('static const struct { void (*run)(long,void*,void*,long,long,void*,void*); const char *name, *kind; int count; } loops[] = {\n\t{ loop0, "add x", "chain", 64 },\n')
    for i, (n, k, ls, c) in enumerate(V, 1): f.write('\t{ loop%d, "%s", "%s", %d },\n' % (i, n, k, 64 if k == 'chain' else max(1, 64 // len(ls)) * c))
    f.write('};\n')
print(len(V))
