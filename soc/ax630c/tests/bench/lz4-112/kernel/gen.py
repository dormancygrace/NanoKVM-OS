import re
u=open('/tmp/lz/v1.11.1/lz4.c').read()
k=open('/tmp/kb/linux/lib/lz4/lz4_decompress.c').read()
def cut(a,b,s=u): i=s.index(a); return s[i:s.index(b,i)]
base=cut('/* LZ4_memcpy_using_offset_base() :','/* LZ4_wildCopy32') if '/* LZ4_wildCopy32' in u else None
i=u.index('/* LZ4_memcpy_using_offset_base() :'); base=u[i:u.index('\n}\n',i)+3]
unsafe=cut('/* variant for decompress_unsafe()','/* Read the variable-length literal or match length.')
rest=cut('/* Read the variable-length literal or match length.','/*===== Instantiate the API decoding functions. =====*/')
# the fast loop is left out
def drop_if(s,cond):
    while True:
        m=re.search(r'^#if '+cond+r'\n',s,re.M)
        if not m: return s
        d=1;p=m.end()
        while d:
            n=re.compile(r'^\s*#\s*(if|endif)\w*.*\n',re.M).search(s,p); d+=1 if n[1]=='if' else -1; p=n.end()
        s=s[:m.start()]+s[p:]
rest=drop_if(rest,'LZ4_FAST_DEC_LOOP')
rest=re.sub(r'    /\* LZ4_FAST_DEC_LOOP:.*?\*/\n','',rest,flags=re.S)
rest=re.sub(r'\n +\* With LZ4_FAST_DEC_LOOP,.*?whole block\. \*/',' */',rest,flags=re.S)
rest=rest.replace('/* Safe loop : decode','/* Decode').replace('/* shared by both loops : the fast loop can hand over a decoded match (safe_match_copy) */\n','')
s=base+'\n'+unsafe+rest
s=re.sub(r'^\s*DEBUGLOG\(.*?\);?[ \t]*\n','',s,flags=re.M)
s=s.replace('LZ4_FORCE_INLINE','static FORCE_INLINE').replace('LZ4_FORCE_NOINLINE','static noinline').replace('static static','static').replace('MEM_INIT(','memset(').replace('LZ4_wildCopy8(','LZ4_wildCopy(').replace('(int)(64 KB)','(int)(64 * KB)')
s=s.replace('silence an msan warning when offset==0','an invalid offset 0 must not show what the output held')
s=re.sub(r'\bMIN\((?=ll|ml)','min_t(size_t, ',s)
s=s.replace('static const Rvl_t rvl_error','static const Rvl_t rvl_error')
open('body.c','w').write(s)
tables='static const unsigned int inc32table[8] = { 0, 1, 2, 1, 0, 4, 4, 4 };\nstatic const int dec64table[8] = { 0, 0, 0, -1, -4, 1, 2, 3 };\n\n'
tail=k[k.index('int LZ4_decompress_safe(const char *source'):]
tail=re.sub(r'endOnInputSize, ','',tail)
# the variants that do not know the input's size
tail=tail.replace('''	return LZ4_decompress_generic(source, dest, 0, originalSize,
				      endOnOutputSize, decode_full_block,
				      withPrefix64k,
				      (BYTE *)dest - 64 * KB, NULL, 0);''','''	return LZ4_decompress_unsafe_generic((const BYTE *)source, (BYTE *)dest,
					     originalSize, 64 * KB, NULL, 0);''')
tail=tail.replace('''	return LZ4_decompress_generic(source, dest,
				      0, originalSize,
				      endOnOutputSize, decode_full_block,
				      usingExtDict, (BYTE *)dest,
				      (const BYTE *)dictStart, dictSize);''','''	return LZ4_decompress_unsafe_generic((const BYTE *)source, (BYTE *)dest,
					     originalSize, 0,
					     (const BYTE *)dictStart, dictSize);''')
tail=tail.replace('''	return LZ4_decompress_generic(source, dest,
				      0, originalSize,
				      endOnOutputSize, decode_full_block,
				      usingExtDict, (BYTE *)dest - prefixSize,
				      (const BYTE *)dictStart, dictSize);''','''	return LZ4_decompress_unsafe_generic((const BYTE *)source, (BYTE *)dest,
					     originalSize, prefixSize,
					     (const BYTE *)dictStart, dictSize);''')
assert 'endOn' not in tail
lic=u[:u.index('*/')+3]
hdr=lic+"""/*
 * The decoder of LZ4 1.11.1 (aa4647f) with LZ4_FAST_DEC_LOOP=0, for lz4_decompress.c: the "safe" loop, whose wide
 * copies stop at the end of the output, is the whole decoder. The fast loop's 32-byte copies gain nothing on a core
 * that runs in order. Kept in upstream's own formatting, to compare with the next release.
 */
#ifndef __LZ4_DECODER_H__
#define __LZ4_DECODER_H__

#ifndef assert
#define assert(condition) ((void)0)
#endif

"""
open('lz4_decoder.h','w').write(hdr+tables+s.rstrip()+"\n\n#endif\n")
head=k[:k.index('#define DEBUGLOG')].replace('#include "lz4defs.h"\n','#include "lz4defs.h"\n#include "lz4_decoder.h"\n')
open('lz4_decompress.c','w').write(head+tail)
