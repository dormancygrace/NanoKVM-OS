#!/usr/bin/env python3
"""axpack: pack a file into an AX620E GZIPD payload and an Axera signed image.

Written from the data layout of stock images and checked on the GZIPD block of a
Pro; the format is described in ../README.md.
Usage:
  axpack.py pack <in> <out.payload> [--mode lit|lz] [--block BYTES] [--x N] [--fill unused|zero]
  axpack.py sign <payload> <out.img> --key private.pem
  axpack.py check <payload|img> [--expect raw]   (decodes with the built-in reference decoder)
"""
import argparse, hashlib, struct, subprocess, sys, tempfile, os

# ---------------------------------------------------------------- CRC-32/MPEG-2
_T = []
for i in range(256):
    c = i << 24
    for _ in range(8):
        c = ((c << 1) ^ 0x04C11DB7) & 0xFFFFFFFF if c & 0x80000000 else (c << 1) & 0xFFFFFFFF
    _T.append(c)

def crc32_mpeg2(b, c=0xFFFFFFFF):
    t = _T
    for x in b:
        c = ((c << 8) & 0xFFFFFFFF) ^ t[(c >> 24) ^ x]
    return c

# ---------------------------------------------------------------- DEFLATE distance codes
DBASE = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769,
         1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577]
DEXTRA = [0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13]
WINDOW = 4096          # distance symbols 0..23 only
MAXDIST = 4095         # device: a match at distance 4096 decodes wrong (GZIPD bench)
TOKGROUP = 4096        # device: table field x must count the block's 4096-token groups
MINM, MAXM = 3, 258
LIT_MAXLEN, DIST_MAXLEN = 21, 14
LIT_ENTRIES, DIST_ENTRIES = 22, 15
DIST_SLOTS = 24        # then one 8-bit field (meaning unknown; stock values vary)

_DSYM = [0] * (WINDOW + 1)
for s in range(24):
    for d in range(DBASE[s], min(DBASE[s] + (1 << DEXTRA[s]), WINDOW + 1)):
        _DSYM[d] = s

# ---------------------------------------------------------------- length-limited Huffman
def code_lengths(freqs, maxlen):
    """freqs: dict sym->count (>0). Returns dict sym->length, Kraft sum < 1 (all-ones code at
    the longest length stays free), every length <= maxlen. Uses package-merge with one extra
    escape leaf that is then dropped."""
    ESC = -1
    leaves = sorted([(f, s) for s, f in freqs.items()] + [(1, ESC)])
    n = len(leaves)
    if n > (1 << maxlen):
        raise ValueError('alphabet too large for maxlen')
    orig = [(f, (s,)) for f, s in leaves]
    cur = orig
    for _ in range(maxlen - 1):
        pk = [(cur[i][0] + cur[i + 1][0], cur[i][1] + cur[i + 1][1]) for i in range(0, len(cur) - 1, 2)]
        merged, i, j = [], 0, 0
        while i < len(orig) or j < len(pk):
            if j >= len(pk) or (i < len(orig) and orig[i][0] <= pk[j][0]):
                merged.append(orig[i]); i += 1
            else:
                merged.append(pk[j]); j += 1
        cur = merged
    L = {s: 0 for _, s in leaves}
    for _, syms in cur[:2 * n - 2]:
        for s in syms:
            L[s] += 1
    del L[ESC]
    assert all(1 <= v <= maxlen for v in L.values())
    assert sum(2.0 ** -v for v in L.values()) < 1.0
    return L

def canonical(lengths, nentries):
    """lengths: sym->len. Returns (entries [(lim,cum)], symbol list in code order, codes sym->(code,len))."""
    order = sorted(lengths, key=lambda s: (lengths[s], s))
    count = [0] * nentries
    for s in order:
        count[lengths[s]] += 1
    entries, lim, cum = [], 0, 0
    first = [0] * nentries
    for L in range(nentries):
        first[L] = lim * 2 if L else 0
        lim = (lim * 2 if L else 0) + count[L]
        cum += count[L]
        entries.append((lim, cum))
    codes, nxt = {}, first[:]
    for s in order:
        L = lengths[s]
        codes[s] = (nxt[L], L)
        nxt[L] += 1
    top = nentries - 1
    assert entries[top][0] <= (1 << top) - 1, 'all-ones code must stay free'
    return entries, order, codes

