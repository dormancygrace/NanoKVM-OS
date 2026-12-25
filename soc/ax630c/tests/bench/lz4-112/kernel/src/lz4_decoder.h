/*
   LZ4 - Fast LZ compression algorithm
   Copyright (c) Yann Collet. All rights reserved.

   BSD 2-Clause License (http://www.opensource.org/licenses/bsd-license.php)

   Redistribution and use in source and binary forms, with or without
   modification, are permitted provided that the following conditions are
   met:

       * Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
       * Redistributions in binary form must reproduce the above
   copyright notice, this list of conditions and the following disclaimer
   in the documentation and/or other materials provided with the
   distribution.

   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
   "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
   LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
   A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
   OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
   SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
   LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
   DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
   THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
   (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
   OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

   You can contact the author at :
    - LZ4 homepage : http://www.lz4.org
    - LZ4 source repository : https://github.com/lz4/lz4
*/
/*
 * The decoder of LZ4 1.11.1 (aa4647f) with LZ4_FAST_DEC_LOOP=0, for lz4_decompress.c: the "safe" loop, whose wide
 * copies stop at the end of the output, is the whole decoder. The fast loop's 32-byte copies gain nothing on a core
 * that runs in order. Kept in upstream's own formatting, to compare with the next release.
 */
#ifndef __LZ4_DECODER_H__
#define __LZ4_DECODER_H__

#ifndef assert
#define assert(condition) ((void)0)
#endif

static const unsigned int inc32table[8] = { 0, 1, 2, 1, 0, 4, 4, 4 };
static const int dec64table[8] = { 0, 0, 0, -1, -4, 1, 2, 3 };

/* LZ4_memcpy_using_offset_base() :
 * copy a match of length >= MINMATCH (srcPtr + offset == dstPtr, overlap allowed),
 * can overwrite up to 12 bytes beyond dstEnd */
static FORCE_INLINE void
LZ4_memcpy_using_offset_base(BYTE* dstPtr, const BYTE* srcPtr, BYTE* dstEnd, const size_t offset)
{
    assert(srcPtr + offset == dstPtr);
    if (unlikely(offset < 8)) {
        LZ4_write32(dstPtr, 0);   /* an invalid offset 0 must not show what the output held */
        dstPtr[0] = srcPtr[0];
        dstPtr[1] = srcPtr[1];
        dstPtr[2] = srcPtr[2];
        dstPtr[3] = srcPtr[3];
        srcPtr += inc32table[offset];
        LZ4_memcpy(dstPtr+4, srcPtr, 4);
        srcPtr -= dec64table[offset];
    } else {
        LZ4_memcpy(dstPtr, srcPtr, 8);
        srcPtr += 8;
    }
    dstPtr += 8;

    /* srcPtr is now at least 8 bytes behind dstPtr */
    LZ4_memcpy(dstPtr, srcPtr, 8);
    if (dstEnd > dstPtr + 8) { LZ4_wildCopy(dstPtr + 8, srcPtr + 8, dstEnd); }
}

/* variant for decompress_unsafe()
 * does not know end of input
 * presumes input is well formed
 * note : will consume at least one byte */
static size_t read_long_length_no_check(const BYTE** pp)
{
    size_t b, l = 0;
    do { b = **pp; (*pp)++; l += b; } while (b==255);
    return l;
}

