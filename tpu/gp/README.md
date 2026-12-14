# TPU compute experiments (exp-1)

Experiments with the SG2002's other processors: the CV181x TPU used for
general-purpose compute, the small C906L core as its command processor, and a
desktop prototype that the media blocks compose and a browser shows. None of
this is part of NanoKVM OS. The programs take the device over while they run:
they stop the NanoKVM server and unload the small core's audio driver.

| Path | What it is |
|---|---|
| `tpugp.h`, `tpugp.cpp` | `tpugp`: buffers, generated TPU kernels (elementwise, fused chains, lookup tables, bf16 and int8 GEMM), on top of cviruntime and cvikernel |
| `sc/` | the small-core program: it runs TPU command buffers itself, by the driver's register sequence, and computes the parameters of each frame |
| `tpuplasma.cpp` | a "GPU" demo: the small core and the TPU draw a 1080p plasma, VENC encodes it as H.265, a WebCodecs page plays it |
| `desk/` | `sgdesk`, a desktop prototype: windows, apps and a taskbar composed by the small core, the TPU, VPSS overlays (RGN) and VENC, shown in a browser that sends input back |
| `build.sh` | builds the small-core program, `tpuplasma` and `sgdesk` |

## tpugp

A kernel is a TPU command buffer generated once for an operation and a size,
then launched any number of times on other buffers: it addresses its
arguments through the TDMA base registers 2 to 7, so it takes at most six.
Data stream through the TPU's local memory (8 lanes of 32 KiB) in tiles, with
the loads, computation and stores of consecutive tiles overlapped.
`tg_fuse` chains elementwise operations into one kernel, so intermediate
values never go to DDR. The u8 add saturates: it is a 16-bit TIU add whose
high bytes come from a slot zeroed for each tile.

Measured on a NanoKVM Cube (TPU at 700 MHz), kernels launched through the
`cv181x_tpu` driver:

| Operation | Result |
|---|---|
| launch overhead (driver, with cache upkeep) | about 170 µs |
| bf16 GEMM 1024³ | 85 GFLOPS: about 64 bf16 MACs per cycle, the TIU's ceiling |
| int8 GEMM to int32, 2048³ (convolution engine) | 280 GOPS |
| int8 GEMM to int8 (shift, rounding and saturation on the TPU), 2048³ | 312 GOPS |
| relu(a·x + b), 512 Ki bf16, 3 kernels or 1 fused | 4.6 ms or 1.8 ms |

## The small core as the TPU's command processor

`sc/` is a position-independent machine-mode program for the C906L (no
vector unit; data cache off, so every access goes to DDR and needs no cache
upkeep). The host loads it into a TPU-runtime buffer and starts the core
through the reset and boot-address registers, as the `nanokvm_c906l` driver
does. It replays the driver's job sequence (`platform_run_dmabuf`) and polls
for the end instead of taking the interrupt. A kernel costs about 8 µs from
the small core against about 170 µs through the driver.

The host's part of the protocol (sc/sc_shared.h): write the parameters,
flush, then write `cmd_seq` and flush again; the core puts a fence before
`done_seq`. Points that cost a reboot to learn:

- The driver turns the TPU clocks on only around its own jobs (CLK_EN_0 at
  0x03002000, bits 4 and 5). With them gated, a register access stalls the
  bus and the hardware watchdog resets the board. The host forces them on
  while the small core runs and restores them afterwards.
- The TDMA end interrupt must stay masked (INT_MASK = 0xffffffff). Otherwise
  the idle driver answers it with IRQ_NONE, the kernel disables line 31 and
  later driver jobs time out.
- `_start` turns the FPU on (mstatus.FS): the compiler saves floating-point
  registers in prologues.

## tpuplasma

Fields of the picture are periodic in x, so a frame is a window into them
at a byte offset and the animation changes only base addresses. Per frame the
small core computes the offsets and the palette phase and runs two kernels,
luma `lut(Ty, F1 + F2 + F3)` and chroma `lut(Tuv, G1 + G2 + G3 + M)`, straight
into an NV21 video buffer. VENC encodes it as H.265, and the stream goes out
as one long HTTP response of `[u32 length][24-byte header][access unit]`
that the page reads with `fetch` and decodes with WebCodecs.

