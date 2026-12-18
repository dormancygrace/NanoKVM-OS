# Execution profiles (PGO)

Some of our programs are compiled with a profile of how they run on a NanoKVM: code that ran is laid out and
optimized for speed, code that never ran for size. A profile is only as good as the load it was recorded under,
and it goes stale as the code changes. This directory holds one method for all of them: the same kind of load,
the same weighting, the same record of how a profile was made, and the same check of when to record it again.

| component | compiler | profile | manifest | programs |
|---|---|---|---|---|
| `server` | LLVM (text) | `server-cpp/profile/llvm/server.proftext.xz` | `server-cpp/profile/llvm/manifest.json` | NanoKVM-Server, nkos-torrent (and libtransmission); GCC's earlier `server-cpp/profile/server.gcda.tar.xz` serves the GCC build only |
| `rustdesk` | LLVM (text) | `addons/rustdesk/pgo/nanokvm-rustdesk.proftext.xz` | `addons/rustdesk/pgo/manifest.json` | the RustDesk add-on's daemon |
| `zeroclaw` | LLVM (text) | `firmware/alpine/packages/nanokvm-zeroclaw/zeroclaw.proftext.xz` | `.../nanokvm-zeroclaw/manifest.json` | the ZeroClaw add-on |
| `libs` | GCC (`.gcda`), one profile per library | `soc/sg2002/musl/profile/musl.gcda.tar.xz`, `soc/sg2002/crypto/openssl-c906/profile/openssl.gcda.tar.xz`, `soc/sg2002/zlib-ng/profile/zlib.gcda.tar.xz` | `manifest.json` next to each | musl (every dynamically linked program), OpenSSL (libcrypto, libssl), zlib-ng |
| `kmods` | GCC (`.gcda`), one profile per part | `soc/sg2002/modules/aic8800/profile/aic8800.gcda.tar.xz`, `soc/sg2002/modules/ovpn/profile/ovpn.gcda.tar.xz`, `soc/sg2002/modules/uvc/profile/uvc.gcda.tar.xz`, `soc/sg2002/modules/uvcvideo/profile/uvcvideo.gcda.tar.xz` | `manifest.json` next to each | kernel modules: the Wi-Fi driver (aic8800_bsp, aic8800_fdrv), OpenVPN's data channel offload (ovpn), the USB webcam function (usb_f_uvc), the USB camera driver (uvcvideo) |
| `zerotier` | LLVM (text) | `firmware/alpine/packages/nanokvm-zerotier/profile/zerotier.proftext.xz` | `manifest.json` next to it | the ZeroTier add-on's agent (zerotier-one) |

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
   in with that table, the program's size and its memory in the pull request.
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

A library many programs share (`libs`) is weighted by time instead (`WEIGHTING = 'time'`): each scenario's
counters per second it ran, times its weight. Brought to the same total, a scenario that barely touched OpenSSL
(an MJPEG stream) would count as much as one that encrypted all the time (an SSH transfer); per second, each adds
what the library really did in it.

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
#    the LLVM build's server step with PGO=generate (soc/sg2002/llvm/stage server; output boardbuild/server/out).
PGO=generate NK_OUT=~/build/pgo-gen ... bash soc/sg2002/llvm/stage server
# 2. The scenarios. One run directory per build.
pgo/pgo.py record server --ssh "ssh root@192.168.1.20" --address 192.168.1.20 \
    --build ~/build/pgo-gen/server/out --run ~/build/pgo-run --usb-host ssh:root@192.168.1.30 \
    --image-on-device /data/alpine.iso --image-local ~/alpine.iso --https-image https://dl-cdn.alpinelinux.org/... \
    --https-sha256 SHA256_OF_THAT_IMAGE
# 3. The profile and the manifest, from the run (Clang's counters: the llvm-profdata of the compiler's LLVM).
LLVM_PROFDATA=$LLVM_ROOT/bin/llvm-profdata pgo/pgo.py merge server --run ~/build/pgo-run
# 4. The optimized build with it, and the comparison with the current one.
pgo/pgo.py measure server --ssh ... --address ... --build ~/build/main/server/out --build ~/build/new/server/out \
    --only direct-h265,webrtc-h264,torrent --rounds 3