/* core decoder variant for LZ4_decompress_fast*()
 * for legacy support only : these entry points are deprecated.
 * - Presumes input is correctly formed (no defense vs malformed inputs)
 * - Does not know input size (presume input buffer is "large enough")
 * - Decompress a full block (only)
 * @return : nb of bytes read from input.
 * Note : this variant is not optimized for speed, just for maintenance.
 *        the goal is to remove support of decompress_fast*() variants by v2.0
**/
static FORCE_INLINE int
LZ4_decompress_unsafe_generic(
                 const BYTE* const istart,
                 BYTE* const ostart,
                 int decompressedSize,

                 size_t prefixSize,
                 const BYTE* const dictStart,  /* only if dict==usingExtDict */
                 const size_t dictSize         /* note: =0 if dictStart==NULL */
                 )
{
    const BYTE* ip = istart;
    BYTE* op = (BYTE*)ostart;
    BYTE* oend;
    const BYTE* const prefixStart = ostart - prefixSize;
    if (dictStart == NULL) assert(dictSize == 0);
    if (decompressedSize < 0) return -1;
    oend = ostart + decompressedSize;

    while (1) {
        /* start new sequence */
        unsigned token = *ip++;

        /* literals */
        {   size_t ll = token >> ML_BITS;
            if (ll==15) {
                /* long literal length */
                ll += read_long_length_no_check(&ip);
            }
            if ((size_t)(oend-op) < ll) return -1; /* output buffer overflow */
            LZ4_memmove(op, ip, ll); /* support in-place decompression */
            op += ll;
            ip += ll;
            if ((size_t)(oend-op) < MFLIMIT) {
                if (op==oend) break;  /* end of block */
                /* incorrect end of block :
                 * last match must start at least MFLIMIT==12 bytes before end of output block */
                return -1;
        }   }

        /* match */
        {   size_t ml = token & 15;
            size_t const offset = LZ4_readLE16(ip);
            ip+=2;

            if (ml==15) {
                /* long literal length */
                ml += read_long_length_no_check(&ip);
            }
            ml += MINMATCH;

            if ((size_t)(oend-op) < ml) return -1; /* output buffer overflow */

            {   const BYTE* match = op - offset;

                /* out of range */
                if (offset > (size_t)(op - prefixStart) + dictSize) {
                    return -1;
                }

                /* check special case : extDict */
                if (offset > (size_t)(op - prefixStart)) {
                    /* extDict scenario */
                    const BYTE* const dictEnd = dictStart + dictSize;
                    const BYTE* extMatch = dictEnd - (offset - (size_t)(op-prefixStart));
                    size_t const extml = (size_t)(dictEnd - extMatch);
                    if (extml > ml) {
                        /* match entirely within extDict */
                        LZ4_memmove(op, extMatch, ml);
                        op += ml;
                        ml = 0;
                    } else {
                        /* match split between extDict & prefix */
                        LZ4_memmove(op, extMatch, extml);
                        op += extml;
                        ml -= extml;
                    }
                    match = prefixStart;
                }

                /* match copy - slow variant, supporting overlap copy */
                {   size_t u;
                    for (u=0; u<ml; u++) {
                        op[u] = match[u];
            }   }   }
            op += ml;
            if ((size_t)(oend-op) < LASTLITERALS) {
                /* incorrect end of block :
                 * last match must stop at least LASTLITERALS==5 bytes before end of output block */
                return -1;
            }
        } /* match */
    } /* main loop */
    return (int)(ip - istart);
}

/* Read the variable-length literal or match length.
 *
 * @ipPtr : pointer to input pointer, will be advanced
 * @ilimit : read is forbidden beyond this position (must be within input buffer)
**/
typedef size_t Rvl_t;
static const Rvl_t rvl_error = (Rvl_t)(-1);
static FORCE_INLINE Rvl_t
read_variable_length(const BYTE** ipPtr, const BYTE* ilimit)
{
    Rvl_t s, length = 0;
    assert(ipPtr != NULL);
    assert(*ipPtr !=  NULL);
    assert(ilimit != NULL);
    if (unlikely((*ipPtr) >= ilimit)) {    /* read limit reached */
        return rvl_error;
    }
    s = **ipPtr;
    (*ipPtr)++;
    length += s;
    if (likely(s != 255)) return length;
    do {
        if (unlikely((*ipPtr) >= ilimit)) {    /* read limit reached */
            return rvl_error;
        }
        s = **ipPtr;
        (*ipPtr)++;
        length += s;
        /* accumulator overflow detection (32-bit mode only) */
        if ((sizeof(length) < 8) && unlikely(length > ((Rvl_t)(-1)/2)) ) {
            return rvl_error;
        }
    } while (s == 255);

    return length;
}

/* LZ4_copyMatchExact() :
 * copy a match of length bytes from match to op (match < op, overlap allowed),
 * writing nothing beyond op+length. Invalid offset 0 (match == op) produces 0 bytes.
 * Not inlined : rarely used, its memcpy() calls would burden the decoder's hot loops.
 * @return : output position after the match */
static noinline BYTE*
LZ4_copyMatchExact(BYTE* op, const BYTE* match, size_t length)
{
    if (unlikely(match == op)) {   /* invalid offset 0 : clear the match segment, see doc/lz4_Block_format.md */
        memset(op, 0, length);
        return op + length;
    }
    /* bytes from match to op repeat with period (op-match) :
     * copy all of them, so the distance doubles at each round.
     * Beyond 2 KB, keep the distance : larger copies of just written data are slower */
    while (length > (size_t)(op - match)) {
        size_t const available = (size_t)(op - match);
        LZ4_memcpy(op, match, available);
        op += available;
        length -= available;
        if (available >= 2048) match += available;
    }
    LZ4_memcpy(op, match, length);
    return op + length;
}

/* LZ4_copyExtDictMatch() :
 * copy a match starting within the external dictionary (match < lowPrefix),
 * possibly stretching into the current block.
 * @return : output position after the match */
