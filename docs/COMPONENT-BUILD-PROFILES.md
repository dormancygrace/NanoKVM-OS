# Component build profiles for SG2002/C906

NanoKVM-owned source builds use a component profile rather than one global
optimization level. The build uses the [pinned LLVM release](../platform/llvm/release)
with upstream Clang and the C906 compiler of nanokvm-llvm where marked.

| Component | Compiler and optimization | Vectorization / LTO |
| --- | --- | --- |
| Linux and matching modules, including UAC | Clang, -O2, thead-c906, lp64, IR execution profile A (soc/sg2002/llvm/README.md) | Compiler vectorization off; ThinLTO |
| Media libraries, MMF/capture, JSON/miniz and kvm_system | Clang, -O2, thead-c906, lp64d | Compiler vectorization off |
| NanoKVM-Server and its helpers (server-cpp), with libdatachannel, libwebsockets, libjpeg-turbo, libspng, liblzma, libzstd and live555 | Clang (nanokvm-llvm), -Os, thead-c906, lp64d | Compiler vectorization off at compile time, loops vectorized at link time where the level allows it; full LTO across the server and these static libraries, optimized with the recorded execution profile server-cpp/profile/llvm (added by server-cpp/build.sh). The build uses the same profile for its link-time copy of libcurl. The device loads Alpine’s libcurl.so.4. libdatachannel with libjuice, libsrtp and usrsctp, and libjpeg-turbo, at -O3 (webrtc_optimization, jpeg_optimization); the BitTorrent helper nkos-torrent and its libtransmission at -O3 (torrent_optimization). |
| Source-owned network tools | Clang -O2 source profile | Compiler vectorization off |
| BusyBox of the initramfs | Clang -Oz (BusyBox's own Makefile.flags comes after the profile) | Compiler vectorization off |
| tinyalsa and usb-audio-capture | Clang -O2 audio profile | Compiler vectorization off |
| Program of the small core (nanokvm_c906l: Opus encoder) | Clang -O2 smallcore profile (userspace ISA without xtheadvector), float Opus, static PIE | Compiler vectorization off |
| zlib-ng (nanokvm-zlib, libz.so.1, loaded by NanoKVM-Server) | Clang -O2, thead-c906, lp64d, -mno-strict-align, without xtheadvector; soc/sg2002/zlib-ng patches | Compiler vectorization off; RVV and Zbc code off; no runtime CPU dispatch |
| musl (nanokvm-musl, the C library and dynamic linker) | Clang (nanokvm-llvm), userspace ISA without xtheadvector, thead-c906, lp64d, musl's own -O2 profile; Alpine's patches; memcpy, memmove, memset (assembly) and memcmp for the C906 (soc/sg2002/musl) | Compiler vectorization not used; the assembly uses misaligned scalar accesses, not XTheadVector |
| OpenSSL 3.5.10 LTS (nanokvm-openssl3) | Clang (nanokvm-llvm) -Os, thead-c906, lp64d, with xtheadvector | Compiler vectorization and LTO off; scalar inline memory operations; upstream crypto code with soc/sg2002/crypto/openssl-c906 patches |
| TPU runtime (cviruntime, cvikernel; static in nanokvm-ocr and nanokvm-screen) | Clang -O3 tpu profile, thead-c906, lp64d, with xtheadvector | Compiler vectorization off, except in cviruntime, whose own flags turn it on; LTO across the runtime and each program; the C++ library linked statically |
| RustDesk | Rust opt-level=2, scalar XTHead | fat LTO; codegen-units=1; optimized with the recorded execution profile addons/rustdesk/pgo (added by scripts/build-rustdesk-addon.py) |
| U-Boot/FIP and official Alpine packages (except zlib and OpenSSL) | Their own build policies | Not covered by these profiles |

Both C loop vectorization and SLP are explicitly disabled at compile time. With LTO, loops are still vectorized
at link time (at -Os only those that need no scalar remainder): Clang hands `-fno-slp-vectorize` to LLD but not
`-fno-vectorize`. The server's link leaves it so ("Why these profiles", nkos-torrent); the TPU programs link with `-Wl,-mllvm,-vectorize-loops=false`.
The userspace ISA still includes xtheadvector: existing vendor/intrinsic/assembly implementations
remain usable. Kernel ISA stays separate from userspace FP/vector ISA.

soc/sg2002/cpu-profile.json supplies the defaults, written in GCC's spelling; scripts/nanokvm_cpu_profile.py
prints them and the LLVM build translates them (`llvm_flags` in soc/sg2002/llvm/base, soc/sg2002/llvm/nanokvm_llvm.py).
The helper accepts userspace, kernel, audio, bootloader, openssl, smallcore, tpu and server; the `llvm_*` keys
override a component's level or LTO in the LLVM build. Kernel PI/EFI/LZ4 and external JPEG Makefiles inherit
the requested optimizer rather than appending -O2. CVI SYS/GDC and json-c
likewise inherit the userspace optimizer.

Every profile, musl and the LLVM runtimes use `-mno-strict-align`: the C906 performs misaligned scalar loads and
stores in hardware. OpenSBI and the first-stage bootloader keep their own `-mstrict-align`.

The C906 vector-context patch saves the outgoing vector state before restoring
the incoming FCSR. This preserves the hardware-observed VXRM/VXSAT aliasing
across task switches; handwritten RVV still requires correct kernel context
handling.

## RustDesk build

There is one build: the release profile is the C906 build. Use the
existing packaging builder with its required --linker, --apk, --output and
corresponding-source selection.

For a direct cross build from addons/rustdesk:

```sh
cargo build --locked --offline --release --target riscv64gc-unknown-linux-musl
```

The matching musl linker must be supplied through Cargo's target linker
setting. The packaging builder does this through --linker. The release profile
selects opt-level 2, full LTO and one codegen unit; addons/rustdesk/.cargo/config.toml
carries the scalar T-Head target features and static CRT for this target and
for the native Alpine target riscv64-alpine-linux-musl. Keep the explicit
--target, which confines the flags to target code. This Rust backend does not
emit legacy RVV 0.7.1.

## Why these profiles

- Kernel: Clang -O2 with ThinLTO and the IR execution profile came out both smaller and faster than -O3
  (soc/sg2002/llvm/README.md).
- Opus: scalar float -O2 uses the least CPU. It runs on the small core,
  which has no vector unit.
- RustDesk: the speed comes mostly from the T-Head target features, not
  from LTO. Opt-level 2 and 3 take the same CPU, with and without the
  execution profile; the profile takes 10 to 14 % less CPU per session
  (addons/rustdesk/pgo/README.md).
- Server in the LLVM release build (soc/sg2002/llvm/server, 2026-12-18): -Os
  with full LTO across the server and its static libraries
  (`llvm_server_optimization`, `llvm_server_lto`) and Clang's execution profile
  (server-cpp/profile/llvm); the libraries keep their own levels. Screening on main
  `258e2aeb`, nanokvm-llvm `c787703b`, `pgo.py measure` with a moving picture,
  two rotated rounds, five builds. The rounds of one build differed by 10-30 %
  in CPU, more than any build from another, so CPU did not decide. Memory did:
  -Os with full LTO held the least in every scenario.

  | build | `.text`, MB | RSS mean, MB (Direct H.265 / WebRTC H.264 / MJPEG) | CPU vs -O2 (same order) |
  |---|---|---|---|
  | -O2, no LTO (before) | 9.00 | 20.1 / 23.6 / 21.2 | 22.2 / 91.1 / 28.9 ticks |
  | -O2, ThinLTO | 8.58 | 19.7 / 23.1 / 20.2 | +3.6 / +0.4 / +4.5 % |
  | -O2, full LTO | 8.34 | 19.3 / 22.8 / 19.8 | +1.4 / -3.4 / +1.7 % |
  | -O3, full LTO | 8.50 | 19.7 / 22.3 / 20.3 | -0.2 / -5.5 / -3.8 % |
  | -Os, full LTO | 6.82 | 18.1 / 21.8 / 18.9 | +3.3 / -4.7 / -7.4 % |

  CPU per 100 frames (Direct, WebRTC) and per second (MJPEG).

  Then with Clang's profile, recorded at -Os with full LTO (nine video, RTSP and
  MCP scenarios; the input, media, audio, agent, OCR, web and torrent scenarios
  not recorded), two rotated rounds against the same build without it and the
  previous -O2:

  | build | `.text`, MB | RSS mean, MB (same order) | CPU vs -O2, no LTO |
  |---|---|---|---|
  | -O2, no LTO (before) | 9.00 | 21.7 / 24.2 / 22.2 | 23.9 / 101.1 / 23.7 ticks |
  | -Os, full LTO | 6.82 | 18.6 / 21.7 / 19.7 | -1.0 / -10.0 / +1.0 % |
  | -Os, full LTO, profile | 6.70 | 19.1 / 21.3 / 18.8 | -5.0 / -11.8 / -12.4 % |

  The profile took CPU in every scenario and kept the memory of -Os. With GCC
  and a profile, -Os had saved no memory (below); with Clang it holds 2.4 to
  3.4 MB less than the earlier -O2.
  The profile recorded again in CI (2026-12-31, NanoKVM PCIe, firmware 6.0.1, a
  1080p60 picture, builds in changing order): the same source with the previous
  profile, which had no counts for 766 of today's functions, and with the new one
  (49), which also has the web and torrent scenarios. CPU ticks of NanoKVM-Server
  (nkos-torrent for the torrent), medians and ranges, and the mean RSS:

  | | rounds | previous | new | RSS, MB |
  |---|---|---|---|---|
  | Direct H.265, 8 Mbit/s, per 100 frames | 4 | 10.86 (10.49-10.94) | 10.53 (10.45-10.61) | 17.4, 17.0 |
  | Direct H.264, 9 Mbit/s, per 100 frames | 4 | 10.11 (10.03-10.36) | 9.95 (9.78-10.24) | 17.5, 17.0 |
  | RTSP, per 100 frames | 6, 5 | 10.7 (10.1-11.3) | 11.4 (10.3-11.7) | 17.7, 17.2 |
  | MJPEG, per 100 frames | 4 | 75.9 (74.6-78.8) | 78.9 (73.1-79.4) | 18.2, 17.7 |
  | tiles, per 100 updates | 4 | 91.7 (88.4-94.6) | 92.7 (90.3-95.6) | 17.1, 16.8 |
  | MCP, 18 calls | 3 | 40 (38-43) | 39 (34-43) | 17.4, 17.0 |
  | web, 130 requests | 3 | 52 (48-54) | 53 (44-55) | 17.4, 16.8 |
  | nkos-torrent, 24 MB | 6 | 245 (235-256) | 239 (233-245) | 10.2, 10.0 |

  The memory is less in every row; the CPU ranges overlap in every row. RTSP took more
  with the new profile in all five pairs (0.4 to 14 %, 4 % on average), over a Wi-Fi
  link that was not steady (Direct, MJPEG and tiles had their viewer on the device). NanoKVM-Server
  takes 13.38 MB on disk instead of 13.14, nkos-torrent 2.75 instead of 2.86.
  WebRTC and the scenarios with a computer on the USB port were not measured.