# ---------------------------------------------------------------- bit writer (MSB first)
class BitWriter:
    def __init__(self):
        self.buf = bytearray(); self.acc = 0; self.n = 0
    def put(self, v, n):
        if n == 0:
            return
        self.acc = (self.acc << n) | v; self.n += n
        while self.n >= 8:
            self.n -= 8
            self.buf.append((self.acc >> self.n) & 0xFF)
        self.acc &= (1 << self.n) - 1
    def flush(self, align=8):
        if self.n:
            self.put(0, 8 - self.n)
        while len(self.buf) % align:
            self.buf.append(0)
        return bytes(self.buf)

# ---------------------------------------------------------------- LZ77 (within one block)
def lz77(data, chain=24):
    toks = []          # int literal, or (length, distance)
    n = len(data); i = 0
    head = {}; prev = [-1] * n
    def insert(p):
        if p + 2 < n:
            k = data[p] | (data[p + 1] << 8) | (data[p + 2] << 16)
            prev[p] = head.get(k, -1); head[k] = p
    while i < n:
        best, bd = 0, 0
        if i + 2 < n:
            k = data[i] | (data[i + 1] << 8) | (data[i + 2] << 16)
            c = head.get(k, -1); steps = chain
            lim = min(MAXM, n - i)
            while c >= 0 and i - c <= MAXDIST and steps:
                if data[c + best] == data[i + best] if best < lim else False:
                    l = 0
                    while l < lim and data[c + l] == data[i + l]:
                        l += 1
                    if l > best:
                        best, bd = l, i - c
                        if l == lim:
                            break
                c = prev[c]; steps -= 1
        if best >= MINM:
            toks.append((best, bd))
            for p in range(i, i + best):
                insert(p)
            i += best
        else:
            toks.append(data[i]); insert(i); i += 1
    return toks

# ---------------------------------------------------------------- block encoder
def encode_block(raw, mode, x, fill, tail=0):
    toks = lz77(raw) if mode == 'lz' else list(raw)
    lf, df = {}, {}
    for t in toks:
        if isinstance(t, int):
            lf[t] = lf.get(t, 0) + 1
        else:
            s = t[0] - MINM + 256
            lf[s] = lf.get(s, 0) + 1
            ds = _DSYM[t[1]]
            df[ds] = df.get(ds, 0) + 1
    if not df:
        df = {0: 1}
    lent, lorder, lcodes = canonical(code_lengths(lf, LIT_MAXLEN), LIT_ENTRIES)
    dent, dorder, dcodes = canonical(code_lengths(df, DIST_MAXLEN), DIST_ENTRIES)
    # tables
    tw = BitWriter()
    for lim, cum in lent:
        tw.put((lim << 10) | cum, 32)
    # unused list slots: stock always fills them with one symbol that has no code
    fl = min(set(range(512)) - set(lorder)) if fill == 'unused' and len(lorder) < 512 else 0
    for k in range(512):
        tw.put(lorder[k] if k < len(lorder) else fl, 9)
    for lim, cum in dent:
        tw.put((lim << 6) | cum, 20)
    if x < 0:          # auto: 4096-token groups - 1 (device decodes x+1 whole groups), + (-x - 1)
        x = (len(toks) - 1) // TOKGROUP + (-x - 1)
    tw.put(x & 0xFFFFF, 20)
    fd = min(set(range(DIST_SLOTS)) - set(dorder)) if fill == 'unused' and len(dorder) < DIST_SLOTS else 0
    for k in range(DIST_SLOTS):
        tw.put(dorder[k] if k < len(dorder) else fd, 5)
    tw.put(tail & 0xFF, 8)
    table = tw.flush(1)
    assert len(table) == 720, len(table)
    # stream
    bw = BitWriter()
    for t in toks:
        if isinstance(t, int):
            bw.put(*lcodes[t])
        else:
            bw.put(*lcodes[t[0] - MINM + 256])
            ds = _DSYM[t[1]]
            bw.put(*dcodes[ds])
            bw.put(t[1] - DBASE[ds], DEXTRA[ds])
    return table, bw.flush(8)

