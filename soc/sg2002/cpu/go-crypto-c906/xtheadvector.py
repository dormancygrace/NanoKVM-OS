#!/usr/bin/env python3
"""XTheadVector encoder, GNU as check and ChaCha round schedule shared by the
C906 generators (gen_chacha_linux.py, gen_salsa20_c906.py).

Each vector instruction is a V: its text for GNU as and its word, computed by
the field encoder below, written from the T-Head XTheadVector / RVV 0.7.1
instruction formats. verify() assembles the texts with GNU as
(-march=rv64gc_xtheadvector_xtheadbb) and fails if a word differs or objdump
does not decode it back to the same th.* mnemonic.
"""
from pathlib import Path
import re, subprocess, sys, tempfile

# ---------------------------------------------------------------- encoder ---
# Register numbers -> ABI names used by GNU as / objdump.
ABI = {0: 'zero', 1: 'ra', 2: 'sp', 5: 't0', 6: 't1', 7: 't2', 8: 's0', 9: 's1', 10: 'a0', 11: 'a1', 12: 'a2',
       13: 'a3', 14: 'a4', 15: 'a5', 16: 'a6', 17: 'a7', 18: 's2', 19: 's3', 20: 's4', 21: 's5', 22: 's6',
       23: 's7', 24: 's8', 25: 's9', 26: 's10', 27: 's11', 28: 't3', 29: 't4', 30: 't5', 31: 't6'}

OP_V, LOAD_FP, STORE_FP = 0x57, 0x07, 0x27
OPIVV, OPMVV, OPIVI, OPIVX, OPMVX = 0, 2, 3, 4, 6
FUNCT6 = {'vmacc': 0b101101, 'vadd': 0b000000, 'vand': 0b001001, 'vor': 0b001010, 'vxor': 0b001011,
          'vrgather': 0b001100, 'vmv': 0b010111, 'vsll': 0b100101, 'vsrl': 0b101000}
SEW = {8: 0, 16: 1, 32: 2, 64: 3}
LMUL = {1: 0, 2: 1, 4: 2, 8: 3}


def opv(funct6, vm, vs2, rs1, funct3, vd):
    return funct6 << 26 | vm << 25 | vs2 << 20 | rs1 << 15 | funct3 << 12 | vd << 7 | OP_V


class V:
    """One vector instruction: GNU text plus the spec encoding."""

    def __init__(self, text, word):
        self.text, self.word = text, word


def vv(op, vd, vs2, vs1):
    return V(f'th.{op}.vv v{vd},v{vs2},v{vs1}', opv(FUNCT6[op], 1, vs2, vs1, OPIVV, vd))


def vi(op, vd, vs2, imm):
    assert 0 <= imm < 32  # vsll/vsrl take an unsigned 5 bit shift amount
    return V(f'th.{op}.vi v{vd},v{vs2},{imm}', opv(FUNCT6[op], 1, vs2, imm, OPIVI, vd))


def vx(op, vd, vs2, rs1):
    return V(f'th.{op}.vx v{vd},v{vs2},{ABI[rs1]}', opv(FUNCT6[op], 1, vs2, rs1, OPIVX, vd))


def vmacc_vx(vd, rs1, vs2):
    # vd += x[rs1] * vs2 (low SEW bits of the product), OPMVX.
    return V(f'th.vmacc.vx v{vd},{ABI[rs1]},v{vs2}', opv(FUNCT6['vmacc'], 1, vs2, rs1, OPMVX, vd))


def srriw(rd, rs1, imm):
    # XTheadBb rotate right word: custom-0, funct7 0001010, funct3 001; the
    # result is sign-extended like the other W instructions.
    assert 0 <= imm < 32
    return V(f'th.srriw {ABI[rd]},{ABI[rs1]},{imm}', 0b0001010 << 25 | imm << 20 | rs1 << 15 | 0b001 << 12 | rd << 7 | 0x0b)


def vmv_v_x(vd, rs1):
    return V(f'th.vmv.v.x v{vd},{ABI[rs1]}', opv(FUNCT6['vmv'], 1, 0, rs1, OPIVX, vd))


def vmv_v_v(vd, vs1):
    return V(f'th.vmv.v.v v{vd},v{vs1}', opv(FUNCT6['vmv'], 1, 0, vs1, OPIVV, vd))


def vid(vd):
    # VMUNARY0 (funct6 010110), OPMVV, vs1 = 10001.
    return V(f'th.vid.v v{vd}', opv(0b010110, 1, 0, 0b10001, OPMVV, vd))


def vsetvli(rd, rs1, sew, lmul):
    # 0.7.1 vtype: vediv[6:5] = 0 (d1), vsew[4:2], vlmul[1:0]; bit 31 = 0.
    vtype = SEW[sew] << 2 | LMUL[lmul]
    return V(f'th.vsetvli {ABI[rd]},{ABI[rs1]},e{sew},m{lmul},d1',
             vtype << 20 | rs1 << 15 | 0b111 << 12 | rd << 7 | OP_V)


def mem(opcode, nf, mop, vreg, rs1, rs2):
    # nf[31:29] = fields - 1, mop[28:26], vm = 1, lumop/sumop or stride
    # register, width 111 (SEW-wide elements).
    return (nf - 1) << 29 | mop << 26 | 1 << 25 | rs2 << 20 | rs1 << 15 | 0b111 << 12 | vreg << 7 | opcode