```

RustDesk: `scripts/build-rustdesk-addon.py --pgo generate` and `pgo/load` built for `riscv64gc-unknown-linux-musl`,
both in the `--build` directory (`nanokvm-rustdesk-pgo-generate`, `rdload`); no browser, no USB host. ZeroClaw:
`scripts/build-zeroclaw-addon.py --pgo generate` (`zeroclaw-pgo-generate`) and `--with agent`.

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
`profile-fit.json` (the release build's comment shows them); the RustDesk and ZeroClaw builds rename the records of
functions whose crate hashes changed with a crate update (`scripts/rust_profile_rename.py`) and fail when more
than a tenth of the profile's functions still have no counts.

Record again when:

- the build reports more functions without counts than a tenth of the functions that ran in the recording;
- a library the component links is updated (`platform/sources.lock`, `Cargo.lock`), the compiler changes, or the
  optimization level changes (a profile serves only the level it was recorded at: GCC drops the counts of every
  function whose early inlining differs);
- a feature adds code a user runs often (add its scenario first);
- kernel modules (`kmods`): the kernel release changes (`platform/build.sh`, `release=`). The modules are compiled
  against the kernel's headers, and a changed kernel inlines its helpers differently: the r2 recording lost 39 of
  89 functions in the Wi-Fi driver, 47 of 118 in ovpn and 12 of 49 in usb_f_uvc against r4. They are recorded
  on a device that boots the release the build uses.

## Adding a component or a scenario

A component module names its compiler (`KIND`), profile, manifest, the programs to put on the device and where
they write counters, the files its scenarios change (`STATE`), and its scenarios. By default each scenario runs
with the component's service restarted; a component may replace that (`begin`, `before`, `after`, `end`, as
`rustdesk` does). A scenario is a function that does the thing, checks that it happened and returns what it saw;
the steps a browser tab can take are in `browser.js`, the USB host's in `hosts.py`.

## The system libraries (`libs`)

musl, OpenSSL and zlib-ng are built by `platform/build.sh` (`scripts/build-musl.sh`, `scripts/build-openssl.py`,
`scripts/build-zlib-ng.sh`) with their committed profiles; each build writes `profile-fit.json`. Without a profile
(or with `PGO=none`, `--pgo none`) each builds as before, byte for byte. GCC identifies a static function in a
profile by a hash of its source file's path as the compiler was given it: musl's and OpenSSL's makefiles give
relative paths, and zlib-ng's CMake build goes through `server-cpp/relpath-cc.sh`, which makes its absolute ones
relative, so a profile fits wherever the tree lies.

**How they are recorded.** `pgo/build-libs.sh generate DIR` builds the three instrumented (counters under
`/var/tmp/nkos-pgo/{musl,openssl,zlib}`, edge counters only: musl has no TLS block for value profiles; musl's
startup code and `__tls_get_addr` stay uninstrumented). They never replace the device's libraries:
`pgo/libs/with-libs` runs a program in a mount namespace of its own with them bound over the installed ones, the
server's wrapper (bound over `/kvmapp/server/NanoKVM-Server`) runs the server that way, and with it everything
the server starts. The scenarios:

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
it. Each process writes its counters when it exits normally: daemons are ended with SIGTERM, which they handle; a
process that ends with `_exit` writes none. A child that forks and exits without exec writes its parent's counts again; the
daemons here fork only to exec.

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
# 1. The instrumented libraries (TOOLCHAIN: buildroot-output/host of a platform build).
TOOLCHAIN=~/build/main/buildroot-output/host pgo/build-libs.sh generate ~/build/libs-gen
# 2. All scenarios (the server's need a browser tab, as for the server; --only/--skip and parts work the same).
pgo/pgo.py record libs --ssh "ssh root@192.168.1.20" --address 192.168.1.20 --build ~/build/libs-gen \
    --run ~/build/libs-run --vpn-docker "docker" --with internet [server options: --usb-host, --image-*, --seeder]
# 3. One profile and manifest per library (scenarios that never ran a library are left out of its profile).
GCOV_TOOL=~/build/main/buildroot-output/host/bin/riscv64-buildroot-linux-musl-gcov-tool \
    pgo/pgo.py merge libs --run ~/build/libs-run
# 4. The optimized libraries and the comparison (the profiles of step 3 are in the tree now).
TOOLCHAIN=... pgo/build-libs.sh use ~/build/libs-use && TOOLCHAIN=... pgo/build-libs.sh none ~/build/libs-none
pgo/pgo.py measure libs --ssh ... --address ... --build ~/build/libs-none --build ~/build/libs-use \
    --only direct-h265,webrtc-h264,mjpeg,ssh,tls,openvpn-userspace --vpn-docker docker --rounds 3
```

OpenSSL's optimized build keeps each function in its own section (`-fno-reorder-functions`), so the hot-function
layout (`hot-sections.ld`) still applies.

### The system libraries with Clang

