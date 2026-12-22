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
| `kernel/` | Patches for the [pinned Linux kernel](../../platform/sources.lock) (applied after `platform/kernel/`) and the kernel `defconfig` |
| `build-kernel.sh` | Builds `zImage`, the dtb and the modules |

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
  path. No node uses it yet.

The board file turns on the console (UART2, 115200), the microSD slot,
Ethernet, the USB device port, I2C3 (expansion connector) and I2C4, the three
LEDs, the CST816 touch controller, the SARADC and the watchdog. It reserves
64 MiB of CMA for capture and encoder buffers.

```sh
soc/rv1106/build-kernel.sh -o /abs/path/out
```

The script checks that every line of `kernel/defconfig` survives
`olddefconfig`. The other SoCs commit the configuration Clang resolves and
compare it whole; this one will too once the build runs under the
[LLVM builder](../sg2002/llvm/README.md).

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

- [x] Kernel 7.4 builds with Clang for ARMv7 (Thumb-2), without warnings
- [x] Device tree compiles without `W=1` warnings
- [ ] First boot to the serial console
- [ ] microSD, Ethernet, USB gadget, I2C, LEDs, watchdog on hardware
- [ ] Boot chain: the DDR initialisation blob, SPL and U-Boot for the SD card,
      and the layout of the card
- [ ] armv7 build of NanoKVM-Server and the Alpine root file system
- [x] CSI-2 D-PHY driver compiles (no node yet)
- [ ] TC358743 capture: the CSI-2 host node and the RV1106 variant of `rkcif`. Its VICAP has the
      register layout of the RK3588's generation, not the RK3568's
- [ ] VEPU540C driver for H.264, H.265 and JPEG
- [ ] HDMI audio over I2S
- [ ] ST7789V panel and touch on the Lite
- [ ] Power and reset lines of the PicoKVM Ext board
- [ ] eMMC variants (PicoKVM and PicoKVM Base)

Known gaps in what is here:

- The Ethernet PHY has the ID of the RK630. No mainline driver takes it for
  this SoC, so the generic PHY driver runs it without Rockchip's calibration.
- The HDMI receiver's node is disabled: `tc358743` does not probe without a
  CSI-2 endpoint. Luckfox's tree gives the bridge four data lanes and the
  D-PHY two; which is right has to be read from the board.
- Luckfox's code also names the RK628 as a receiver. Only the TC358743 is
  described.
- No OTP, TRNG, crypto engine, thermal sensor, RTC or CPU frequency scaling:
  mainline has no RV1106 driver for them. The CPU runs at the rate the CRU
  node sets.