- Server: -O2 with its recorded execution profile. On `7ba9c467`, separate
  -O2 and -O3 profiles recorded under the same load produced servers of
  7,628,792 and 8,128,552 bytes, respectively. The -O2 median CPU cost was
  0.9 % lower for WebRTC H.264 and 3 % lower for Direct H.265, within the
  spread between runs. On `d8c6a472`, switching from the shipped -O3 profile
  to -O2 with the new profile reduced the server from 8,595,512 to 8,456,296
  bytes (139,216 bytes smaller).
- Server, by part (2026-12-03, `pgo/README.md` "The optimization level"): each
  level with a profile recorded at that level, three rotated rounds, a moving
  picture. With a profile, -Os saved no memory: the code resident in memory
  (RssFile) was within 0.3 MB at every level (12.2-12.7 MB for the server,
  7.6 MB for nkos-torrent), the heap did not follow the level, and -Os took
  5-8 % more CPU. The server's own code: -O2 and -O3 equal within the spread
  (Direct H.265 16.9 against 17.8 ticks per 100 frames, WebRTC H.264 86.3
  against 83.9). The WebRTC and JPEG libraries go to -O3, where those streams
  were cheaper. nkos-torrent: 9.75 (-Os), 9.09 (-O2), 9.00 (-O3) ticks per MB
  downloaded, the same memory: -O3. live555 (RTSP) took 9.21, 9.11 and 9.16
  ticks per second of RTSP at -Os, -O2 and -O3, five rounds, with the same
  memory: it stays at the server's -O2.
