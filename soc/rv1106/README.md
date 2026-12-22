# RV1106 (Luckfox PicoKVM Lite)

> [!WARNING]
> Nothing here has run on a board yet. The kernel builds and its device tree
> compiles. Booting, Ethernet, USB and every other device are untested.

The Luckfox PicoKVM Lite and PicoKVM Base Lite are built on the Rockchip
RV1106G3 (one Cortex-A7, 256 MiB of DDR3L in the package). They have no eMMC
and boot from the microSD card. A Toshiba TC358743 receives HDMI over MIPI
CSI-2, up to 1920×1080 at 60 Hz. This directory holds the mainline kernel for
the board.

| Path | Contents |
|---|---|
| `kernel/` | Patches for the [pinned Linux kernel](../../platform/sources.lock) (applied after `platform/kernel/`) and the kernel `config` |
| `build-kernel.sh` | Builds `zImage`, `Image`, the dtb, the modules and `boot.img` |
| `tools/mkfit.py` | Packs `boot.img` |

## Kernel

Linux 7.4 already has the RV1106 clock controller, the pin controller and the
SARADC. The patches add what a KVM needs on top:

- `0001` registers the CRU's soft resets and adds their IDs. An ID counts
  reset lines from `PMUSOFTRST_CON00`, as in Rockchip's 5.10 tree.
- `0002` adds the RV1106 to `dwmac-rk`: RMII to the integrated 10/100 PHY.
  The gmac node points at the VO block of the GRF, because the driver holds
  GRF offsets in 16 bits. The PHY's band gap trim from the OTP is not
  applied.
- `0003` adds the RV1106 to the Innosilicon USB 2.0 PHY driver. The Tx
  pre-emphasis strength depends on the chip revision in Rockchip's tree and
  keeps its reset value here.
- `0004` adds `rv1106.dtsi`, the pin groups and
  `rv1106g3-luckfox-picokvm-lite.dts`. The SoC nodes are those of Rockchip's
  5.10 tree that have a mainline driver and binding. The board's pins come
  from Luckfox's `rv1106g-luckfox-pico-kvm.dts`.
- `0005` adds the RV1106 to the Innosilicon CSI-2 D-PHY driver: the RK3568's
  PHY with its control bits in the VI block of the GRF, a GRF bit that hands
  the lanes to the MIPI host and a register that selects MIPI on the lanes'
  path.
- `0006` adds the RV1106 to `rkcif`. Its VICAP has the register layout of the
  RK3588's, with one MIPI interface. The frame sizes and line counts that
  the driver programs are untested on this chip.
- `0007` adds the D-PHY, the CSI-2 host (the RK3568's `dw-mipi-csi2rx`) and
  the VICAP to `rv1106.dtsi`, and connects the board's TC358743 to them.
- `0008` adds `rockchip-vepu540c`, a V4L2 memory-to-memory driver for the
  SoC's video encoder. It encodes baseline 4:2:0 JPEG from UYVY (what the
  TC358743 delivers), YUYV, NV12 or NV16, with
  `V4L2_CID_JPEG_COMPRESSION_QUALITY`. The driver writes the JPEG header and
  the hardware appends the scan. The registers are those of the `vepu540c`
  HAL of Rockchip's MPP, which names the RK3528 and RK3562; that the
  RV1106's block matches it is an assumption until a frame comes out.
- `0009` adds the encoder's node and turns it on for the board.
- `0010` makes the kernel wait for the root device.

The board file turns on the console (UART2, 115200), the microSD slot,
Ethernet, the USB device port, I2C3 (expansion connector) and I2C4, the three
LEDs, the CST816 touch controller, the SARADC and the watchdog. It reserves
64 MiB of CMA for capture and encoder buffers.

```sh
soc/rv1106/build-kernel.sh -o /abs/path/out
```

The compiler is [nanokvm-llvm](../sg2002/llvm/README.md), as for the other
SoCs: put its `clang`, `ld.lld` and `llvm-*` first in `PATH`, then the LLVM
release it is built on. It changes the RISC-V and AArch64 code generators;
the ARM one is the release's. `kernel/config` is the configuration that
compiler resolves, and the script fails if `olddefconfig` changes a line of
it. CI builds the kernel in the `PicoKVM Lite kernel` job.

## Booting