def pack(raw, mode='lz', block=0, x=-1, fill='unused', pad8=True, tail=0):
    if pad8 and len(raw) % 8:
        raw = raw + bytes(8 - len(raw) % 8)
    if block <= 0:  # one block: a non-last block must end on a 4096-token group
        block = (len(raw) + 7) & ~7
    assert block % 8 == 0
    body = bytearray(); out_end = 0; nblk = 0
    for off in range(0, len(raw), block):
        chunk = raw[off:off + block]
        table, data = encode_block(chunk, mode, x, fill, tail)
        out_end += len(chunk)
        b = (out_end >> 3) - 1
        body += struct.pack('<IIII', len(data) - 1, crc32_mpeg2(data), b, crc32_mpeg2(chunk))
        body += table + data
        nblk += 1
    isize = 16 + len(body)
    hdr = b'20' + struct.pack('<HIII', nblk, len(raw), isize, crc32_mpeg2(body))
    return hdr + bytes(body)

# ---------------------------------------------------------------- reference decoder (no escapes)
def decode(payload):
    if payload[:2] != b'20':
        payload = payload[1024:]
    nblk, osize, isize, crc = struct.unpack_from('<HIII', payload, 2)
    assert crc32_mpeg2(payload[16:isize]) == crc, 'payload crc'
    out = bytearray(); o = 16; prev_end = 0
    for bi in range(nblk):
        a, c1, b, c2 = struct.unpack_from('<IIII', payload, o)
        t = payload[o + 16:o + 736]; data = payload[o + 736:o + 737 + a]
        assert crc32_mpeg2(data) == c1, 'block %d data crc' % bi
        end = (b + 1) * 8
        if bi == nblk - 1:
            end = max(end, osize)
        bits = int.from_bytes(t, 'big'); TB = 720 * 8
        def tf(pos, n): return (bits >> (TB - pos - n)) & ((1 << n) - 1)
        lent = [(tf(32 * k, 22), tf(32 * k + 22, 10)) for k in range(22)]
        lsym = [tf(704 + 9 * k, 9) for k in range(512)]
        dent = [(tf(5312 + 20 * k, 14), tf(5312 + 20 * k + 14, 6)) for k in range(15)]
        dsym = [tf(5312 + 320 + 5 * k, 5) for k in range(DIST_SLOTS)]
        # fast decode tables: map (len, code) -> sym
        def mk(ent, syms):
            m = {}; prev_lim = 0
            for L, (lim, cum) in enumerate(ent):
                cnt = lim - 2 * prev_lim if L else lim
                for j in range(cnt):
                    code = lim - cnt + j
                    m[(L, code)] = syms[cum - cnt + j]
                prev_lim = lim
            return m
        lm, dm = mk(lent, lsym), mk(dent, dsym)
        v = int.from_bytes(data, 'big'); NB = len(data) * 8; pos = 0
        def rd(n):
            nonlocal pos
            r = (v >> (NB - pos - n)) & ((1 << n) - 1) if n else 0
            pos += n; return r
        def sym(m, maxl):
            code = 0
            for L in range(1, maxl + 1):
                code = (code << 1) | rd(1)
                s = m.get((L, code))
                if s is not None:
                    return s
            raise ValueError('escape/invalid code at bit %d' % pos)
        start = len(out)
        while len(out) - prev_end < end - prev_end:
            s = sym(lm, 21)
            if s < 256:
                out.append(s); continue
            ds = sym(dm, 14)
            dist = DBASE[ds] + rd(DEXTRA[ds])
            L = s - 256 + MINM
            if dist > len(out) - start:
                raise ValueError('distance before block start')
            sp = len(out) - dist
            for k in range(L):
                out.append(out[sp + k])
        assert crc32_mpeg2(bytes(out[start:start + (end - prev_end)])) == c2, 'block %d out crc' % bi
        prev_end = end
        o += 737 + a
    return bytes(out[:osize])