- The result (2026-12-03, `pgo.py measure`, three rotated rounds, a moving
  picture, the NanoKVM attached to a virtual machine for input): this
  configuration with its profile against main (dfe3c0ee, its own profile) and
  against the same configuration without a profile. Per unit of work, CPU ticks
  of NanoKVM-Server (nkos-torrent for the torrent):

  | | this | main | no profile |
  |---|---|---|---|
  | Direct H.265, per 100 frames | 16.54 | 16.62 | 17.19 |
  | WebRTC H.264, per 100 frames | 75.56 | 76.54 | 77.25 |
  | MJPEG, per second | 19.28 | 20.15 | 22.68 |
  | RTSP, per second | 8.81 | 8.56 | 8.73 |
  | input during Direct, per second | 16.03 | 16.42 | 16.74 |
  | nkos-torrent, per MB | 10.02 | 10.83 | 10.51 |
  | server RSS mean, MB | 20.8-23.5 | 21.4-24.0 | 23.1-26.2 |
  | server code resident (RssFile), MB | 12.6-13.1 | 13.7-14.3 | 15.6-16.4 |
  | NanoKVM-Server / nkos-torrent on disk, MB | 7.83 / 2.33 | 8.67 / 2.27 | 9.98 / 2.81 |

  RTSP is equal within the rounds' spread (8.50-8.84, 8.36-8.90, 8.67-8.85).
- nkos-torrent with Clang (2026-12-29, Cube, 24 MB from a seeder on the device, 12 runs of each build in rotated
  pairs): with the loops vectorized at link time a download took 1.76 s of CPU, with
  `-Wl,-mllvm,-vectorize-loops=false` 1.82 s (+3.4 %, standard error 0.6 %). The server was not measured this way.
- TPU runtime and its programs: -O3. A recognition of a full 1920 x 1080 screen
  of text took about 12 % less CPU than at -O2 (user 0.65 s instead of 0.82 s),
  with the same text; the TPU's own time (about 31 s) is the same.
- Other native components: scalar -O2 is the default. -O3 was measured for
  zlib-ng, the media libraries, kvm_system, fsck.f2fs, usb-audio-capture and
  the small core's Opus program: no gain, larger code; for zlib-ng's adler32
  and the Opus program it was slower.
- Compiler flags do not select hardware AES/SHA or change TLS algorithms.

OpenSSL details: [C906/OpenSSL 3.5 LTS](../soc/sg2002/crypto/openssl-c906/README.md).
