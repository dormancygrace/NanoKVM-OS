# C906 instruction profile

This profile targets the SG2002 C906 used by NanoKVM OS. It is not a generic
RISC-V or standard RVV 1.0 target. The ISA selections and compiler flags come
from `soc/sg2002/cpu-profile.json` through `scripts/nanokvm_cpu_profile.py`;
Linux C code excludes automatic floating-point/vector instructions.
The original kernel Zacas/Zabha assembler support is retained for runtime-gated
alternatives, not as a claim that C906 implements those extensions.

## Verifying a build

1. Compile from clean target outputs, including libc and compiler runtimes.
2. Compare the installed firmware with the previous build on the same device.
   Static instruction counts do not measure speed or execution frequency.

## Vector byte stores and dot products

On the SG2002, `th.vsb.v` can store the low byte of each active 32-bit
vector element to consecutive bytes in memory while keeping SEW at 32.
GCC 16.2 emitted it for `__riscv_th_vsb_v_i32m4`. Its performance in OCR
depends on the sampled row width. [OCR sampling measurements](../../tpu/README.md#ocr-row-sampling)

The SG2002 raised `SIGILL` at the RVV 0.7.1 encodings of `vdot.vv`,
`vdotu.vv` and `vfdot.vv` on NanoKVM PCIe. With SEW=32 and EDIV=1 the
core accepted the vector configuration and executed the control operations
`vmacc.vv` and `vfmacc.vv`. Requesting EDIV=2 or EDIV=4 instead set
`vtype.vill` and cleared `vl`. XuanTie explicitly excludes the divided
element extension (Zvediv) from XTheadVector. [XuanTie specification](https://github.com/XUANTIE-RV/thead-extension-spec/blob/master/xtheadvector.adoc)

## Comparisons and lane compression

The MangoPi MQ Pro benchmarks for the Allwinner D1 also report missing dot
products and an illegal instruction for an overlapping `vmsgt.vx`. On NanoKVM
PCIe, `th.vmsgt.vx v8,v8,a3` executed at LMUL=1 and raised `SIGILL` at
LMUL=2, 4 and 8. With a separate destination (`v16`), all 16 combinations
of SEW=8/16/32/64 and LMUL=1/2/4/8 produced the expected mask population.
XTheadVector requires disjoint comparison destination and source groups when
LMUL exceeds one. [MangoPi benchmarks](https://camel-cdr.github.io/rvv-bench-results/mangopi_mq_pro/index.html)
and [XTheadVector register constraints](https://github.com/XUANTIE-RV/thead-extension-spec/blob/master/xtheadvector.adoc)

The D1 benchmark leaves the e64 columns empty. On SG2002, the e64 comparisons
above executed. The NanoKVM vector Poly1305 also uses e64,m2 shifts and adds
to propagate carries after widening 32-bit products. Its 640-byte crossover
was measured on the SG2002. [D1 Poly1305 benchmark](https://camel-cdr.github.io/rvv-bench-results/mangopi_mq_pro/poly1305.html)
and [NanoKVM Poly1305 measurements](../../crypto/openssl-c906/README.md#vector-poly1305)

For `th.vcompress.vm`, increasing LMUL costs more per input byte on the SG2002.
An e8 loop selected alternating byte lanes at full VL. It issued 32 identical
instructions per branch, with operands in registers. The table gives median
thread CPU time over 11 runs of 96,000 instructions each. The PCIe CPU reported
1 GHz before and after the run.

| LMUL | Input bytes per instruction | ns per instruction |
|---:|---:|---:|
| 1 | 16 | 4.02 |
| 2 | 32 | 10.02 |
| 4 | 64 | 36.29 |
| 8 | 128 | 137.06 |

These timings describe lane selection in registers. End-to-end codecs also pay
for mask construction, loads, stores and tail handling.

## Compiler limits

GCC 16.2 supports explicit XTheadVector assembly/intrinsics but disables its
ordinary loop auto-vectorization in `riscv_preferred_simd_mode` and
`riscv_autovectorize_vector_modes` when `TARGET_XTHEADVECTOR` is true. An O3
float-add loop remains scalar even with the extension enabled. This must not be
reported as automatic vectorization.

That loop restriction does not exclude vector lowering of compiler built-ins:
`-O2` code can contain compiler-generated XTheadVector string comparison and
buffer-copy sequences.

**RVV and XTheadVector machine encodings overlap:** a `th.v` mnemonic decoded
from a binary does not by itself establish a T-Head implementation.

The closed ISP/3A algorithm objects of the SDK are not used: the HDMI
receiver's YUV bypasses the ISP's image processing.
JavaScript runs in the user's browser and has no C906 compiler ISA flags.
OpenSBI and bootloader firmware are outside this profile.

## Kernel inline assembly

XTheadMemIdx extends the addresses accepted by GCC's `m` memory constraint.
Linux's ordinary `lb/lh/lw/ld` and store templates cannot encode those indexed
addresses. Patch 0018 changes the uaccess operands to RISC-V constraint `A`,
which requires an address in a general-purpose register. The memory operand,
faulting instruction and exception-table semantics are retained.

Sources: [GCC constraints](https://gcc.gnu.org/onlinedocs/gcc/Machine-Constraints.html),
[GCC's XTheadMemIdx inline-assembly issue](https://gcc.gnu.org/pipermail/gcc-patches/2023-December/639406.html),
[T-Head extension specifications](https://github.com/XUANTIE-RV/thead-extension-spec).
