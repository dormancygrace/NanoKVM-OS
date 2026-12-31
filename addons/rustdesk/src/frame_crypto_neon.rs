// SPDX-License-Identifier: AGPL-3.0-only
//! The frame cipher's kernels for 64-bit Arm, in NEON: what the C906's
//! generated assembly does there. Every AArch64 CPU has NEON. The bytes are
//! those of the plain Rust in frame_crypto.rs, which does what is left over.
//!
//! The NanoKVM Pro's Cortex-A53 runs instructions in order, one 128-bit NEON
//! and one integer instruction at a time: the fifth Salsa20 block goes
//! through the integer registers between the instructions of the four in NEON.
use core::arch::aarch64::*;

pub const SALSA_GROUP: usize = 320;
pub const POLY_GROUP: usize = 64;
// r^2..r^4 are computed first: below this many groups the scalar code is
// as fast.
pub const POLY_MIN_GROUPS: usize = 4;

const M26: u64 = (1 << 26) - 1;

#[inline(always)]
fn rotated<const L: i32, const R: i32>(x: uint32x4_t) -> uint32x4_t {
    // SAFETY: NEON is part of AArch64.
    unsafe { vsriq_n_u32::<R>(vshlq_n_u32::<L>(x), x) }
}

/// XORs the whole groups of 320 bytes in `data` with the key stream from block
/// `counter`.
pub fn salsa20_xor(state: &[u32; 16], data: &mut [u8], mut counter: u32) {
    for group in data.as_chunks_mut::<SALSA_GROUP>().0 {
        // SAFETY: NEON is part of AArch64; the loads and stores are inside
        // `lanes` and the 256 bytes of `four`.
        unsafe {
            let (four, fifth) = group.split_at_mut(256);
            let lanes = [counter, counter + 1, counter + 2, counter + 3];
            let mut input: [uint32x4_t; 16] = core::array::from_fn(|i| vdupq_n_u32(state[i]));
            input[8] = vld1q_u32(lanes.as_ptr());
            let mut own = *state;
            own[8] = counter + 4;
            let mut v = input;
            let mut x = own;
            macro_rules! quarter {
                ($a:literal, $b:literal, $c:literal, $d:literal) => {
                    v[$b] = veorq_u32(v[$b], rotated::<7, 25>(vaddq_u32(v[$a], v[$d])));
                    x[$b] ^= x[$a].wrapping_add(x[$d]).rotate_left(7);
                    v[$c] = veorq_u32(v[$c], rotated::<9, 23>(vaddq_u32(v[$b], v[$a])));
                    x[$c] ^= x[$b].wrapping_add(x[$a]).rotate_left(9);
                    v[$d] = veorq_u32(v[$d], rotated::<13, 19>(vaddq_u32(v[$c], v[$b])));
                    x[$d] ^= x[$c].wrapping_add(x[$b]).rotate_left(13);
                    v[$a] = veorq_u32(v[$a], rotated::<18, 14>(vaddq_u32(v[$d], v[$c])));
                    x[$a] ^= x[$d].wrapping_add(x[$c]).rotate_left(18);
                };
            }
            for _ in 0..10 {
                quarter!(0, 4, 8, 12);
                quarter!(5, 9, 13, 1);
                quarter!(10, 14, 2, 6);
                quarter!(15, 3, 7, 11);
                quarter!(0, 1, 2, 3);
                quarter!(5, 6, 7, 4);
                quarter!(10, 11, 8, 9);
                quarter!(15, 12, 13, 14);
            }
            // Four words of each block per row: transposed from one word of
            // each block per register.
            for row in 0..4 {
                let [a, b, c, d]: [uint32x4_t; 4] =
                    core::array::from_fn(|i| vaddq_u32(v[4 * row + i], input[4 * row + i]));
                let (ab, cd) = (vtrnq_u32(a, b), vtrnq_u32(c, d));
                let (ab0, cd0) = (vreinterpretq_u64_u32(ab.0), vreinterpretq_u64_u32(cd.0));
                let (ab1, cd1) = (vreinterpretq_u64_u32(ab.1), vreinterpretq_u64_u32(cd.1));
                let blocks = [
                    vtrn1q_u64(ab0, cd0),
                    vtrn1q_u64(ab1, cd1),
                    vtrn2q_u64(ab0, cd0),
                    vtrn2q_u64(ab1, cd1),
                ];
                for (block, key) in blocks.into_iter().enumerate() {
                    let at = four.as_mut_ptr().add(64 * block + 16 * row);
                    vst1q_u8(at, veorq_u8(vld1q_u8(at), vreinterpretq_u8_u64(key)));
                }
            }
            for (i, word) in fifth.as_chunks_mut::<4>().0.iter_mut().enumerate() {
                *word = (u32::from_le_bytes(*word) ^ x[i].wrapping_add(own[i])).to_le_bytes();
            }
        }
        counter += 5;
    }
}

// a * b mod 2^130 - 5 in 26-bit limbs, for the powers of r.
fn multiplied(a: &[u64; 5], b: &[u64; 5]) -> [u64; 5] {
    let mut d = [0u64; 5];
    for i in 0..5 {
        for j in 0..5 {
            d[(i + j) % 5] += a[i] * b[j] * if i + j < 5 { 1 } else { 5 };
        }
    }
    carried(d)
}

