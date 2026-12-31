# SG2002 OpenSBI

The platform builds upstream [OpenSBI v1.10](https://github.com/riscv-software-src/opensbi/releases/tag/v1.10), commit `fe80d69f84c27748957a0d1efc7a10239ce6a2f6`, released 2026-12-30. The source/tree pins are in `../sources.lock`. This replaces the vendor 0.9 MONITOR in the generated FIP.

## Build and memory contract

For a bootloader-only build, set up the [LLVM build environment](../llvm/README.md)
through the export of `NK_OUT`. From the repository root, with a fresh output directory, run

```sh
mkdir -p "$NK_DOWNLOADS" "$NK_GIT_DOWNLOADS"
bash soc/sg2002/llvm/skeleton "$NK_OUT"
bash platform/build.sh -o "$NK_OUT/boardbuild" fetch u-boot opensbi sipeed-sdk
bash soc/sg2002/llvm/bootloaders
```

The verified image is `$NK_OUT/boardbuild/images/fip.bin`.

The generic platform uses `-Os` (patch `0003`), full LLVM LTO, no RVV 1.0 code (`CC_SUPPORT_VECTOR=n`), `rv64imac_zicsr_zifencei` and soft-float `lp64`. C906 has a proprietary draft vector ISA: do not advertise standard V/RVV 1.0 in this M-mode DT. Linux retains its own board DT. The DT selects one application hart and a 36 KiB heap. This matches the one-hart base allocation and omits the generic platform's extra TLB FIFO allowance. The default stack is 8 KiB. The SBI extensions are BASE, TIME, DBCN and PMU:

| Extension | Used by |
|---|---|
| TIME | the kernel stops the firmware's timer once at boot; the fallback when the CLINT's S-mode compare register does not answer |
| DBCN | `earlycon=sbi` |
| PMU | `perf` of the debug kernel |

The single-hart kernel needs no RFENCE, IPI or HSM. Linux and U-Boot use the SoC reset drivers, so OpenSBI provides no SRST backend here. The C906 handles misaligned accesses in hardware. The defconfig also disables FWFT, VENDOR, LEGACY, SUSP, CPPC, DBTR, SSE and MPXY. Linux therefore logs only the TIME and DBCN extensions. An SMP kernel would need RFENCE, IPI and HSM again.

With `CONFIG_RISCV_SBI_V01=y` and no SRST, Linux still calls SBI 0.1 shutdown on `poweroff` and `halt`. With LEGACY disabled the call returns unsupported and Linux waits for interrupts. The board stays powered as before. The watchdog driver stops the hardware watchdog on the reboot notifier (its DT node has the reset line that `dw_wdt_stop()` needs).

| Item | Address / size |
|---|---|
| MONITOR entry / firmware RO PMP | `0x80000000` / `0x20000` (128 KiB) |
| Firmware RW PMP including stack/heap | `0x80020000` / `0x10000` (64 KiB) |
| Relocated M-mode DT handed to U-Boot | `0x80100000`, maximum 64 KiB including fixup room |
| U-Boot loader header / entry | `0x801fffe0` / `0x80200000` |
| Small-core reservation | none (stock FSBL region `0x8d000000` / `0x200000` is not reserved) |

The SG2002 exposes only hart 0 to OpenSBI. `CONFIG_HARTMASK_MAX_BITS=64` keeps each mask in one RV64 word. With the upstream default of 256 bits, OpenSBI 1.10 needs 68 KiB for RW data, stack and heap. The smaller tables and the 36 KiB heap leave 4 KiB of the 64 KiB free. In QEMU, with this device tree at QEMU's addresses, OpenSBI uses 14 KiB of the heap and starts with 16 KiB; with 14 KiB it stops at the PLIC.

The ELF manifest enforces the two PMP extents. Default upstream separates RX and RW firmware domains and denies S/U access to both. U-Boot copies these no-map reservations into the Linux DT. Its exact-address/size deduplication keeps the existing 128 KiB board reservation and adds the 64 KiB RW reservation. Do not replace the static Linux node with one overlapping 192/512 KiB node. The SD partition layout can remain unchanged.

The M-mode DT has no static `reserved-memory` children. The FIP carries no BLCP/BLCP_2ND image (both sizes are zero), so the FSBL leaves the small core stopped (`No C906L image.`). Linux starts it later through `nanokvm_c906l`, with dynamically allocated memory for the [Opus encoder](../../../docs/ACCELERATORS.md#small-core). There is no fixed 2 MiB small-core reservation at `0x8d000000`; the Linux board DT reserves only the first 128 KiB there for [crash logs](../../../docs/LOGS.md). `soc/sg2002/scripts/nanokvm-fip.py` rejects a FIP that carries a BLCP_2ND image, because it would run before Linux allocates its memory and could overwrite that region. No OpenSBI or U-Boot code refers to `0x8d000000`.

The FSBL passes `fw_dynamic_info` with U-Boot's entry and S-mode, so use FW_DYNAMIC. Its fixed FDT pointer `0x80011000` points inside a larger modern MONITOR. Patch `0001` adds optional `FW_DYNAMIC_FDT_ADDR`: the embedded DT initializes the generic platform and is relocated to the specified next-argument address. The default behavior of upstream FW_DYNAMIC remains unchanged when the option is absent.

## Vendor adaptation decisions

| Vendor behavior | Decision |
|---|---|
| C906 cache/CSR setup | Retain the FSBL's. Pinned `fsbl/lib/cpu/riscv/bl1_entrypoint.S` and `bl2_entrypoint.S` initialize mxstatus/mhcr/mcor and PLIC delegation before MONITOR. |
| C906 draft vector VS | Patch `0002` restores SG2002 mstatus[24:23] after generic hart initialization, including warm-hart startup. Vendor 0.9 used `0x01800000`; ratified upstream uses `0x600`. Without the SG2002 handoff, the installed Linux 7.2.9 faults at CSR_VLENB in `riscv_v_setup_vsize`. Standard VS and other SoCs are unchanged; firmware remains scalar. |
| Vendor custom PMU SBI extension `0x09000001` | Use upstream SBI PMU with the SG2002 override in `platform/generic/thead/thead-generic.c`. Current mainline Linux uses standard SBI PMU. OpenSBI 1.10 delegates interrupts before the platform registers the T-Head PMU, so patch `0002` delegates the counter overflow interrupt (17) afterwards; without it Linux never receives it and `perf record` cannot sample. |
| SBI 3.0 PMU event discovery | The M-mode DT explicitly maps event 1 to counter 0 (mcycle) and event 2 to counter 2 (minstret). Without this table, EVENT_GET_INFO makes Linux reject cycles/instructions despite registering the PMU. Raw events (`perf stat -e rN`, the C906 mhpmevent codes 0x1-0x2a) may use any programmable counter the hart has (the bitmap allows mhpmcounter3-17; on SG2002 eight raw events count at once, more are multiplexed); the mask is non-zero so the entry does not overlap the two fixed ones. Generic cache events are not mapped. |
| Old CLINT binding / access width | Use mainline `thead,c900-clint`: 32-bit MMIO accesses and time CSR instead of an MMIO mtime. |
| Timer for Linux | The C906 has no Sstc. Linux does not use SBI `set_timer`: kernel patch `0093` writes the CLINT's S-mode compare register (STIMECMP, `0x7400d000`) and the CLINT raises the supervisor timer interrupt itself. This needs CLINTEE (mxstatus bit 17), which the FSBL's `0xc0638000` sets and nothing later clears, and S-mode access to that register: OpenSBI keeps only MSWI (`0x74000000`, 16 KiB) and MTIMECMP (`0x74004000`, 32 KiB) for M-mode. The kernel tries the register at boot and logs `Timer interrupt in S-mode is available via the T-Head CLINT`; if it does not answer it warns and uses SBI `set_timer`, which OpenSBI still provides. The first store of that trial is made with a fixup, because the same kernel also runs under the vendor's OpenSBI 0.9 (the stock installer's recovery kernel, [docs/STOCK-INSTALL.md](../../../docs/STOCK-INSTALL.md)), whose PMP region for the CLINT (`0x7400bff8`, 16 KiB, no S-mode access) covers the register: a refused store leaves that kernel on SBI `set_timer` with `T-Head CLINT: the firmware keeps the S-mode timer compare, using the SBI timer`. |
| PLIC | Use mainline `thead,c900-plic`, 101 sources, M/S contexts. Upstream handles T-Head delegation. |
| Vendor `thead,reset-sample` ebreak reset | Do not carry the sample reset handler; it is not matched by the stock DT. System reset is advertised only if an upstream backend supports it. Linux/U-Boot have the SoC reset driver. |
| T-Head TH1520 TLB erratum | Retain upstream's model-specific selection; do not apply an unrelated workaround to SG2002. |
| Chip configuration, DDR, BLCP and BLCP_2ND | Chip configuration and DDR parameters from the pinned FSBL tree, as the SDK's `fip.mk`; no BLCP or BLCP_2ND image. No OTP/eFuse changes or new signing flow. |
| BL2 | Built from source with `../fsbl/*.patch` (see [../fsbl/README.md](../fsbl/README.md)), including the C906 PLL at 1000 MHz. |

The source audit compares the pinned vendor OpenSBI tree with upstream v0.9 and v1.9; not every vendor/upstream diff is an SG2002 requirement.

## Validation

`soc/sg2002/scripts/nanokvm-fip.py` independently checks both parameter CRCs, component CRCs, 512-byte alignment, file overlaps, load/run addresses, the built BL2 bytes, first-stage parameter/DDR/small-core preservation and absence of a BLCP_2ND image, and the exact OpenSBI and U-Boot bytes, decoding both LZ4 frames with its own decoder. It accepts only the frame layout the build produces (independent 256 KiB blocks, no checksums, header checksum verified) and blocks that follow the LZ4 format's end rules, within the size the FSBL decodes into, so a frame it certifies is one the FSBL's decoder accepts (`../fsbl/README.md`, patch `0006`: it accepts a superset of this layout). The vendor FIP generator includes zero padding in the compressed loader size; the validator accepts only zero trailing padding. The FSBL decodes the OpenSBI frame (`../fsbl/README.md`, "Compression").

`images/opensbi/build-manifest.json` records the source/tree pin, patches/config/DT hashes, compiler, optimization, binary hash, ELF symbols and PMP extents. `images/fip-manifest.json` records component hashes and checks. Neither manifest establishes successful hardware boot.

## Hardware status

This configuration of OpenSBI 1.10 started twice on a NanoKVM PCIe (loaded into
RAM over UART) and twice on a Cube (from the SD card), each time after a
restart from Linux 7.4 of release 6.0.1. Linux reports SBI 3.0 (implementation
0x1000a). The T-Head CLINT timer in S-mode and its rate, the PLIC, both
firmware reservations, memory size, clock, SD card and network speed and
services are as with 1.9 on the same boards, and so is H.265 video at 1080p60
on the Cube. Not covered: a start from power-off, `poweroff`, the PMU (the
release kernel has no `CONFIG_PERF_EVENTS`) and the console output of the FSBL.

OpenSBI 1.9 boots on a NanoKVM PCIe from the SD card: SBI 3.0
(implementation 0x10009), timer and PLIC interrupts, both firmware
reservations in Linux, the SBI PMU cycle and instruction counters, and raw
C906 events (L1 I/D-cache accesses and misses, fetch stalls) in counting
mode. Not covered: PMU overflow sampling, multicore IPI/RFENCE and vector
context switching.

Loading a FIP into RAM through the ROM UART loader, and the SD pad setup it needs, are described in [docs/BOOT.md](../../../docs/BOOT.md#testing-a-fip-without-writing-it).

## Known limitations

- The C906 has no Sscofpmf: perf's `:u`/`:k` modifiers have no effect and
  every count covers both modes (measured: `r2:u` = `r2:k` = `r2`). Overflow
  sampling (`perf record` on a raw event) is untested.
- The draft vector `mstatus.VS` field is restored in the platform
  `final_init` hook. A non-retentive suspend resume goes through
  `sbi_hart_reinit()` and `mstatus_init()` without `final_init`, so VS would
  be cleared again. This path is unreachable today (no idle states in the
  board device trees, SUSP disabled in the defconfig); add the restore to the
  resume path before enabling either.
- The 64 KiB OpenSBI RW reservation reaches Linux only through U-Boot
  copying the firmware `reserved-memory` node; the board `.dtsi` files
  describe only the 128 KiB RX region. Check `/proc/iomem` after updating
  the FIP.

## Upgrade and recovery

The `nanokvm-bootloader` package replaces `/boot/fip.bin`; the new FIP
takes effect at the next boot. How the ROM behaves with a missing or damaged `fip.bin`, how to
replace it and how to recover without a card reader are in
[docs/BOOT.md](../../../docs/BOOT.md).

A FIP whose FSBL or OpenSBI clears CLINTEE, or closes `0x7400d000` to S-mode, puts Linux back on SBI `set_timer` (three M-mode entries for each timer event): check the kernel's timer line after such a change.

When testing a new OpenSBI, capture the full boot from FSBL through OpenSBI
and U-Boot to Linux. Check the OpenSBI version, timer/PLIC initialization, both
domain regions, DT address and S-mode handoff; then kernel boot,
reserved-memory warnings, SBI PMU, storage/network, application/video and a
second cold boot.