The LLVM build (`soc/sg2002/llvm`: `bootstrap` and `libc` for musl, `tls` for OpenSSL, `zlib` for zlib-ng) does not
use the GCC profiles above. Its flags were screened on .20 on 2026-12-18 with `pgo.py measure libs` (`ssh`, `tls`,
`openvpn-userspace`, `sha`; 2 rounds, ticks per MB, RSS of the process):

| change against the previous LLVM build | openvpn-userspace | ssh | tls: curl / s_server | RSS |
|---|---|---|---|---|
| musl with the C906 tool and the userspace ISA without XTheadVector, -O2 (was upstream Clang, rv64gc) | 56.67 → 51.34 (−9 %) | 5.99 → 5.92 | 2.33 → 2.32 / 4.66 → 4.66 | same |
| OpenSSL -Os (was -O3) | 56.67 → 57.54 (noise) | 5.99 → 6.35 (+6 %) | 2.33 → 2.21 / 4.66 → 4.69 | −0.4 to −0.9 MB per process |
| zlib-ng -O3 (with musl C906 and OpenSSL -O2) | — | no gain shown | — | — |

The build takes both: musl for CPU at no memory cost, OpenSSL -Os for memory (its assembly does the bulk
cryptography at any level; libcrypto.so.3 4.34 → 3.96 MB). zlib-ng stays at -O2, its own choice (its CMake turns
-O3 into -O2 unless -O3 is in `CMAKE_C_FLAGS`). No execution profiles for these yet.

## Kernel modules (`kmods`)

The Wi-Fi driver (aic8800_bsp, aic8800_fdrv), OpenVPN's data channel offload (ovpn), the USB webcam function
(usb_f_uvc) and the USB camera driver (uvcvideo, a camera on the NanoKVM's USB in host mode) are built by
`platform/build.sh` (`modules`) with their committed profiles; the flags come from `pgo/kmod/pgo-flags.sh`, which
`pgo/build-kmods.sh` uses too, so the recorded and the shipped modules are compiled alike. ovpn, usb_f_uvc and
uvcvideo are built there from the kernel's sources as external modules (the kernel keeps `CONFIG_OVPN=m`,
`CONFIG_USB_F_UVC=m` and `CONFIG_USB_VIDEO_CLASS=m`, which export what they need; the kernel's own `ovpn.ko`,
`usb_f_uvc.ko` and `uvcvideo.ko` are left out of the image; `pgo/kmod/uvc-source.sh` copies the sources of
usb_f_uvc and uvcvideo and writes their Makefiles). A part without a profile builds byte for byte as before.
`profile-fit.json` of each part is in `modules/profile-fit/PART/`.