// Limbs below 2^26, but for a small excess in the second.
fn carried(mut d: [u64; 5]) -> [u64; 5] {
    for i in 0..4 {
        d[i + 1] += d[i] >> 26;
        d[i] &= M26;
    }
    d[0] += (d[4] >> 26) * 5;
    d[4] &= M26;
    d[1] += d[0] >> 26;
    d[0] &= M26;
    d
}

/// Hashes `message`, whole groups of 64 bytes, into a sum in 26-bit limbs
/// that starts at zero; `r` is in such limbs too. Four sums, each over every
/// fourth block, advance by r^4 and are joined with r^4, r^3, r^2 and r.
pub fn poly1305_blocks(r: &[u64; 5], message: &[u8]) -> [u64; 5] {
    let r2 = multiplied(r, r);
    let r3 = multiplied(&r2, r);
    let r4 = multiplied(&r2, &r2);
    // SAFETY: NEON is part of AArch64; the loads are inside `lanes` and the
    // 64 bytes of each group.
    unsafe {
        let mut sums = [vdupq_n_u32(0); 5];
        let step: [uint32x4_t; 5] = core::array::from_fn(|i| vdupq_n_u32(r4[i] as u32));
        let step5: [uint32x4_t; 5] = core::array::from_fn(|i| vdupq_n_u32(5 * r4[i] as u32));
        for (n, group) in message.as_chunks::<POLY_GROUP>().0.iter().enumerate() {
            if n > 0 {
                sums = products(&sums, &step, &step5);
            }
            let w = vld4q_u32(group.as_ptr().cast());
            let mask = vdupq_n_u32(M26 as u32);
            let limbs = [
                vandq_u32(w.0, mask),
                vandq_u32(vsliq_n_u32::<6>(vshrq_n_u32::<26>(w.0), w.1), mask),
                vandq_u32(vsliq_n_u32::<12>(vshrq_n_u32::<20>(w.1), w.2), mask),
                vandq_u32(vsliq_n_u32::<18>(vshrq_n_u32::<14>(w.2), w.3), mask),
                vorrq_u32(vshrq_n_u32::<8>(w.3), vdupq_n_u32(1 << 24)),
            ];
            for i in 0..5 {
                sums[i] = vaddq_u32(sums[i], limbs[i]);
            }
        }
        let lanes: [[u32; 4]; 5] =
            core::array::from_fn(|i| [r4[i] as u32, r3[i] as u32, r2[i] as u32, r[i] as u32]);
        let last: [uint32x4_t; 5] = core::array::from_fn(|i| vld1q_u32(lanes[i].as_ptr()));
        let last5: [uint32x4_t; 5] = core::array::from_fn(|i| vmulq_n_u32(last[i], 5));
        let sums = products(&sums, &last, &last5);
        carried(core::array::from_fn(|i| vaddlvq_u32(sums[i])))
    }
}

// Each lane of h times that of r, partly reduced: limbs below 2^26, but for a
// small excess in the second. r5 is 5 r. The limbs of h are below 2^28 and
// those of r below 2^27, so the sums stay below 2^60.
#[inline(always)]
unsafe fn products(
    h: &[uint32x4_t; 5],
    r: &[uint32x4_t; 5],
    r5: &[uint32x4_t; 5],
) -> [uint32x4_t; 5] {
    // SAFETY: NEON is part of AArch64.
    unsafe {
        let mut low = [vdupq_n_u64(0); 5];
        let mut high = low;
        // Written out rather than two loops: with an execution profile LLVM
        // leaves loops of five in place, with the sums in memory.
        macro_rules! product {
            ($i:literal, $($j:literal)*) => {$(
                let by = if $i + $j < 5 { r[$j] } else { r5[$j] };
                let k = ($i + $j) % 5;
                low[k] = vmlal_u32(low[k], vget_low_u32(h[$i]), vget_low_u32(by));
                high[k] = vmlal_high_u32(high[k], h[$i], by);
            )*};
        }
        product!(0, 0 1 2 3 4);
        product!(1, 0 1 2 3 4);
        product!(2, 0 1 2 3 4);
        product!(3, 0 1 2 3 4);
        product!(4, 0 1 2 3 4);
        let mask = vdupq_n_u64(M26);
        for d in [&mut low, &mut high] {
            for i in 0..4 {
                d[i + 1] = vsraq_n_u64::<26>(d[i + 1], d[i]);
                d[i] = vandq_u64(d[i], mask);
            }
            let top = vshrq_n_u64::<26>(d[4]);
            d[4] = vandq_u64(d[4], mask);
            d[0] = vaddq_u64(d[0], vaddq_u64(top, vshlq_n_u64::<2>(top)));
            d[1] = vsraq_n_u64::<26>(d[1], d[0]);
            d[0] = vandq_u64(d[0], mask);
        }
        core::array::from_fn(|i| {
            vuzp1q_u32(
                vreinterpretq_u32_u64(low[i]),
                vreinterpretq_u32_u64(high[i]),
            )
        })
    }
}