# ---------------------------------------------------------------- Axera 1 KiB header
def sign(payload, keyfile, capability=0x54FAFE):
    n_hex = subprocess.run(['openssl', 'rsa', '-in', keyfile, '-noout', '-modulus'],
                           capture_output=True, text=True, check=True).stdout.strip().split('=')[1]
    n = int(n_hex, 16)
    with tempfile.NamedTemporaryFile(delete=False) as f:
        f.write(payload); pf = f.name
    try:
        sig = subprocess.run(['openssl', 'dgst', '-sha256', '-sign', keyfile, pf],
                             capture_output=True, check=True).stdout
    finally:
        os.unlink(pf)
    assert len(sig) == 256
    h = bytearray(1024)
    s = 0
    for i in range(0, len(payload) // 4):
        s = (s + struct.unpack_from('<i', payload, 4 * i)[0]) & 0xFFFFFFFF
    struct.pack_into('<IIII', h, 4, 0x55543322, capability, len(payload), 0)
    struct.pack_into('<I', h, 20, s)
    struct.pack_into('<I', h, 44, 0x02000800)
    h[48:48 + 256] = n.to_bytes(256, 'little')
    struct.pack_into('<I', h, 48 + 384, 0x02010020)
    h[48 + 388:48 + 392] = (65537).to_bytes(4, 'little')
    struct.pack_into('<I', h, 48 + 392, 0x01000800)
    h[48 + 396:48 + 396 + 256] = sig[::-1]
    cs = 0
    for i in range(2, (1024 - 8) // 4):
        cs = (cs + struct.unpack_from('<i', h, 4 * i)[0]) & 0xFFFFFFFF
    struct.pack_into('<I', h, 0, cs)
    return bytes(h) + payload

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('cmd', choices=['pack', 'sign', 'check', 'hdrcheck'])
    ap.add_argument('inp'); ap.add_argument('out', nargs='?')
    ap.add_argument('--mode', default='lz', choices=['lz', 'lit'])
    ap.add_argument('--block', type=int, default=0)
    ap.add_argument('--x', type=int, default=-1)
    ap.add_argument('--fill', default='unused', choices=['unused', 'zero'])
    ap.add_argument('--tail', type=int, default=0)
    ap.add_argument('--key'); ap.add_argument('--expect')
    a = ap.parse_args()
    data = open(a.inp, 'rb').read()
    if a.cmd == 'pack':
        p = pack(data, a.mode, a.block, a.x, a.fill, tail=a.tail)
        open(a.out, 'wb').write(p)
        print('packed %d -> %d bytes, sha256 %s' % (len(data), len(p), hashlib.sha256(p).hexdigest()))
    elif a.cmd == 'sign':
        img = sign(data, a.key)
        open(a.out, 'wb').write(img)
        print('signed %d bytes, sha256 %s' % (len(img), hashlib.sha256(img).hexdigest()))
    elif a.cmd == 'check':
        out = decode(data)
        print('decoded %d bytes, sha256 %s' % (len(out), hashlib.sha256(out).hexdigest()))
        if a.expect:
            exp = open(a.expect, 'rb').read()
            exp = exp + bytes(len(out) - len(exp)) if len(out) > len(exp) else exp
            print('MATCH' if out == exp else 'MISMATCH')
            sys.exit(0 if out == exp else 1)
    elif a.cmd == 'hdrcheck':
        # recompute header fields of an existing signed image (validates sign() logic)
        h = data[:1024]; pl = data[1024:1024 + struct.unpack_from('<I', h, 12)[0]]
        s = 0
        for i in range(len(pl) // 4):
            s = (s + struct.unpack_from('<i', pl, 4 * i)[0]) & 0xFFFFFFFF
        cs = 0
        for i in range(2, 254):
            cs = (cs + struct.unpack_from('<i', h, 4 * i)[0]) & 0xFFFFFFFF
        print('img_check_sum', hex(s), 'stored', hex(struct.unpack_from('<I', h, 20)[0]),
              '| hdr sum', hex(cs), 'stored', hex(struct.unpack_from('<I', h, 0)[0]))

if __name__ == '__main__':
    main()
