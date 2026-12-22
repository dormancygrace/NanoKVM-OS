#!/usr/bin/env python3
"""axpack: pack a file into an AX620E GZIPD payload and an Axera signed image.

Written from the data layout of stock images and checked on the GZIPD block of a
Pro; the format is described in ../README.md.
Usage:
  axpack.py pack <in> <out.payload> [--mode lz|lit]
  axpack.py sign <payload> <out.img> --key private.pem
  axpack.py check <payload|img> [--expect raw]   (validates, then decodes with the reference decoder)
  axpack.py hdrcheck <img>                       (validates the Axera header only)
  axpack.py spl <spl.bin> <out.img> --key private.pem --fw engine.bin
                                     (the boot ROM's 256 KiB first stage)
  axpack.py ddrinit <out.img> --key private.pem         (the DDR-init partition: a header, no payload)
  axpack.py fdl1 <fdl.bin> <out.img> --key private.pem --fw engine.bin
                                     (the first download agent of the boot ROM's USB mode)
  axpack.py fdl2 <u-boot.bin> <out.img> --key private.pem   (the second one: a raw payload)
Every command exits 1 with a message on a malformed input.
"""
import argparse, hashlib, os, re, struct, subprocess, sys, tempfile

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

def crc8(b):
    """CRC-8, polynomial 0x07, initial 0, MSB first: the last table byte of each block.
    Every stock block carries it; the device does not check it."""
    c = 0
    for x in b:
        c ^= x
        for _ in range(8):
            c = ((c << 1) ^ 0x07) & 0xFF if c & 0x80 else (c << 1) & 0xFF
    return c

# ---------------------------------------------------------------- DEFLATE distance codes
DBASE = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769,
         1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577]
DEXTRA = [0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13]
WINDOW = 4096          # distance symbols 0..23 only
MAXDIST = 4095         # distance 4096 is reserved: (3, 4096) is the end-of-stream token
EOS = (3, 4096)        # ends the last block; the device flags an error without it
TOKGROUP = 4096        # device: table field x must count the block's 4096-token groups
MINM, MAXM = 3, 258
LIT_MAXLEN, DIST_MAXLEN = 21, 14
LIT_ENTRIES, DIST_ENTRIES = 22, 15
DIST_SLOTS = 24        # then the CRC-8 of the 719 table bytes before it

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
def encode_block(raw, mode, x, fill, last):
    toks = lz77(raw) if mode == 'lz' else list(raw)
    if last:
        toks.append(EOS)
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
    table = tw.flush(1)
    assert len(table) == 719, len(table)
    table += bytes([crc8(table)])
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

def pack(raw, mode='lz'):
    """One block: a block that is not the last must hold a whole number of 4096-token
    groups, which a split on byte boundaries cannot promise. The input is padded with zeros
    to a multiple of 8 bytes, the unit of the output size fields."""
    if len(raw) % 8:
        raw = raw + bytes(8 - len(raw) % 8)
    need(raw, 'empty input')
    block = len(raw)
    x, fill = -1, 'unused'
    body = bytearray(); out_end = 0; nblk = 0
    for off in range(0, len(raw), block):
        chunk = raw[off:off + block]
        table, data = encode_block(chunk, mode, x, fill, off + block >= len(raw))
        out_end += len(chunk)
        b = (out_end >> 3) - 1
        body += struct.pack('<IIII', len(data) - 1, crc32_mpeg2(data), b, crc32_mpeg2(chunk))
        body += table + data
        nblk += 1
    isize = 16 + len(body)
    hdr = b'20' + struct.pack('<HIII', nblk, len(raw), isize, crc32_mpeg2(body))
    return hdr + bytes(body)

# ---------------------------------------------------------------- validation
class FormatError(Exception):
    pass

def need(cond, msg):
    """A mandatory check: raises instead of assert, so python -O keeps it."""
    if not cond:
        raise FormatError(msg)

HDR_SIZE = 1024
HDR_MAGIC = 0x55543322
KEY_BITS = 2048
KEY_E = 65537

def word_sum(b, first, last):
    s = 0
    for i in range(first, last):
        s = (s + struct.unpack_from('<i', b, 4 * i)[0]) & 0xFFFFFFFF
    return s