Measured: 1920×1080 at a steady 60 fps, 7.5 to 8 Mbit/s. The TPU takes
3.3 + 2.1 ms per frame while VENC runs, VENC 8.9 ms. No TPU interrupts reach
Linux, and the main core is nearly idle. The program checks two frames
against a CPU rendering at start (byte for byte).

## sgdesk: a desktop composed by the hardware

| Part | Done by |
|---|---|
| animated wallpaper | the small core computes each frame and runs two fused TPU kernels: `(lut(T, F1 + F2) & NM) \| D` for luma and chroma |
| windows covered by a higher window | the CPU converts them once to NV21 and a mask (D, NM: a double-buffered layer); the same kernels paste them in every frame |
| windows that nothing covers, the taskbar | RGN overlay planes (ARGB8888, per-pixel alpha) that VPSS blends while it passes the frame to the encoder: moving one is one driver call |
| video | VENC H.265 with full range signalled in the VUI (the BT.601 matrix is not), streamed like tpuplasma |
| apps and window manager | the main core: a terminal (`/bin/sh` on a pty, a VT100 subset), a system monitor, About, Settings, a Start menu |

RGN on this chip allows at most 8 uncompressed overlays on a VPSS channel.
The overlays must not overlap, hidden ones included, have no z-order and must
lie fully inside the picture. So a window that overlaps nothing above it is a
plane, and one that is covered is flattened into the TPU layer. A change
between the two goes in three steps:

1. flatten every window that does not stay a plane;
2. detach, move and attach the planes;
3. flatten the final set.

The badge in a window's title bar shows which it is. The cursor is drawn by
the browser.

Measured on a Cube: 30 fps steady with no VPSS or VENC errors. Per frame:
the TPU (wallpaper and flattened windows) 7.4 to 8.3 ms, VPSS with the
overlays 6.4 to 6.7 ms, VENC 8.9 ms. The main core uses about 8 % CPU and 27
MB of memory. Switching a window between plane and flattened takes 0.2 to 0.6
s: it waits for two rendered frames.

Points to keep:

- A process that exits with regions attached panics the kernel
  (`rgn_release` frees the canvas through `close_fd` without a file table).
  sgdesk detaches them on every exit path, including fatal signals, and asks
  the OOM killer to spare it (the terminal's shell gets the default back).
  Never kill it with SIGKILL.
- VENC holds a global mutex from SendFrame until the stream is collected. A
  stop signal taken between the two would leave it held, and DestroyChn would
  then sleep forever, so stop signals go to a thread of their own. A frame
  sent but not collected is drained before the channel is destroyed.
- All RGN calls come from one thread. Moving or updating one region
  republishes all of them, and a change appears with the next frame sent to
  VPSS.

## Build and run

```
platform/build.sh -o OUTPUT fetch toolchain kernel modules native tpu
tpu/gp/build.sh -o OUTPUT
```

The results are in `OUTPUT/tpu-gp`: `tpuplasma`, `sgdesk` and
`sgdesk-run.sh`. Both programs link everything statically except the C
library (musl `libc.so` on the device). The build needs `python3-pil` and
the DejaVu fonts (`/usr/share/fonts/truetype/dejavu`) on the host: the
desktop's glyphs are drawn at build time.

On the device, as root, from a directory that allows execution (`/run`, not
`/tmp`):

```
./sgdesk-run.sh 1200
```

This stops the NanoKVM server, swaps the small core's audio driver for the
TPU and RGN drivers, and runs `sgdesk` on port 8088 for at most 1200
seconds. When sgdesk ends, or when the script is stopped or fails, it puts
everything back. To stop it earlier: `kill -TERM $(cat desk.pid)`.

WebCodecs needs a secure context. Open the page as `https://` through a
proxy, or as `http://localhost:8088` through a port forward.

`tpuplasma [fps] [kbit/s] [port] [seconds]` needs the same preparation by
hand: stop the server (`rc-service nanokvm-app stop`), `rmmod
nanokvm_c906l`, `modprobe cv181x_tpu`. Afterwards reverse it.