static FORCE_INLINE BYTE*
LZ4_copyExtDictMatch(BYTE* op, const BYTE* match, size_t length,
                     const BYTE* lowPrefix, const BYTE* dictEnd)
{
    if (length <= (size_t)(lowPrefix-match)) {
        /* match fits entirely within external dictionary : just copy */
        LZ4_memmove(op, dictEnd - (lowPrefix-match), length);
        return op + length;
    } else {
        /* match stretches into both external dictionary and current block */
        size_t const copySize = (size_t)(lowPrefix - match);
        LZ4_memcpy(op, dictEnd - copySize, copySize);
        return LZ4_copyMatchExact(op + copySize, lowPrefix, length - copySize);
    }
}

/*! LZ4_decompress_generic() :
 *  This generic decompression function covers all use cases.
 *  It shall be instantiated several times, using different sets of directives.
 *  Note that it is important for performance that this function really get inlined,
 *  in order to remove useless branches during compilation optimization.
 */
static FORCE_INLINE int
LZ4_decompress_generic(
                 const char* const src,
                 char* const dst,
                 int srcSize,
                 int outputSize,         /* dstCapacity, or MIN(targetOutputSize, dstCapacity) when partialDecoding */

                 earlyEnd_directive partialDecoding,  /* full, partial */
                 dict_directive dict,                 /* noDict, withPrefix64k, usingExtDict */
                 const BYTE* const lowPrefix,  /* always <= dst, == dst when no prefix */
                 const BYTE* const dictStart,  /* only if dict==usingExtDict */
                 const size_t dictSize         /* note : = 0 if noDict */
                 )
{
    if ((src == NULL) || (outputSize < 0)) { return -1; }

    {   const BYTE* ip = (const BYTE*) src;
        const BYTE* const iend = ip + srcSize;

        BYTE* op = (BYTE*) dst;
        BYTE* const oend = op + outputSize;

        const BYTE* const dictEnd = (dictStart == NULL) ? NULL : dictStart + dictSize;

        /* withPrefix64k : offset <= 65535 can't reach beyond the 64 KB prefix */
        const int checkOffset = (dict != withPrefix64k) && (dictSize < (int)(64 * KB));

        /* Set up the "end" pointers for the shortcut. */
        const BYTE* const shortiend = iend - 14 /*maxLL*/ - 2 /*offset*/;
        const BYTE* const shortoend = oend - 14 /*maxLL*/ - 18 /*maxML*/;

        const BYTE* match;
        size_t offset;
        size_t ml;   /* match length */

        /* Special cases */
        assert(lowPrefix <= op);
        if (unlikely(outputSize==0)) {
            /* Empty output buffer */
            if (partialDecoding) return 0;
            if ((srcSize==1) && (*ip==0)) return 0;   /* empty block */
            return (srcSize > 1) ? -2 : -1;   /* -2 : output buffer too small */
        }
        if (unlikely(srcSize<=0)) { return -1; }

        /* Decode remaining sequences, without writing beyond oend nor reading beyond iend. */
        while (1) {
            unsigned token;
            size_t ll;   /* literal length */
            BYTE* cpy;
            assert(ip < iend);
            token = *ip++;
            ll = token >> ML_BITS;

            /* A two-stage shortcut for the most common case:
             * 1) If the literal length is 0..14, and there is enough space,
             * enter the shortcut and copy 16 bytes on behalf of the literals.
             * 2) Further if the match length is 4..18, copy 18 bytes in a similar
             * manner; but we ensure that there's enough space in the output for
             * those 18 bytes earlier, upon entering the shortcut (in other words,
             * there is a combined check for both stages).
             */
            if ( (ll != RUN_MASK)
                /* strictly "less than" on input, to re-enter the loop with at least one byte */
              && likely((ip < shortiend) & (op <= shortoend)) ) {
                /* Copy the literals */
                LZ4_memcpy(op, ip, 16);
                op += ll; ip += ll;

                /* The second stage: prepare for match copying, decode full info.
                 * If it doesn't work out, the info won't be wasted. */
                offset = LZ4_readLE16(ip); ip += 2;
                match = op - offset;
                assert(match <= op); /* check overflow */
                ml = token & ML_MASK;

                /* Do not deal with overlapping matches. */
                if ( (ml != ML_MASK)
                  && (offset >= 8)
                  && (dict==withPrefix64k || match >= lowPrefix) ) {
                    /* Copy the match. */
                    LZ4_memcpy(op + 0, match + 0, 8);
                    LZ4_memcpy(op + 8, match + 8, 8);
                    LZ4_memcpy(op +16, match +16, 2);
                    op += ml + MINMATCH;
                    /* Both stages worked, load the next token. */
                    continue;
                }
                /* The second stage didn't work out, but the info is ready for the match copy below. */
            } else {
                /* decode literal length */
                if (ll == RUN_MASK) {
                    /* literal length >= RUN_MASK means >= RUN_MASK literal bytes follow the extension bytes,
                     * so extension bytes cannot reach the last RUN_MASK bytes of input */
                    size_t const addl = read_variable_length(&ip, iend-RUN_MASK);
                    if (addl == rvl_error) { goto _output_error; }
                    ll += addl;
                    if (unlikely((uptrval)(op)+ll<(uptrval)(op))) { goto _output_error; } /* overflow detection */
                    if (unlikely((uptrval)(ip)+ll<(uptrval)(ip))) { goto _output_error; } /* overflow detection */
                }

                /* copy literals */
                cpy = op+ll;
                LZ4_STATIC_ASSERT(MFLIMIT >= WILDCOPYLENGTH);
                if ((cpy>oend-MFLIMIT) || (ip+ll>iend-(2+1+LASTLITERALS))) {
                    /* close to input or output end : these must be the last literals of the block,
                     * except with partialDecoding, which can also stop within them */
                    if (partialDecoding) {
                        /* stop at input end, or when output is full */
                        ll = min_t(size_t, ll, (size_t)(iend-ip));
                        ll = min_t(size_t, ll, (size_t)(oend-op));
                    } else if ((ip+ll != iend) || (cpy > oend)) {
                        /* last literals must end exactly at input end, within output */
                        if ((ip+ll <= iend) && (cpy > oend-MFLIMIT)) goto _dst_too_small;   /* output full, input left */
                        goto _output_error;
                    }
                    LZ4_memmove(op, ip, ll);  /* supports overlapping memory regions, for in-place decompression scenarios */
                    ip += ll;
                    op += ll;
                    /* end of block, unless partialDecoding can go on : output not full, input left for a match */
                    if (!partialDecoding || (op == oend) || (ip >= (iend-2))) {
                        break;
                    }
                } else {
                    LZ4_wildCopy(op, ip, cpy);   /* can overwrite up to 8 bytes beyond cpy */
                    ip += ll; op = cpy;
                }

                /* get offset */
                offset = LZ4_readLE16(ip); ip+=2;
                match = op - offset;

                /* get matchlength */
                ml = token & ML_MASK;
            }

            /* literals copied, offset decoded, ml == match length token */
            if (ml == ML_MASK) {
                /* after match length extension bytes, at least 1 token + LASTLITERALS literals must remain */
                size_t const addl = read_variable_length(&ip, iend - (1 + LASTLITERALS));
                if (addl == rvl_error) { goto _output_error; }
                ml += addl;
                if (unlikely((uptrval)(op)+ml<(uptrval)op)) goto _output_error;   /* overflow detection */
            }
            ml += MINMATCH;

            /* literals copied, match fully decoded (ml includes MINMATCH), offset not validated yet */
            if ((checkOffset) && (unlikely(match + dictSize < lowPrefix))) goto _offset_error;   /* Error : offset outside buffers */

            /* end of block : the last LASTLITERALS bytes must be literals */
            assert(op <= oend);
            if (unlikely(op+ml > oend-LASTLITERALS)) {
                if (partialDecoding) ml = min_t(size_t, ml, (size_t)(oend-op));   /* partialDecoding : may end anywhere */
                else goto _dst_too_small;
            }

            /* match starting within external dictionary */
            if ((dict==usingExtDict) && (match < lowPrefix)) {
                assert(dictEnd != NULL);
                op = LZ4_copyExtDictMatch(op, match, ml, lowPrefix, dictEnd);
                continue;
            }
            assert(match >= lowPrefix);

            /* close to block end : no wild copy */
            if (unlikely(op+ml > oend-MATCH_SAFEGUARD_DISTANCE)) {
                op = LZ4_copyMatchExact(op, match, ml);
                if (op == oend) { break; }   /* partialDecoding : output buffer full */
                continue;
            }

            /* copy match within block */
            cpy = op + ml;
            LZ4_memcpy_using_offset_base(op, match, cpy, offset);
            op = cpy;   /* wildcopy correction */
        }

        /* end of decoding */
        return (int) (((char*)op)-dst);     /* Nb of output bytes decoded */

        /* errors : see LZ4_decompress_safe() in lz4.h */
    _output_error:
        return -1;
    _dst_too_small:
        return -2;
    _offset_error:
        return -3;
    }
}

#endif