Other modules were looked at and left without a profile: the hardware crypto, the small core's firmware and
the capture drivers spend their time waiting on hardware or in code the profile would not change
(measured on a PCIe NanoKVM: aic8800's threads are ~6 % of the CPU during a Direct stream and ~40 % during an
OpenVPN DCO transfer; ovpn's own code and the softirq under it ~20 %).

**How they are recorded.** The kernel has no `CONFIG_GCOV_KERNEL`, and it does not need it:
`pgo/build-kmods.sh generate DIR` builds the five modules with `-fprofile-arcs -fprofile-info-section`, and
`pgo/kmod/nkgcov.c`, linked into each, finds its objects' `gcov_info` in the `.gcov_info` section
(`nkgcov_begin.c` and `nkgcov_end.c` frame it) and serves each as a `.gcda` file in GCC's format under
`/proc/nkgcov-MODULE/` (read with `cat`: the files have no size); writing to `/proc/nkgcov-MODULE/reset` zeroes
the counters. `nkgcov.h` wraps the module's `module_init` and `module_exit` to register and remove them. Counters
are updated atomically where the target can (`-fprofile-update=prefer-atomic`).

**Where the trees lie.** GCC identifies a static function in a profile, an inline function of a kernel header
among them, by a hash of the name of its file, and Kbuild names the kernel's headers by absolute paths. Both builds
(`pgo/build-kmods.sh` and `platform/build.sh`) therefore compile the profiled parts through `pgo/kmod/stable-cc.sh`,
which writes the kernel's source and build trees as the links `.nk-ksrc` and `.nk-kbuild` in each module directory:
a profile fits wherever the trees lie. The profiles recorded before that (their manifests' `migrated`) were moved to
these names by `pgo/kmod/migrate-gcda.py`, which matches each function in the notes (`.gcno`) of an instrumented
build made as the recorded one was and gives it the identifier of the function of the same name and control flow in
one made now; the counters are unchanged.

The installed modules are never replaced. `begin` loads the instrumented ovpn (after its dependencies) and swaps
the Wi-Fi driver with `pgo/kmod/wifi-reload.sh`, run detached on the device (the recorder's connection goes down
with the driver): Wi-Fi stopped, the driver unloaded, the instrumented one loaded with the options of
`/etc/modprobe.d`, Wi-Fi started; without an answer from the gateway within 60 s it loads the installed driver
again. `end` loads the installed modules (ovpn again only if it was loaded before); a reboot does too. A device
reached only over Wi-Fi is fine: test the swap once with `wifi-reload.sh installed` first. No OpenVPN may run. A
device without the Wi-Fi driver loaded (a NanoKVM on Ethernet) records the other parts only.

uvcvideo is swapped only when a USB camera is bound to it (on the USB host port, the device's USB in host mode) by
`pgo/kmod/uvcvideo-reload.sh`: the application stopped (it holds the camera), the installed driver unloaded, the
instrumented one loaded after its dependencies (`uvc`, `videobuf2`), the camera bound again, the application
started. `end` loads the installed driver the same way. The device needs a camera-capable system (server and web
with `/api/camera`).

usb_f_uvc is swapped (only with `--usb-host windows` and a camera reader there, see below) by
`pgo/kmod/uvc-reload.sh`: USB stopped, the webcam function `uvc.0` taken apart in configfs (`S03usbdev` keeps it
when the webcam is off, and it holds the module), the module replaced, USB composed again from the flags with
`usb.webcam` set. `end` loads the installed module the same way. The device needs a webcam-capable system
(server, web, `S03usbdev`, `nkos-uvc`).

The scenarios, weighted by time, are what goes through the Wi-Fi of a device reached over it:

- `direct-h265` 30, `webrtc-h264` 15, `mjpeg` 5: the server's video scenarios (a browser tab, as for the server):
  the driver transmits;
- `ssh-transfer` 15: 64 MB to the device and 64 MB back through its sshd: receive, then transmit;
- `openvpn-dco` 25: `libs`' OpenVPN scenario with DCO (the installed libraries): ovpn encrypts with the kernel's
  AES-GCM, 24 MB each way, over the Wi-Fi (needs `--vpn-docker`, see `libs`);
- `idle` 10: a minute connected with nobody watching (power save, beacons);
- `webcam-720p` 8, `webcam-1080p` 4: the USB webcam. The browser tab sends a real camera (the recording computer's
  own camera, chosen in the tab's Webcam menu; something moving in front of it), and the USB host reads the
  "NanoKVM Camera" device for 60 s with ffmpeg (DirectShow, MJPEG, copied, not decoded): `--usb-host windows`, the
  Windows ffmpeg from `PATH` or `NKOS_PGO_FFMPEG`. Fails below a third of the frame rate or 16 kB per frame.
- `camera-1080p` 6, `camera-720p` 6, `camera-h264` 6: a USB camera on the NanoKVM (`--with camera`): MJPEG at
  1920x1080 and 1280x720 to the browser tab as the Camera page shows it (`/api/camera/mjpeg`), and the camera's
  own H.264 at its largest picture over RTSP (`/camera`) to ffmpeg here, 60 s each. The camera's watermark is turned
  off for them (it sends the camera through the hardware's H.264 chain); `/etc/kvm/camera_watermark.json` and
  `/etc/kvm/camera_format` are put back at the end. They leave over the network: on a NanoKVM on Ethernet this is
  the driver's only load.

ovpn's profile comes from `openvpn-dco` alone (the other scenarios never run it); usb_f_uvc's from the webcam
scenarios (50 of its 252 functions ran); uvcvideo's from the camera scenarios, recorded on a Cube on Ethernet with
an Anker PowerConf C200 (111 of its 248 functions ran). The current Wi-Fi profile was recorded without the video scenarios: the
PCIe NanoKVM had no HDMI source; its manifest lists them as not recorded.

Measured on a PCIe NanoKVM over Wi-Fi (3 rounds, medians, the plain build first): the driver's receive thread
−12 % per Direct frame (3.93 → 3.46 ticks per 100 frames), −6 % per MB over SSH, −2 % with OpenVPN DCO; its
transmit thread −9 % per MB with DCO; the whole system's busy time −1.3 % (Direct), −0.5 % (DCO), unchanged over
SSH (within the spread). aic8800_fdrv 959 → 808 KB, aic8800_bsp 224 → 197 KB, ovpn 115 → 107 KB. usb_f_uvc, `webcam-720p` (3 rounds,
per 100 frames): the gadget's video pump thread (`UVCG`) −9 % (123 → 112 ticks), its workqueue −5 %, the whole
system within the spread; usb_f_uvc 159 → 142 KB. uvcvideo on the Cube over Ethernet (3 rounds, medians, per 60 s):
uvcvideo 197 → 186 KB. Its kernel workers (`kworker/*uvcvideo`) took −4 % with MJPEG 1080p (369 → 354 ticks; the
core is saturated, the server's TLS takes most of it) and −2 % with the camera's H.264 over RTSP (96 → 94); these
are sampled worker totals, not the driver's own work: uvcvideo's work runs on a shared pool whose worker names its
current or last work, and the sampler then counted a worker's whole lifetime when it took the name. The webcam's
workqueue figure above was sampled the same way. The sampler now counts a worker's ticks only between two samples
where it had the name at both.

`measure kmods` loads each build's modules in turn (Wi-Fi swapped for each) and samples, besides the server, the
whole system's busy time (`system`: user, system, irq and softirq time of `/proc/stat`) and kernel threads by name
(`kthread:PATTERN`, a shell pattern: the driver's `aicwf_bustx`/`aicwf_busrx` threads, the SDIO interrupt thread,
`ksoftirqd`, the webcam's `UVCG` and `kworker/*-uvcgadget`, the camera's `kworker/*uvcvideo`), the time in
interrupts and softirqs (`irq`, `softirq` of `/proc/stat`; `irq` stays 0 on a kernel without
`CONFIG_IRQ_TIME_ACCOUNTING`, whose interrupt time lands in what the tick interrupted), and `nkos-uvc`.

```bash
# 1. The instrumented modules (KERNEL: the kernel directory of the platform build the device runs, with src/ and
#    build/; the modules load only into that kernel).
KERNEL=~/build/main/kernel TOOLCHAIN=~/build/main/buildroot-output/host pgo/build-kmods.sh generate ~/build/kmods-gen
# 2. The scenarios (a browser tab for the video scenarios; --address is also the OpenVPN peer's remote).
pgo/pgo.py record kmods --ssh "ssh root@192.168.1.20" --address 192.168.1.20 --build ~/build/kmods-gen \
    --run ~/build/kmods-run --vpn-docker "docker"
# 3. A profile and manifest per part.
GCOV_TOOL=~/build/main/buildroot-output/host/bin/riscv64-buildroot-linux-musl-gcov-tool \
    pgo/pgo.py merge kmods --run ~/build/kmods-run
# 4. The optimized modules and the comparison.
KERNEL=... TOOLCHAIN=... pgo/build-kmods.sh use ~/build/kmods-use && KERNEL=... TOOLCHAIN=... pgo/build-kmods.sh none ~/build/kmods-none
pgo/pgo.py measure kmods --ssh ... --address ... --build ~/build/kmods-none --build ~/build/kmods-use \
    --only direct-h265,ssh-transfer,openvpn-dco --vpn-docker docker --rounds 3
# The webcam scenarios: add --usb-host windows (the NanoKVM's USB on a Windows computer with ffmpeg) to 2 and 4.
# The camera scenarios: add --with camera (a USB camera on the NanoKVM's USB host port) to 2 and 4.
```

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
# The release archive the add-on build downloads (work/zerotier-dist/zerotier-one-1.16.2.tar.gz) next to:
printf 'FROM alpine:3.24\nRUN apk add --no-cache build-base linux-headers libstdc++\nCOPY zerotier-one-1.16.2.tar.gz /src.tgz\nRUN cd / && tar -xzf src.tgz && cd ZeroTierOne-1.16.2 && make -j16 one ZT_NONFREE=1 ZT_SSO_SUPPORTED=0 && cp zerotier-one /usr/sbin/ && cd / && rm -rf ZeroTierOne-1.16.2 src.tgz\n' > Dockerfile
docker build -t nkos-pgo-ztpeer:1 .
```

`begin` starts the peer, which creates a private network (10.198.0.0/24) on its controller and joins it; the device
joins and the peer authorizes it. The two find each other through ZeroTier's roots (the device needs the
internet), then talk directly: the device announces its LAN address and the peer reaches it. Both send physical
packets of at most 1100 bytes (`local.conf`, `physical` `mtu`; 1280 until 2026-12-18, when WSL's eth0 got an MTU of
1280 and such packets no longer fit with their headers): larger UDP packets between the device and a
container behind WSL's NAT are lost, and ZeroTier fragments larger frames itself. Every scenario starts the agent
afresh and waits for the direct path. The scenarios, weighted by time:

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