def split_image(data):
    """Returns (header or None, payload). The Axera magic at offset 4 decides first, since the
    header's own sum in bytes 0-3 can start with the GZIPD magic: such a file must be a complete
    Axera image (size, both sums, key parameters; the signature itself is not verified here).
    Otherwise a file that starts with the GZIPD magic is a bare payload."""
    if len(data) < 8 or struct.unpack_from('<I', data, 4)[0] != HDR_MAGIC:
        need(data[:2] == b'20', 'neither a GZIPD payload nor an Axera image')
        return None, data
    need(len(data) >= HDR_SIZE, 'Axera image shorter than its %d-byte header' % HDR_SIZE)
    h = data[:HDR_SIZE]
    size = struct.unpack_from('<I', h, 12)[0]
    need(16 <= size <= len(data) - HDR_SIZE,
         'Axera header payload size %d, the file holds %d bytes after the header'
         % (size, len(data) - HDR_SIZE))
    need(size % 4 == 0, 'Axera header payload size %d is not a multiple of 4' % size)
    stored, calc = struct.unpack_from('<I', h, 0)[0], word_sum(h, 2, (HDR_SIZE - 8) // 4)
    need(stored == calc, 'Axera header sum %#x, computed %#x' % (stored, calc))
    payload = data[HDR_SIZE:HDR_SIZE + size]
    stored, calc = struct.unpack_from('<I', h, 20)[0], word_sum(payload, 0, size // 4)
    need(stored == calc, 'Axera payload sum %#x, computed %#x' % (stored, calc))
    need(struct.unpack_from('<I', h, 44)[0] == 0x02000800, 'Axera header: not an RSA-2048 key')
    e = int.from_bytes(h[48 + 388:48 + 392], 'little')
    need(e == KEY_E, 'Axera header: public exponent %d, expected %d' % (e, KEY_E))
    need(payload[:2] == b'20', 'no GZIPD payload behind the Axera header')
    return h, payload

# ---------------------------------------------------------------- reference decoder (no escapes)
class BitReader:
    """MSB-first reader over a bytes object, with a small accumulator."""
    def __init__(self, data):
        self.d = data; self.i = 0; self.acc = 0; self.n = 0
    def fill(self, n):
        while self.n < n:
            need(self.i < len(self.d), 'bit stream ends inside a code')
            self.acc = (self.acc << 8) | self.d[self.i]; self.i += 1; self.n += 8
    def peek(self, n):
        """Up to n bits, zero-padded past the end."""
        while self.n < n and self.i < len(self.d):
            self.acc = (self.acc << 8) | self.d[self.i]; self.i += 1; self.n += 8
        if self.n >= n:
            return self.acc >> (self.n - n)
        return self.acc << (n - self.n)
    def skip(self, n):
        self.fill(n); self.n -= n; self.acc &= (1 << self.n) - 1
    def read(self, n):
        if n == 0:
            return 0
        self.fill(n); self.n -= n
        r = self.acc >> self.n; self.acc &= (1 << self.n) - 1
        return r
    def left(self):
        return self.n + 8 * (len(self.d) - self.i)

class Huffman:
    """Canonical decoder for the table layout: entries[L] = (lim, cum) per length."""
    def __init__(self, entries, syms, maxlen, name):
        self.maxlen = maxlen
        top = len(entries) - 1
        need(entries[top][0] <= (1 << top) - 1, '%s table: the all-ones code is used' % name)
        self.first, self.lim, self.base = [], [], []
        prev = 0
        for L, (lim, cum) in enumerate(entries):
            cnt = lim - 2 * prev if L else lim
            need(0 <= cnt <= cum and cum <= len(syms), '%s table: bad entry at length %d' % (name, L))
            self.first.append(lim - cnt); self.lim.append(lim); self.base.append(cum - cnt)
            prev = lim
        self.syms = syms
    def decode(self, br):
        v = br.peek(self.maxlen)
        for L in range(1, self.maxlen + 1):
            code = v >> (self.maxlen - L)
            if code < self.lim[L]:
                need(code >= self.first[L], 'invalid code')
                br.skip(L)
                return self.syms[self.base[L] + code - self.first[L]]
        raise FormatError('escape or invalid code')

def decode(payload, groups=True):
    """Decodes the GZIPD subset emitted here (no escape codes, zero padding).
    Checks every CRC, the bounds, the 4096-token group
    field, the token count of non-last blocks and the bits after each block's last code.
    History carries across blocks, as on the device."""
    need(len(payload) >= 16 and payload[:2] == b'20', 'no GZIPD magic')
    nblk, osize, isize, crc = struct.unpack_from('<HIII', payload, 2)
    need(nblk >= 1, 'GZIPD: no blocks')
    need(16 <= isize <= len(payload), 'GZIPD: input size %d, payload holds %d' % (isize, len(payload)))
    need(crc32_mpeg2(payload[16:isize]) == crc, 'GZIPD: payload CRC')
    out = bytearray(); o = 16; prev_end = 0
    output_crc = 0xFFFFFFFF
    for bi in range(nblk):
        need(o + 16 + 720 + 1 <= isize, 'block %d: header beyond the payload' % bi)
        a, c1, b, c2 = struct.unpack_from('<IIII', payload, o)
        need(o + 736 + a + 1 <= isize, 'block %d: data beyond the payload' % bi)
        t = payload[o + 16:o + 736]; data = payload[o + 736:o + 737 + a]
        need(crc32_mpeg2(data) == c1, 'block %d: data CRC' % bi)
        end = (b + 1) * 8
        last = bi == nblk - 1
        if last:
            need(abs(end - osize) < 8, 'block %d: output end %d, header output size %d' % (bi, end, osize))
            end = max(end, osize)
        need(end > prev_end, 'block %d: output end %d not after %d' % (bi, end, prev_end))
        tb = BitReader(t)
        lent = [(tb.read(22), tb.read(10)) for _ in range(LIT_ENTRIES)]
        lsym = [tb.read(9) for _ in range(512)]
        dent = [(tb.read(14), tb.read(6)) for _ in range(DIST_ENTRIES)]
        xfield = tb.read(20)
        dsym = [tb.read(5) for _ in range(DIST_SLOTS)]
        need(crc8(t[:719]) == t[719], 'block %d: table CRC-8' % bi)
        lh = Huffman(lent, lsym, LIT_MAXLEN, 'literal')
        dh = Huffman(dent, dsym, DIST_MAXLEN, 'distance')
        br = BitReader(data)
        start = len(out); ntok = 0
        while len(out) < end:
            s = lh.decode(br); ntok += 1
            if s < 256:
                out.append(s); continue
            ds = dh.decode(br)
            need(ds < len(DBASE), 'block %d: distance symbol %d' % (bi, ds))
            dist = DBASE[ds] + br.read(DEXTRA[ds])
            L = s - 256 + MINM
            need(dist <= MAXDIST, 'block %d: distance %d beyond the window' % (bi, dist))
            need(dist <= len(out), 'block %d: distance before the start of the output' % bi)
            need(len(out) + L <= end, 'block %d: match runs past the block end' % bi)
            sp = len(out) - dist
            if dist >= L:
                out += out[sp:sp + L]
            else:
                for k in range(L):
                    out.append(out[sp + k])
        if last:
            s = lh.decode(br); ntok += 1
            need(s == EOS[0] - MINM + 256, 'block %d: no end-of-stream token' % bi)
            ds = dh.decode(br)
            need(ds < len(DBASE) and DBASE[ds] + br.read(DEXTRA[ds]) == EOS[1],
                 'block %d: no end-of-stream token' % bi)
        rest = br.left()
        need(rest < 64 and br.read(rest) == 0, 'block %d: %d stray bits after the last code' % (bi, rest))
        if groups:
            need(xfield == (ntok - 1) // TOKGROUP,
                 'block %d: group field %d, %d tokens need %d' % (bi, xfield, ntok, (ntok - 1) // TOKGROUP))
            need(last or ntok % TOKGROUP == 0,
                 'block %d: %d tokens, a block that is not the last needs a multiple of %d'
                 % (bi, ntok, TOKGROUP))
        # Each output CRC covers the entire prefix up to this block end.
        output_crc = crc32_mpeg2(out[start:end], output_crc)
        need(output_crc == c2, 'block %d: output CRC' % bi)
        prev_end = end
        o += 737 + a
    need(o == isize, 'GZIPD: %d bytes after the last block' % (isize - o))
    return bytes(out[:osize])

# ---------------------------------------------------------------- Axera 1 KiB header
def openssl(*args, **kw):
    return subprocess.run(['openssl', *args], capture_output=True, check=True, **kw)

def rsa_sign(payload, keyfile):
    """Returns the key's modulus and the RSA-2048 SHA-256 PKCS#1 v1.5 signature of payload.
    The header carries the key as RSA-2048 with exponent 65537, so any other key is
    refused; the signature is verified with the public key before it is used."""
    text = openssl('pkey', '-in', keyfile, '-noout', '-text', text=True).stdout
    need(re.search(r'Private-Key: \(%d bit' % KEY_BITS, text), 'the key is not RSA-%d' % KEY_BITS)
    need(re.search(r'publicExponent: %d ' % KEY_E, text), 'the key exponent is not %d' % KEY_E)
    n_hex = openssl('rsa', '-in', keyfile, '-noout', '-modulus', text=True).stdout.strip().split('=')[1]
    n = int(n_hex, 16)
    need(n.bit_length() == KEY_BITS, 'the modulus is not %d bits' % KEY_BITS)
    with tempfile.TemporaryDirectory() as d:
        pf, sf, kf = (os.path.join(d, x) for x in ('payload', 'sig', 'pub.pem'))
        open(pf, 'wb').write(payload)
        openssl('dgst', '-sha256', '-sign', keyfile, '-out', sf, pf)
        openssl('pkey', '-in', keyfile, '-pubout', '-out', kf)
        v = subprocess.run(['openssl', 'dgst', '-sha256', '-verify', kf, '-signature', sf, pf],
                           capture_output=True)
        need(v.returncode == 0, 'the signature does not verify with the public key')
        sig = open(sf, 'rb').read()
    need(len(sig) == KEY_BITS // 8, 'signature of %d bytes' % len(sig))
    return n, sig

def header(payload, keyfile, capability, key_at, e_at, sig_at):
    """The fields every Axera header shares: sum, magic, capability, payload size and sum,
    and the key and signature, both little-endian, at the offsets of the header's kind."""
    need(len(payload) % 4 == 0, 'payload size %d is not a multiple of 4' % len(payload))
    n, sig = rsa_sign(payload, keyfile)
    h = bytearray(HDR_SIZE)
    struct.pack_into('<IIII', h, 4, HDR_MAGIC, capability, len(payload), 0)
    struct.pack_into('<I', h, 20, word_sum(payload, 0, len(payload) // 4))
    struct.pack_into('<I', h, key_at - 4, 0x02000800)
    h[key_at:key_at + 256] = n.to_bytes(256, 'little')
    struct.pack_into('<I', h, e_at - 4, 0x02010020)
    h[e_at:e_at + 4] = KEY_E.to_bytes(4, 'little')
    struct.pack_into('<I', h, sig_at - 4, 0x01000800)
    h[sig_at:sig_at + 256] = sig[::-1]
    return h

def seal(h):
    struct.pack_into('<I', h, 0, word_sum(h, 2, (HDR_SIZE - 8) // 4))
    return bytes(h)

def sign(payload, keyfile, capability=0x54FAFE):
    """Header of the images the first stage loads (and of the DDR-init partition): room for
    a 3072-bit key, so the exponent and the signature sit behind 384 bytes."""
    return seal(header(payload, keyfile, capability, 48, 48 + 388, 48 + 396)) + payload

# ---------------------------------------------------------------- first stage for the boot ROM
SPL_COPY = 0x20000       # the ROM reads a copy at 0 and a backup copy 128 KiB later
SPL_FW = 0xCC00          # the security engine firmware member, in each copy
SPL_MAX = SPL_FW - HDR_SIZE
SPL_FW_MAX = SPL_COPY - SPL_FW

def sign_spl(spl, keyfile, fw, capability=0x54FAFE):
    """The ROM's header is the common one plus the flash geometry, the security engine
    firmware member (its size and word sum) and the
    on-chip memory start. Returns both copies, 256 KiB."""
    need(len(spl) % 4 == 0, 'SPL size %d is not a multiple of 4' % len(spl))
    need(0 < len(spl) <= SPL_MAX, 'SPL of %d bytes, at most %d fit before the firmware member'
         % (len(spl), SPL_MAX))
    need(len(fw) % 4 == 0, 'firmware size %d is not a multiple of 4' % len(fw))
    need(0 < len(fw) <= SPL_FW_MAX, 'firmware of %d bytes, at most %d fit' % (len(fw), SPL_FW_MAX))
    # the ROM's layout: a 2048-bit key, then 128 reserved bytes before the signature
    h = header(spl, keyfile, capability, 48, 308, 444)
    struct.pack_into('<IIII', h, 28, 0x01313504, SPL_COPY + HDR_SIZE, SPL_FW, SPL_COPY + SPL_FW)
    struct.pack_into('<I', h, 16, len(fw))
    struct.pack_into('<I', h, 24, word_sum(fw, 0, len(fw) // 4))
    struct.pack_into('<I', h, 856, 0x03000400)
    one = seal(h) + spl
    out = bytearray(2 * SPL_COPY)
    for base in (0, SPL_COPY):
        out[base:base + len(one)] = one
        out[base + SPL_FW:base + SPL_FW + len(fw)] = fw
    return bytes(out)

# ---------------------------------------------------------------- download agents (AXDL)
FDL1_SIZE = 0x16800      # the size the SDK packs FDL1 to
FDL1_CAP, FDL2_CAP = 0x47AFE, 0x54FAFE

def pad4(b):
    return b + bytes(-len(b) % 4)

def sign_fdl1(fdl, keyfile, fw, capability=FDL1_CAP):
    """FDL1 runs from on-chip memory like the first stage, so its header is the ROM's one.
    The SDK fills the flash fields as for a first stage of this size and names the
    security engine firmware by its size alone: the host sends that file by itself."""
    fdl = pad4(fdl)
    need(0 < len(fdl) <= FDL1_SIZE - HDR_SIZE,
         'FDL1 of %d bytes, at most %d fit' % (len(fdl), FDL1_SIZE - HDR_SIZE))
    need(0 < len(fw) <= 80 * 1024, 'firmware of %d bytes, at most %d fit' % (len(fw), 80 * 1024))
    h = header(fdl, keyfile, capability, 48, 308, 444)
    backup = (2 * HDR_SIZE + len(fdl) + SPL_COPY - 1) & -SPL_COPY
    fw_at = (backup + len(fdl) + SPL_COPY - 1) & -SPL_COPY
    struct.pack_into('<IIII', h, 28, 0x06010504, backup, fw_at, fw_at + SPL_COPY)
    struct.pack_into('<I', h, 16, len(fw))
    struct.pack_into('<I', h, 856, 0x03000400)
    return (seal(h) + fdl).ljust(FDL1_SIZE, b'\0')

def sign_fdl2(uboot, keyfile):
    """FDL2 is the header of the first stage's images before a raw binary: FDL1 receives it
    at the header's address and enters the binary behind the header."""
    need(len(uboot) > 0, 'empty FDL2')
    return sign(pad4(uboot), keyfile, FDL2_CAP)

def split_fdl(data, kind):
    """Returns the payload of a signed download agent after checking what FDL1 and the ROM
    read without secure boot: magic, capability, size and both sums."""
    need(kind in ('fdl1', 'fdl2'), 'unknown download agent %s' % kind)
    need(len(data) >= HDR_SIZE and struct.unpack_from('<I', data, 4)[0] == HDR_MAGIC,
         'no Axera header')
    h = data[:HDR_SIZE]
    cap, size = struct.unpack_from('<II', h, 8)
    need(cap == (FDL1_CAP if kind == 'fdl1' else FDL2_CAP), 'capability %#x' % cap)
    need(0 < size <= len(data) - HDR_SIZE and size % 4 == 0, 'payload size %d' % size)
    need(len(data) == (FDL1_SIZE if kind == 'fdl1' else HDR_SIZE + size),
         'file of %d bytes' % len(data))
    need(struct.unpack_from('<I', h, 0)[0] == word_sum(h, 2, (HDR_SIZE - 8) // 4), 'header sum')
    payload = data[HDR_SIZE:HDR_SIZE + size]
    need(struct.unpack_from('<I', h, 20)[0] == word_sum(payload, 0, size // 4), 'payload sum')
    need(struct.unpack_from('<I', h, 44)[0] == 0x02000800, 'not an RSA-2048 key')
    return payload

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('cmd', choices=['pack', 'sign', 'check', 'hdrcheck', 'spl', 'ddrinit',
                                    'fdl1', 'fdl2'])
    ap.add_argument('inp'); ap.add_argument('out', nargs='?')
    ap.add_argument('--mode', default='lz', choices=['lz', 'lit'])
    ap.add_argument('--key'); ap.add_argument('--expect'); ap.add_argument('--fw')
    a = ap.parse_args()
    data = open(a.inp, 'rb').read() if a.cmd != 'ddrinit' else b''
    try:
        if a.cmd == 'pack':
            need(a.out, 'pack needs an output file')
            p = pack(data, a.mode)
            decode(p)  # the packer's own output must pass the checks below
            open(a.out, 'wb').write(p)
            print('packed %d -> %d bytes, sha256 %s' % (len(data), len(p), hashlib.sha256(p).hexdigest()))
        elif a.cmd == 'sign':
            need(a.out and a.key, 'sign needs an output file and --key')
            need(split_image(data)[0] is None, 'sign takes a bare GZIPD payload')
            decode(data)
            img = sign(data, a.key)
            open(a.out, 'wb').write(img)
            print('signed %d bytes, sha256 %s' % (len(img), hashlib.sha256(img).hexdigest()))
        elif a.cmd in ('spl', 'ddrinit'):
            out, key = (a.out, a.key) if a.cmd == 'spl' else (a.inp, a.key)
            need(out and key, '%s needs an output file and --key' % a.cmd)
            need(a.cmd == 'ddrinit' or a.fw, 'spl needs --fw')
            img = (sign_spl(data, key, open(a.fw, 'rb').read()) if a.cmd == 'spl'
                   else sign(b'', key))
            open(out, 'wb').write(img)
            print('signed %d bytes, sha256 %s' % (len(img), hashlib.sha256(img).hexdigest()))
        elif a.cmd in ('fdl1', 'fdl2'):
            need(a.out and a.key, '%s needs an output file and --key' % a.cmd)
            need(a.cmd == 'fdl2' or a.fw, 'fdl1 needs --fw')
            img = (sign_fdl1(data, a.key, open(a.fw, 'rb').read()) if a.cmd == 'fdl1'
                   else sign_fdl2(data, a.key))
            split_fdl(img, a.cmd)
            open(a.out, 'wb').write(img)
            print('signed %d bytes, sha256 %s' % (len(img), hashlib.sha256(img).hexdigest()))
        elif a.cmd == 'hdrcheck':
            h, _ = split_image(data)
            need(h is not None, 'no Axera header')
            print('Axera header OK: magic, size, header and payload sums, key parameters')
        elif a.cmd == 'check':
            _, payload = split_image(data)
            out = decode(payload)
            print('decoded %d bytes, sha256 %s' % (len(out), hashlib.sha256(out).hexdigest()))
            if a.expect:
                exp = open(a.expect, 'rb').read()
                # pack pads its input with zeros to a multiple of 8 bytes
                if len(exp) < len(out) and len(out) - len(exp) < 8 and len(out) % 8 == 0:
                    exp += bytes(len(out) - len(exp))
                need(out == exp, 'MISMATCH with %s' % a.expect)
                print('MATCH')
    except FormatError as e:
        print('%s: %s' % (a.inp, e), file=sys.stderr)
        sys.exit(1)
    except subprocess.CalledProcessError as e:
        print('openssl failed: %s' % (e.stderr.strip() if isinstance(e.stderr, str) else e.stderr),
              file=sys.stderr)
        sys.exit(1)

if __name__ == '__main__':
    main()
