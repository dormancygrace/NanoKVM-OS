# Execution profiles (PGO)

Some of our programs are compiled with a profile of how they run on a NanoKVM: code that ran is laid out and
optimized for speed, code that never ran for size. A profile is only as good as the load it was recorded under,
and it goes stale as the code changes. This directory holds one method for all of them: the same kind of load,
the same weighting, the same record of how a profile was made, and the same check of when to record it again.

| component | compiler | profile | manifest | programs |
|---|---|---|---|---|
| `server` | LLVM (text) | `server-cpp/profile/llvm/server.proftext.xz` | `server-cpp/profile/llvm/manifest.json` | NanoKVM-Server, nkos-torrent (and libtransmission) |
| `rustdesk` | LLVM (text) | `addons/rustdesk/pgo/nanokvm-rustdesk.proftext.xz` | `addons/rustdesk/pgo/manifest.json` | the RustDesk add-on's daemon |
| `zeroclaw` | LLVM (text) | `firmware/alpine/packages/nanokvm-zeroclaw/zeroclaw.proftext.xz` | `.../nanokvm-zeroclaw/manifest.json` | the ZeroClaw add-on |
| `zerotier` | LLVM (text) | `firmware/alpine/packages/nanokvm-zerotier/profile/zerotier.proftext.xz` | `manifest.json` next to it | the ZeroTier add-on's agent (zerotier-one) |