def vle(vd, rs1):
    return V(f'th.vle.v v{vd},({ABI[rs1]})', mem(LOAD_FP, 1, 0b000, vd, rs1, 0))


def vse(vs3, rs1):
    return V(f'th.vse.v v{vs3},({ABI[rs1]})', mem(STORE_FP, 1, 0b000, vs3, rs1, 0))


def vssseg(nf, vs3, rs1, rs2):
    # Strided segment store: segment j holds element j of v(vs3)..v(vs3+nf-1)
    # at rs1 + j*rs2.
    return V(f'th.vssseg{nf}e.v v{vs3},({ABI[rs1]}),{ABI[rs2]}', mem(STORE_FP, nf, 0b010, vs3, rs1, rs2))

# ------------------------------------------------------- ChaCha schedule ---

COLUMNS = [(0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15)]
DIAGONALS = [(0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)]
SIGMA = [0x61707865, 0x3320646e, 0x79622d32, 0x6b206574]


class Regs:
    """Which vector register holds each state word. A rotate writes its
    result to the word's other register: words 4..7 and 12..15, rotated
    twice per round, alternate between their own register and a partner
    (v16..v19, v21..v24; v20 holds the counters), so every word is back
    in its own register after each round."""

    def __init__(self):
        self.word = list(range(16))
        self.partner = {12: 16, 13: 17, 14: 18, 15: 19, 4: 21, 5: 22, 6: 23, 7: 24}

    def other(self, w):
        return self.partner[w] if self.word[w] == w else w


def vector_round(quads, r, mulreg):
    """One ChaCha round, four quarter rounds, for the four vector blocks.

    XTheadVector has no rotate. rotl(x, k) = (x >> (32 - k)) + x * 2^k
    mod 2^32: vsrl into a temporary, then vmacc.vx adds x times 2^k, two
    instructions where shift, shift and or take three. mulreg maps each
    rotate count k to the register holding 2^k."""
    out = []

    def step(add, xor, rot):
        w = r.word
        for q in quads:
            out.append(vv('vadd', w[q[add[0]]], w[q[add[0]]], w[q[add[1]]]))
        for q in quads:
            out.append(vv('vxor', w[q[xor]], w[q[xor]], w[q[add[0]]]))
        for q in quads:
            out.append(vi('vsrl', r.other(q[xor]), w[q[xor]], 32 - rot))
        for q in quads:
            out.append(vmacc_vx(r.other(q[xor]), mulreg[rot], w[q[xor]]))
        for q in quads:
            w[q[xor]] = r.other(q[xor])
    step((0, 1), 3, 16)
    step((2, 3), 1, 12)
    step((0, 1), 3, 8)
    step((2, 3), 1, 7)
    return out


def scalar_round(quads, sregs, add, xor):
    """The same round for the scalar block, its state words in the registers
    sregs. XTheadBb rotates in one instruction: th.srriw, rotate right by
    32 - k. add(d, s) and xor(d, s) format the other two instructions."""
    out = []

    def step(a, x, rot):
        for q in quads:
            out.append(add(q[a[0]], q[a[1]]))
        for q in quads:
            out.append(xor(q[x], q[a[0]]))
        for q in quads:
            out.append(srriw(sregs[q[x]], sregs[q[x]], 32 - rot))
    step((0, 1), 3, 16)
    step((2, 3), 1, 12)
    step((0, 1), 3, 8)
    step((2, 3), 1, 7)
    return out


def double_round(mulreg, sregs, add, xor):
    """One double round: vector and scalar instructions interleaved evenly. The
    C906 issues scalar ones while the 64-bit vector datapath still works on a
    128-bit vector one. Every state word ends in its own vector register."""
    r = Regs()
    vec = vector_round(COLUMNS, r, mulreg) + vector_round(DIAGONALS, r, mulreg)
    sca = scalar_round(COLUMNS, sregs, add, xor) + scalar_round(DIAGONALS, sregs, add, xor)
    assert r.word == list(range(16)) and len(vec) == 128 and len(sca) == 96
    out, k = [], 0
    for n, v in enumerate(vec):
        out.append(v)
        while k < len(sca) and k * len(vec) < (n + 1) * len(sca):
            out.append(sca[k])
            k += 1
    return out + sca[k:]


def verify(prefix, vectors):
    unique = {}
    for v in vectors:
        assert unique.setdefault(v.text, v.word) == v.word
    with tempfile.TemporaryDirectory() as d:
        src = Path(d) / 'v.s'
        src.write_text(''.join(t + '\n' for t in unique))
        obj = Path(d) / 'v.o'
        subprocess.run([prefix + 'as', '-march=rv64gc_xtheadvector_xtheadbb', '-o', str(obj), str(src)], check=True)
        dump = subprocess.run([prefix + 'objdump', '-d', str(obj)], check=True, capture_output=True, text=True).stdout
    got = [(int(m.group(1), 16), ' '.join(m.group(2).split()))
           for m in re.finditer(r'^\s*[0-9a-f]+:\s+([0-9a-f]{8})\s+(.*)$', dump, re.M)]
    if len(got) != len(unique):
        sys.exit(f'objdump returned {len(got)} instructions for {len(unique)}')
    for (text, word), (asword, astext) in zip(unique.items(), got):
        if word != asword:
            sys.exit(f'{text}: encoder {word:#010x}, GNU as {asword:#010x}')
        if astext.replace(' ', '') != text.replace(' ', ''):
            sys.exit(f'{text}: objdump decodes {word:#010x} as {astext}')
    return len(unique)