The first boots use the loader that is on a stock card: Rockchip's DDR blob,
SPL and Luckfox's U-Boot stay, and only the kernel is replaced. That U-Boot
reads a FIT with external data from the `boot_a` partition, 2 MiB into the
card (`boot_b` at 34 MiB), and takes the partitions and the root device from
its environment at the start of the card. `boot.img` is such a FIT with the
uncompressed `Image` and the dtb:

```sh
dd if=boot.img of=/dev/sdX bs=1M seek=2 conv=fsync    # boot_a of a stock card
```

Read from Luckfox's U-Boot sources, not tried:

- U-Boot puts the kernel at 0x8000 and the device tree at 12 MiB. The script
  fails if the kernel with its bss reaches the device tree. A `zImage` goes
  to a 4 MiB window below the device tree instead, and this one is larger.
- U-Boot is built with `CONFIG_USING_KERNEL_DTB_V2`: it also configures its
  own drivers from the kernel's device tree. Whether it accepts a mainline
  one is the first thing to see on the serial console.
- The stock root file system (`system_a`) should come up to a shell with
  this kernel; its vendor modules and its applications will not work.

## Sources

| What | Where |
|---|---|
| Luckfox's SDK: Linux 5.10, U-Boot, the board's dts and defconfig | [luckfox-eng29/luckfox-pico](https://github.com/luckfox-eng29/luckfox-pico), branch `kvm-develop` |
| Luckfox's video daemon (Rockit `RK_MPI_VENC`) | [luckfox-eng29/kvm_video](https://github.com/luckfox-eng29/kvm_video) |
| Luckfox's application, a JetKVM fork: GPIO and LED numbers | [LuckfoxTECH/kvm](https://github.com/LuckfoxTECH/kvm) |
| JetKVM's system for the same SoC and receiver | [jetkvm/rv1106-system](https://github.com/jetkvm/rv1106-system) |
| Encoder register layout (VEPU540C) | `mpp_rkvenc2.c` in [rockchip-linux/kernel](https://github.com/rockchip-linux/kernel) and the `vepu540c` HAL in [rockchip-linux/mpp](https://github.com/rockchip-linux/mpp) |

Rockit (`librockit`) and the encoder's kernel modules (`kmpp`, `rockit`) are
published as binaries and assembly only. NanoKVM OS uses neither.

## Status

- [x] Kernel 7.4 builds with nanokvm-llvm for ARMv7 (Thumb-2), without warnings
- [x] Device tree compiles without `W=1` warnings
- [ ] First boot to the serial console
- [ ] microSD, Ethernet, USB gadget, I2C, LEDs, watchdog on hardware
- [x] `boot.img` for the stock U-Boot (not tried)
- [ ] An own boot chain: the DDR initialisation blob, SPL and U-Boot for the
      SD card, and the layout of the card
- [ ] armv7 build of NanoKVM-Server and the Alpine root file system
- [x] Capture path compiles: TC358743, CSI-2 D-PHY, CSI-2 host, `rkcif`
- [ ] A frame from the TC358743 on hardware
- [x] VEPU540C driver compiles: JPEG
- [ ] A JPEG frame from the encoder on hardware
- [ ] VEPU540C: H.264 and H.265
- [ ] HDMI audio over I2S
- [ ] ST7789V panel and touch on the Lite
- [ ] Power and reset lines of the PicoKVM Ext board
- [ ] eMMC variants (PicoKVM and PicoKVM Base)

Known gaps in what is here:

- The Ethernet PHY has the ID of the RK630. No mainline driver takes it for
  this SoC, so the generic PHY driver runs it without Rockchip's calibration.
- The capture path uses four CSI-2 data lanes, which 1920×1080 at 60 Hz
  needs at the bridge's 594 Mbit/s a lane. Luckfox's tree gives the bridge
  four data lanes and the D-PHY two; the count has to be confirmed on the
  board.
- The TC358743's interrupt line is not described (Luckfox's tree calls its
  pull resistor wrong), so the driver polls the bridge.
- Luckfox's code also names the RK628 as a receiver. Only the TC358743 is
  described.
- No OTP, TRNG, crypto engine, thermal sensor, RTC or CPU frequency scaling:
  mainline has no RV1106 driver for them. The CPU runs at the rate the CRU
  node sets.