These are the SG2002's, used for it alone. Another chip's lie in `soc/CHIP/profile/COMPONENT`, a profile and its
manifest each: `platform/chip/build-server.sh`, `build-rustdesk.sh` and the add-ons' builders (`profiles` in the chip's
`addon_tools.py`) take them from there and build a component without one as before. The Pro's are recorded under
emulation ([below](#without-a-device)) and measured on a Pro before they are committed ([below](#the-pro)).

`libs` (musl, OpenSSL, zlib-ng) is measured with the same scenarios but has no profile yet (below).

`pgo.py show COMPONENT` lists a component's scenarios, their weights and what each needs.

## The method

1. **Scenarios.** A component's load is a list of scenarios (`components/NAME.py`), each one thing a user does
   with the device: watch a Direct stream in H.265, install a system from a mounted image, download an image by
   BitTorrent, hold a RustDesk session. Each is scripted end to end and checks its own result (frames arrived, the
   host read the image with the right SHA-256, the download verified), so a profile is never recorded from a load
   that silently did not happen: a stream with no frames, a paste the device refused or a read with the wrong
   digest fails the scenario, as does input sent without the input lease, too few reports, or control lost on the
   way; `merge` takes only scenarios that finished (with their `result.json`). A scenario recorded again replaces
   the previous recording only once the new one is complete, in one atomic exchange of the two directories, so an
   interruption leaves one whole recording under the scenario's name. It makes
   the new profile and manifest before it replaces either, so a failed merge leaves the previous pair.
2. **One instrumented build, one run.** The instrumented build is put on a device and each scenario runs on its
   own: the program starts with empty counters, the scenario runs, the program stops and its counters are
   fetched. A run is one build: counters of different builds do not add up (a function that changed between them
   has different counters), so a profile is always recorded whole, never patched scenario by scenario. The run's
   `run.json` names the commit the build was made from and whether the checkout had changes, taken once when the
   run starts and kept for its later parts.
3. **Weights.** Each scenario's counters are brought to the same total and multiplied by its weight, then all
   are added (`profiles.py`). A weight is the share of a device's running time the scenario stands for in normal
   use, not how long it ran during the recording; a scenario runs only as long as its steady state needs.
   Counters are only scaled up (the smallest factor is 1), so a branch that ran once in some scenario keeps a
   count and is not compiled as dead code.
4. **Manifest.** Next to the profile, `manifest.json` records what it is: the commit and the build it was
   recorded with, each scenario's weight, length, counter total and factor, the scenarios not recorded, and how
   many functions ran. `pgo.py merge` writes it with the profile.
5. **Measure before replacing.** `pgo.py measure` runs the same scenarios with the current and the new build, in
   rotated order over several rounds, sampling each program's CPU time and memory (RSS: heap and code) once a second on the
   device, and gives CPU per unit of work and mean and peak memory for each. A new profile goes
   in with that table, the program's size and its memory in the pull request. A profile recorded without a device goes
   in with its comparison instead, when that shows the same load (below).
6. **Know when it is stale.** Each optimized build counts the functions that lost their counts (below) and
   reports it; the release build's pull request comment shows it under *Execution profiles*.

## Weights

The weights in `components/*.py` are a judgement of normal use, written down once and changed in review:

- the server mostly streams: Direct and WebRTC together about half of its time, H.265 more than H.264 for Direct
  and the other way round for WebRTC (browsers decode H.264 more widely);
- input during a stream, virtual media and downloads are what people do with that picture;
- everything a user can reach gets at least about 1 %, so its code is not compiled as never run.

A path that matters but gets a small weight is still optimized for speed where it ran: what the weight decides
is how hot it is next to the rest.

## What a recording needs

- **The device**, reached over SSH as root (`--ssh "ssh root@ADDRESS"`, with whatever options the device needs).
  The recorder bind-mounts the instrumented programs over the installed ones (it stops if something else already
  has a mount there), saves the files the scenarios change and puts them back, restarts the service between
  scenarios and removes everything of its own at the end. One recorder at a time holds the device (`/run/nkos-pgo.lock`).
  The saved files (they can hold MCP and RTSP keys) are kept on this computer, readable by its user only, until
  they are back on the device; if putting them back fails, the recorder says where they are. Each step of putting
  the device back runs even when one before it failed.
- **A browser tab** (server, zeroclaw): the recorder prints one line to run in the console of a NanoKVM tab where
  someone is signed in. The tab then plays the viewer (Direct, WebRTC, MJPEG, input, MCP, the agent) as the web
  interface does and asks the recorder for the next step; nothing in it knows a password. The line carries a token
  of this run, and the recorder answers only that token from the NanoKVM's own origin: other pages in the browser
  get neither steps nor the image. Chrome slows the timers of a
  hidden tab (to once a minute after a few minutes): the input reports (every 16 ms) and heartbeats run on a
  worker's timer, the recorder times the streams itself and hands out steps by long poll, so a hidden tab
  records the same. Load the line of each run into a freshly reloaded tab: a copy loaded earlier stops at its next
  step.
- **A USB host** for the scenarios that need one (`--usb-host`): the drive, keyboard, pointer and sound card only
  do anything when a computer uses them. `ssh:USER@HOST` is a Linux computer the NanoKVM is attached to (a virtual
  machine with the NanoKVM passed through will do; `,key=PATH` names the SSH key, and `sshexe:` instead of `ssh:`
  goes through Windows' ssh.exe, for a virtual machine whose port WSL cannot reach). The drive is looked for among
  the host's USB disks only, so a virtual machine booted from a DVD of the same image is not read instead. Its
  NanoKVM's keyboard and pointer are grabbed while input runs (`evtest --grab`, which the host needs): its kernel
  reads every report, but nothing typed reaches a console or a program; input starts only once every device is
  grabbed. VirtualBox does not pass the USB audio stream, so the `audio` scenario needs a physical
  computer: `--audio-host windows` plays a tone into the NanoKVM from the Windows computer the recorder runs on
  (WSL), without changing its default output. A run can be done in parts (`--only`, the same `--run` directory and
  build), for instance the audio scenario with the NanoKVM attached to the PC and the rest with it attached to a
  virtual machine.
- **Images**: `--image-on-device` (an image on the device's card) and `--image-local` (the same image on this
  computer, served to the tab for the mounted-from-browser scenario), `--https-image` (a URL the device can
  reach) with `--https-sha256` (its SHA-256: each read of an image is checked against the image's own).
- **What the device offers**: `--with agent` (ZeroClaw configured with a provider and its key), `--with ocr`
  (the screen text models installed). Scenarios whose needs are not met are left out and listed in the manifest
  under `not_recorded`.

The source of the picture should move (a video playing on the computer behind the NanoKVM): a still picture
gives the encoder and the streams almost nothing to do.

## Recording

```bash
# 1. The instrumented build of the component, for example the server (its output directory: --build below):
#    the server component with PGO=generate (platform/README.md, "Components"; output boardbuild/server/out).
PGO=generate ... python3 scripts/components.py soc/sg2002/components.toml build --for payloads ~/build/pgo-gen
# 2. The scenarios. One run directory per build.
pgo/pgo.py record server --ssh "ssh root@192.168.1.20" --address 192.168.1.20 \
    --build ~/build/pgo-gen/boardbuild/server/out --run ~/build/pgo-run --usb-host ssh:root@192.168.1.30 \
    --image-on-device /data/alpine.iso --image-local ~/alpine.iso --https-image https://dl-cdn.alpinelinux.org/... \
    --https-sha256 SHA256_OF_THAT_IMAGE
# 3. The profile and the manifest, from the run (Clang's counters: the llvm-profdata of the compiler's LLVM).
LLVM_PROFDATA=$LLVM_ROOT/bin/llvm-profdata pgo/pgo.py merge server --run ~/build/pgo-run
# 4. The optimized build with it, and the comparison with the current one.
pgo/pgo.py measure server --ssh ... --address ... --build ~/build/main/server/out --build ~/build/new/server/out \
    --only direct-h265,webrtc-h264,torrent --rounds 3
```

RustDesk: `scripts/build-rustdesk-addon.py --pgo generate --output DIR` builds the daemon and its load
(`nanokvm-rustdesk-pgo-generate`, `rdload`), DIR is the `--build` directory; no browser, no USB host. ZeroClaw:
`scripts/build-zeroclaw-addon.py --pgo generate` (`zeroclaw-pgo-generate`) and `--with agent`.

## Without a device

A profile holds how often each branch ran, not how long it took. The same program under the same load counts nearly
the same on any processor that runs its instructions, so a profile can be recorded under emulation, and
`.github/workflows/pgo.yml` (*Execution profiles*, started by hand or by a pull request that changes it) does it on GitHub. Each job leaves the artifact
`pgo-COMPONENT-CHIP`. For the SG2002 it is the profile and manifest at their places in the repository, compared with the
committed ones in the job's summary, and so for the Pro where it has one (`soc/ax630c/profile`). It commits nothing.

For the system libraries select `["libs"]`. Each chip runs one statically linked driver directly under the
project's QEMU. It trains the patched musl, OpenSSL and zlib-ng together on two local TLS 1.3 sessions
(AES-GCM and ChaCha20-Poly1305), small input messages, 16 KiB records and compression at levels 1 and 6.
A second run prints numbers, reads them back and compresses and unpacks a 1 MiB text. The two are merged 30:1: the
sessions decide what is hot, the text only keeps that code from being compiled as never run.
The driver checks the bytes in both directions and after decompression. LLVM records the libraries only.
The job requires live counters from each archive and reads the exported text back with llvm-profdata.

After `components.py build --for pgo`, use `CHIP=sg2002 pgo/libs/record DIR` (or `CHIP=ax630c`).
Run the same command with `--check` after DIR to check the digest, architecture and current component keys
of an extracted candidate. The artifact contains one combined `libs.proftext.xz` and its manifest per chip.
Replace `@ZLIB@/` with the absolute zlib-ng source directory and trailing slash before converting to profdata.
Static linking omits dynamic loader paths and the emulation runs software crypto. Check the match against
the shared libraries and compare CPU, memory, size and throughput on hardware before adopting a profile.
Firmware builds do not consume these candidates.

Measured on 2027-01-01 on a PCIe (6.0.1, 1000 MHz) and a Pro (6.0.0, `schedutil`): the shared libraries built with
and without a candidate that this recorder made under QEMU. One program does fixed work through them, eight passes each
in changing order; the change of the median CPU time. `start` is 40 starts of `openssl`. The TLS sessions also ran on
both boards: their profile there and CI's show the same load (`pgo.py compare`).

| | SG2002 | Pro |
|---|---|---|
| TLS 1.3, 16 KiB records: AES-GCM, ChaCha20 | -5.6 %, -3.5 % | -11.4 %, -2.7 % |
| TLS 1.3, 64-byte records | -45 % | -24 % |
| TLS 1.3 handshakes: ECDSA, RSA | -8.5 %, -0.8 % | -16.3 %, -3.3 % |
| zlib at levels 1 and 6, unpacking, `crc32` | +0.4 %, 0, -2.6 %, +0.1 % | -0.1 %, -0.5 %, -0.6 %, -0.6 % |
| printing and reading numbers and lines | -10.0 % | -8.1 % |
| `malloc`, `start` | 0, -5.0 % | -2.5 %, -5.6 % |
| code of musl, libcrypto, libssl and zlib-ng together | +3.8 % | -4.5 % |

The process of the TLS rows takes 0.14-0.19 MB less memory on the SG2002, 0.75-0.9 MB less on the Pro. The ssh client
on the SG2002 differs by less than its ranges. The sessions alone were not enough: without the second run, reading and
printing floating-point numbers took 17-20 % more on the SG2002 and unpacking 10 % more on the Pro. With the two added
up unweighted, more than half of the sessions' hot functions were no longer hot. The server was not measured.

For the other components the device is an Alpine container (`emulated/Dockerfile`) whose programs run under XuanTie's QEMU (`emulated/qemu`),
reached with `docker exec` in place of `ssh`: for the SG2002 a riscv64 one, as a C906 with its vector and other
instructions of its own; for the Pro an aarch64 one, as a Cortex-A53 with CRC32 and without AES and SHA. The
programs are the instrumented ones of a recording on a device, not builds for the computer: another architecture's
functions have another control flow, and its counts would fit few of them. What the container lacks has a stand-in:

| on a NanoKVM | here |
|---|---|
| HDMI capture and encoder | `emulated/capture.c`, a `libkvm.so` that hands the server a ready picture each time it asks, 60 times a second: H.264 and H.265 at 20 Mbit/s with a key picture every 10 s, JPEG and tiles in the chip's sampling (`emulated/clips.py`) |
| the SoC's AES and SHA engine | `emulated/hwcrypto.c`, preloaded: the requests the server and ZeroTier make to `/dev/nanokvm-hwcrypto` (AES-CTR, the batches of GCM records and of SRTP packets), done in software. The others are refused, so OpenSSL works without the engine |
| the agent's model provider | `emulated/openai.py`, the same API over TLS with fixed answers |
| the signed-in browser tab | `emulated/browser.mjs`, headless Chrome; for H.265 over WebRTC, which it does not offer, `emulated/webrtc-h265.py` (GStreamer) |
| ZeroTier's roots on the internet | the peer container is one itself (`--zt-moon`) |

```bash
# On an x86-64 Linux computer with Docker: the LLVM build's compiler, the instrumented programs and the emulator, then the scenarios.
PGO=generate python3 scripts/components.py soc/sg2002/components.toml build --for pgo-server "$NANOKVM_LLVM_SDK"
sudo pgo/emulated/register "$NANOKVM_LLVM_SDK/boardbuild/qemu-riscv64"
pgo/emulated/record server --build "$NANOKVM_LLVM_SDK/boardbuild/server/out" --run ~/build/pgo-run
LLVM_PROFDATA=$LLVM_ROOT/bin/llvm-profdata pgo/pgo.py merge server --run ~/build/pgo-run
git show HEAD:server-cpp/profile/llvm/server.proftext.xz > /tmp/committed.proftext.xz
pgo/pgo.py compare /tmp/committed.proftext.xz server-cpp/profile/llvm/server.proftext.xz

# For the Pro: NANOKVM_LLVM_SDK is its output directory, the profile goes to soc/ax630c/profile.
PGO=generate python3 scripts/components.py soc/ax630c/components.toml build --for pgo-server "$NANOKVM_LLVM_SDK"
sudo pgo/emulated/register "$NANOKVM_LLVM_SDK/server/qemu-aarch64"
pgo/emulated/record server --chip ax630c --build "$NANOKVM_LLVM_SDK/server/server-out" --run ~/build/pgo-run-pro
LLVM_PROFDATA=$LLVM_ROOT/bin/llvm-profdata pgo/pgo.py merge server --run ~/build/pgo-run-pro --to soc/ax630c/profile/server
```

`pgo.py compare REFERENCE OTHER` compares two profiles in the terms the compiler takes from their counts: how much of the
code that is hot in the reference is still the same code there, how much of that is hot there too and how much cold
(compiled for size although it works a lot: the harm of a wrong profile), and how alike the branches are divided. The SG2002's profiles recorded on a device,
against the same scenarios recorded here (the server's and ZeroTier's committed ones come from here since then):

| component | same code | hot there too | cold there | branches alike | without the function(s) below |
|---|---|---|---|---|---|
| `rustdesk` | 100 % | 100 % | 0.00 % | 99.7 % | |
| `zeroclaw` | 93.7 % | 99.5 % | 0.01 % | 96.9 % | |
| `zerotier` | 100 % | 61.7 % | 0.00 % | 67.2 % | 100 %, 100 %, 0.00 %, 98.4 % |
| `server` | 50.6 % | 88.0 % | 10.55 % | 99.1 % | 98.0 %, 98.1 %, 0.07 %, 99.1 % |

- `zerotier`, `--without OneServiceImplEE5closeEPvb`: a fault of ZeroTier, not its load. An agent told to stop while it
  opens a TCP connection to a relay closes a socket that is not there yet over and over, until its own alarm ends it
  after 5 seconds. The device's recordings of `idle` and `small` ended like that.
- `server`, `--without 'system4logs|vectorIcNS_9allocatorIcEEEC2'`: the device ran an older server, which read and
  cleaned its log files at every start. That was half of its counts, and today's server does not do it.
- `web` and `torrent` have not been recorded on a device, so there is nothing to compare them with. They are recorded
  here all the same: with no profile their code would be compiled for size. They make a new set of scenarios, so the
  first server profile with them was measured on a device (`docs/COMPONENT-BUILD-PROFILES.md`, 2026-12-31).

The Pro's recordings have no device's to stand beside. The functions that both chips' builds have with the same control
flow can be compared all the same, the SG2002's recording here as the reference (the worse of the two directions):

| component | share of the hot code | hot there too | cold there | branches alike |
|---|---|---|---|---|
| `rustdesk` | 92.3 %, 59.4 % of the Pro's | 99.4 % | 0.02 % | 98.8 % |
| `zerotier` | 80.8 %, 56.4 % of the Pro's | 99.8 % | 0.00 % | 99.7 % |
| `server` | 78.7 %, 80.7 % of the Pro's | 98.8 % | 0.12 % | 99.0 % |
| `zeroclaw` | 84.8 %, 86.3 % of the Pro's | 77.8 % (of the Pro's 99.1 %) | 22.13 % (of the Pro's 0.16 %) | 99.6 % |

So the load is the same. ZeroClaw decodes screenshots, encrypts TLS and multiplies large numbers with its libraries' NEON
code on the Pro; the scalar code that does it on the SG2002 is in the Pro's build too, but idle. The rest is code of one chip, such as the Pro's GHASH and frame encryption in C++ and Rust in
place of the C906's assembly, which only a profile of its own covers.

**What goes in without a device.** A profile that `compare` finds to be of the same load (at least 90 % the same code,
of that at least 95 % hot there and under 1 % cold, at least 90 % of the branches alike; and what is hot in the new
profile, as far as the reference has it, likewise hot there), if need be `--without` functions whose difference is
explained. It replaces the committed one after a change of the compiler, a library or
the program's own code, when nothing about the load is new.

**What still needs one:**

- how fast a program is and how much memory it takes: `measure`, for a new optimization level, a new set of scenarios
  or weights, and whenever the comparison does not show the same load. Emulated time says nothing about the C906's;
- the kernel's profile (`soc/sg2002/llvm/README.md`): its load is the drivers and interrupts of the SoC;
- the scenarios with a computer on the USB port (`input`, `paste`, `media-card`, `media-https`, `media-browser`,
  `audio`) and `screen-text` (the TPU). They are left out and listed under `not_recorded`, as is the server's `agent`,
  whose program has its own profile (`zeroclaw`), and the code only they run is compiled for size;
- the first profile of a program: there is nothing to compare it with. The same goes for the Pro's. They are recorded in
  the way that gave the device's profile on the SG2002, but whether a program gains from its own, `measure` on a Pro
  has to show before it is committed and used.

## The Pro

Measured on a NanoKVM Pro (firmware 6.0.0, the governor `schedutil`, a 1440p60 picture), each program with and without
its profile, three passes each (Direct and MJPEG four) in changing order; ticks (1/100 s) per unit of work, medians and ranges:

| | without | with the profile | |
|---|---|---|---|
| `rustdesk`, 100 frames: direct, sound and input | 8.77 (8.67-8.93) | 7.94 (7.66-8.21) | -9 % |
| relay, sound and input | 10.95 (10.55-11.21) | 9.92 (9.84-10.18) | -9 % |
| relay, video only | 5.44 (5.38-5.44) | 5.16 (5.05-5.16) | -5 % |
| WebRTC, sound and input | 6.81 (6.59-7.25) | 5.89 (5.48-6.29) | -14 % |
| WebRTC, video only | 2.91 (2.83-3.08) | 2.50 (2.50-2.50) | -14 % |
| `zerotier`, 1000 small packets | 34.1 (33.8-35.9) | 31.5 (29.7-32.8) | -8 % |
| 1 MB in bulk | 12.7 (10.9-13.7) | 11.4 (11.3-13.8) | within the ranges |
| 1 s idle | 0.36 (0.36-0.38) | 0.36 (0.36-0.37) | none |
| `server`, 100 frames over RTSP | 15.0 (14.9-19.6) | 14.7 (14.6-14.7) | -2 % |
| Direct, H.265, 11 Mbit/s | 15.63 (15.49-15.71) | 15.24 (15.21-15.27) | -2.5 % |
| Direct, H.264, 23 Mbit/s | 19.54 (19.43-19.93) | 19.18 (18.99-19.21) | -1.9 % |
| MJPEG | 86 (83-115) | 89 (82-107) | within the ranges |

ZeroClaw was measured with its fixed provider (`emulated/openai.py`) on another computer of the network, five passes each: the CPU
time in ms and the peak memory in MiB of the agent's process, which starts with a chat and ends with it. Without a profile it
is compiled at opt-level 2, with one at "s" (`scripts/build-zeroclaw-addon.py`), so the table shows both together:

| `zeroclaw` | without | with the profile | | memory |
|---|---|---|---|---|
| `vision` | 912 (897-949) | 877 (862-919) | -4 % | 35.0, 18.7 |
| `text` | 427 (419-440) | 408 (379-416) | -5 % | 32.3, 16.4 |
| `resume` | 320 (300-328) | 316 (313-330) | within the ranges | 31.9, 16.1 |
| `cancel` | 430 (422-436) | 398 (343-420) | -7 % | 34.1, 17.6 |

Its program is 41.6 MiB instead of 53.4. The heap is the same (4.5 MiB); what takes less memory are the program's own pages.

RustDesk's daemon takes 0.2-0.3 MB more memory with its profile, ZeroTier's agent about 0.2 MB less, the server about
1 MB less (0.6-1.0 MB of 21) in every scenario, and its file is 1.2 MB smaller. Direct and MJPEG had their viewer on
the board, without TLS; the kernel takes about 60 % of the server's time there, the program itself 7-9 % less. MCP, the web interface and
tiles differ by less than their ranges. WebRTC from the server and `torrent` were not measured.

A profile can also cost: RustDesk's first one made a relayed video session 10 % dearer, because LLVM leaves short loops
in place that it unrolls without one, there the products of the NEON Poly1305. They are written out now
(`addons/rustdesk/src/frame_crypto_neon.rs`). So measure every scenario, not only the sum.

## The optimization level

A profile changes what a level costs: code that never ran is compiled for size whatever the level, so `-O2` or
`-O3` with a profile may come close to `-Os` in size while the code that runs is faster. A component's level is
therefore chosen by measurement, with a profile recorded at each candidate level (a profile serves only its own
level): `pgo.py measure` over the component's own scenarios, three rotated rounds. What decides, in this order:

1. memory: the program's RSS, mean and peak over each scenario, and of it the heap (`RssAnon`) and the code
   and mapped files (`RssFile`; the NanoKVM kernel has no smaps, so no PSS); the device has 256 MB, shared with
   the video buffers;
2. CPU: ticks per unit of work (100 frames, a megabyte downloaded, a second of a session);
3. size on disk only breaks a tie.

The level and the table go in the pull request that sets it; `docs/COMPONENT-BUILD-PROFILES.md` keeps the
reason. A part with its own processes gets its own level (`soc/sg2002/cpu-profile.json`: `server_optimization`,
`torrent_optimization`; the add-ons' opt-level in their `Cargo.toml`).

## When to record again

A profile names functions by a checksum of their control flow. A function whose control flow changed since the
recording has no counts and is compiled as if it never ran; one whose lines only moved keeps its counts; a source
file the recording never ran has no profile at all. The server's build counts all three into
`profile-fit.json` and prints them; the RustDesk and ZeroClaw builds rename the records of
functions whose crate hashes changed with a crate update (`scripts/rust_profile_rename.py`) and fail when more
than a tenth of the profile's functions still have no counts.

Record again when:

- the build reports more functions without counts than a tenth of the functions that ran in the recording;
- a library the component links is updated (`platform/sources.lock`, `Cargo.lock`), the compiler changes, or the
  optimization level changes (a profile serves only the level it was recorded at);
- a feature adds code a user runs often (add its scenario first).

## Adding a component or a scenario

A component module names its kind (`KIND`: `llvm`, or `measure` for one only measured), profile, manifest, the programs to put on the device and where
they write counters, the files its scenarios change (`STATE`), and its scenarios. By default each scenario runs
with the component's service restarted; a component may replace that (`begin`, `before`, `after`, `end`, as
`rustdesk` does). A scenario is a function that does the thing, checks that it happened and returns what it saw;
the steps a browser tab can take are in `browser.js`, the USB host's in `hosts.py`.

## The system libraries (`libs`)

musl, OpenSSL and zlib-ng are built by the LLVM build (`soc/sg2002/llvm`: `bootstrap` and `libc` for musl, `tls`
for OpenSSL, `zlib` for zlib-ng). Their GCC execution profiles went with the GCC build; `libs` is now measured
only, to choose their flags.

**How they are measured.** A `--build` directory holds `ld-musl-riscv64.so.1`, `libcrypto.so.3`, `libssl.so.3`
and `libz.so.1.3.2.zlib-ng` of one build, with `pgo/libs/with-libs` and `pgo/libs/server-with-libs` (as
`NanoKVM-Server`). They never replace the device's libraries: `with-libs` runs a program in a mount namespace of
its own with them bound over the installed ones, the server's wrapper (bound over `/kvmapp/server/NanoKVM-Server`)
runs the server that way, and with it everything the server starts. The scenarios:

- the server's, with its weights, together 80 %: OpenSSL for HTTPS, WebSocket and WebRTC (DTLS, SRTP), musl for
  everything; `torrent` needs `--seeder` (made by the server's instrumented build);
- `openvpn-dco` and `openvpn-userspace`: OpenVPN in TLS mode (RSA-2048, tls-crypt, renegotiation every 20 s) with
  a peer in a container on the recording computer; with DCO the data channel is in the kernel (`ovpn`) and OpenSSL
  does the control channel, without it OpenSSL encrypts the data (AES-256-GCM); 24 MB each way;
- `ssh`: ssh to a second sshd on 127.0.0.1:2222 (with the installed libraries: its sandboxed pre-authentication
  process is killed by seccomp when instrumented code writes counters), 32 MB each way per cipher clients pick (ChaCha20-Poly1305,
  AES-128/256-GCM, AES-128-CTR) and 16 MB of the device's files with compression (zlib deflate and inflate);
- `tls`: curl against `openssl s_server`: RSA and ECDSA certificates, TLS 1.3 with each cipher and TLS 1.2, 32 MB
  each and 40 short connections (handshakes);
- `apk`: indexes and packages over HTTPS, signatures and checksums verified, contents unpacked (zlib inflate);
- `sha`: SHA-256, SHA-1, SHA-512 and SHA-384 over 32 MB (image checks, torrent pieces, apk).

The system scenarios stop the server while they run. Keys and certificates are made for each run and removed with
it. Daemons are ended with SIGTERM, which they handle.

zlib-ng is used on the device by apk, curl, ssh/sshd and the server (the developer archive, ACME); OpenVPN 2.7
compresses with LZ4/LZO, not zlib.

**What a recording needs** besides the device: for the OpenVPN scenarios, Docker on the recording computer with
the peer image (`--vpn-docker`, the command that runs docker, e.g. `"wsl.exe -u root -e docker"` under WSL):

```bash
printf 'FROM alpine:3.24\nRUN apk add --no-cache openvpn\n' | docker build -t nkos-pgo-vpnpeer:1 -
```

The device must reach nothing for it: the peer connects to the device's UDP port 1194 (WSL's NAT passes only that
direction). `apk` needs the device online (`--with internet`).

```bash
# Each variant: the four libraries of an LLVM build (NK_OUT/sysroot, NK_OUT/openssl, NK_OUT/zlib-ng/build) and
# pgo/libs/with-libs, pgo/libs/server-with-libs as NanoKVM-Server, in a directory of its own.
pgo/pgo.py measure libs --ssh "ssh root@192.168.1.20" --address 192.168.1.20 --build ~/build/libs-a \
    --build ~/build/libs-b --only ssh,tls,openvpn-userspace,sha --vpn-docker docker --rounds 2
```

### The system libraries with Clang

Their flags were screened on .20 on 2026-12-18 with `pgo.py measure libs` (`ssh`, `tls`,
`openvpn-userspace`, `sha`; 2 rounds, ticks per MB, RSS of the process):

| change against the previous LLVM build | openvpn-userspace | ssh | tls: curl / s_server | RSS |
|---|---|---|---|---|
| musl with the C906 tool and the userspace ISA without XTheadVector, -O2 (was upstream Clang, rv64gc) | 56.67 → 51.34 (−9 %) | 5.99 → 5.92 | 2.33 → 2.32 / 4.66 → 4.66 | same |
| OpenSSL -Os (was -O3) | 56.67 → 57.54 (noise) | 5.99 → 6.35 (+6 %) | 2.33 → 2.21 / 4.66 → 4.69 | −0.4 to −0.9 MB per process |
| zlib-ng -O3 (with musl C906 and OpenSSL -O2) | — | no gain shown | — | — |

The build takes both: musl for CPU at no memory cost, OpenSSL -Os for memory (its assembly does the bulk
cryptography at any level; libcrypto.so.3 4.34 → 3.96 MB). zlib-ng stays at -O2, its own choice (its CMake turns
-O3 into -O2 unless -O3 is in `CMAKE_C_FLAGS`). No execution profiles for these yet.

## The ZeroTier add-on (`zerotier`)

`scripts/build-zerotier-addon.py` builds the agent with the committed profile (`--pgo use`, the default) and writes
`profile-fit.json`; `--pgo none` builds without it, as before. `--agent-only` writes only `OUTPUT/zerotier-one`
(no package, no `--apk` needed), for comparisons.

**How it is recorded.** `--pgo generate` builds the instrumented agent (Clang's counters under
`/var/tmp/nkos-pgo/zerotier`; make compiles by paths relative to the source tree, so the profile's names of static
functions fit any build). Nothing is installed: the recorder puts it in its staging area
and runs it there as root with a home directory of its own, for each scenario, and ends it with SIGTERM (the agent
exits normally and writes its counters). The add-on must not be running on the device.

The other member is a container on the recording computer (`--zt-docker`), ZeroTier built from the same pinned
release with its network controller (`ZT_NONFREE=1`: a local test peer, never distributed):

```bash
cp work/zerotier-dist/zerotier-one-*.tar.gz pgo/ztpeer/  # the release archive the add-on build downloads
docker build -t nkos-pgo-ztpeer:1 pgo/ztpeer
```

`begin` starts the peer, which creates a private network (10.198.0.0/24) on its controller and joins it; the device
joins and the peer authorizes it. The two find each other through ZeroTier's roots (the device needs the
internet), or with `--zt-moon` through the peer as a root of their own, then talk directly: the device announces its LAN address and the peer reaches it. Both send physical
packets of at most 1100 bytes (`local.conf`, `physical` `mtu`; 1280 until 2026-12-18, when WSL's eth0 got an MTU of
1280 and such packets no longer fit with their headers): larger UDP packets between the device and a
container behind WSL's NAT are lost, and ZeroTier fragments larger frames itself. Every scenario starts the agent
afresh and waits for the direct path. The scenarios and their weights:

- `transfer` 50: 24 MB each way through the network (TCP);
- `small` 20: 3000 pings of 64 bytes each way, 10 ms apart (the per-packet path);
- `idle` 30: 90 s connected and idle (keepalives, path checks).

Measured with GCC on a PCIe NanoKVM (3 rounds, medians): −3.2 % CPU per MB transferred (24.12 → 23.35 ticks), −2.0 %
for small packets, RSS 9.0 → 8.2 MB; the agent 1.74 → 1.21 MB.

With Clang (2026-12-18, the same device, 2 rounds), against GCC's profiled agent at 26.31 ticks/MB, 7.60 ticks/s small,
RSS 8.2 MB: without a profile 24.58 / 7.37, RSS 6.8 MB; with it 24.30 / 7.30 (−1.1 % / −1.0 %), RSS 6.7 MB. The agent
is 2.09 MB without and 2.38 MB with the profile, libc++ linked in.

```bash
# 1. The instrumented agent (the LLVM build's compiler: LLVM_ROOT, C906_ROOT, NANOKVM_LLVM_SDK; scripts/addon_llvm.py).
scripts/build-zerotier-addon.py --pgo generate --agent-only --output ~/build/zt-gen
# 2. The scenarios; 3. the profile and manifest.
pgo/pgo.py record zerotier --ssh "ssh root@192.168.1.20" --address 192.168.1.20 --build ~/build/zt-gen \
    --run ~/build/zt-run --zt-docker docker
LLVM_PROFDATA=$LLVM_ROOT/bin/llvm-profdata pgo/pgo.py merge zerotier --run ~/build/zt-run
# 4. The optimized and the plain agent, and the comparison.
scripts/build-zerotier-addon.py --agent-only --output ~/build/zt-use
scripts/build-zerotier-addon.py --agent-only --pgo none --output ~/build/zt-none
pgo/pgo.py measure zerotier --ssh ... --address ... --build ~/build/zt-none --build ~/build/zt-use \
    --only transfer,small --zt-docker docker --rounds 3
```
