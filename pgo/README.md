# Execution profiles (PGO)

Some of our programs are compiled with a profile of how they run on a NanoKVM: code that ran is laid out and
optimized for speed, code that never ran for size. A profile is only as good as the load it was recorded under,
and it goes stale as the code changes. This directory holds one method for all of them: the same kind of load,
the same weighting, the same record of how a profile was made, and the same check of when to record it again.

| component | compiler | profile | manifest | programs |
|---|---|---|---|---|
| `server` | GCC (`.gcda`) | `server-cpp/profile/server.gcda.tar.xz` | `server-cpp/profile/manifest.json` | NanoKVM-Server, nkos-torrent (and libtransmission) |
| `rustdesk` | LLVM (text) | `addons/rustdesk/pgo/nanokvm-rustdesk.proftext.xz` | `addons/rustdesk/pgo/manifest.json` | the RustDesk add-on's daemon |
| `zeroclaw` | LLVM (text) | `firmware/alpine/packages/nanokvm-zeroclaw/zeroclaw.proftext.xz` | `.../nanokvm-zeroclaw/manifest.json` | the ZeroClaw add-on |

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
# 1. The instrumented build of the component, for example the server (its output directory: --build below).
PGO=generate platform/build.sh -o ~/build/pgo-gen fetch server
# 2. The scenarios. One run directory per build.
pgo/pgo.py record server --ssh "ssh root@192.168.1.20" --address 192.168.1.20 \
    --build ~/build/pgo-gen/server/out --run ~/build/pgo-run --usb-host ssh:root@192.168.1.30 \
    --image-on-device /data/alpine.iso --image-local ~/alpine.iso --https-image https://dl-cdn.alpinelinux.org/... \
    --https-sha256 SHA256_OF_THAT_IMAGE
# 3. The profile and the manifest, from the run (GCC's counters need the cross toolchain's gcov-tool).
GCOV_TOOL=~/build/pgo-gen/buildroot-output/host/bin/riscv64-buildroot-linux-musl-gcov-tool \
    pgo/pgo.py merge server --run ~/build/pgo-run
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
reason. A part with its own processes gets its own level (`platform/cpu-profile.json`: `server_optimization`,
`torrent_optimization`; the add-ons' opt-level in their `Cargo.toml`).

## When to record again

A profile names functions by a checksum of their control flow. A function whose control flow changed since the
recording has no counts and is compiled as if it never ran; one whose lines only moved keeps its counts; a source
file the recording never ran has no profile at all. The server's build counts all three into
`profile-fit.json` (the release build's comment shows them); the RustDesk build fails when more than a tenth of
the profile's functions lost their counts, and the ZeroClaw build warns when a crate's version changed.

Record again when:

- the build reports more functions without counts than a tenth of the functions that ran in the recording;
- a library the component links is updated (`platform/sources.lock`, `Cargo.lock`), the compiler changes, or the
  optimization level changes (a profile serves only the level it was recorded at: GCC drops the counts of every
  function whose early inlining differs);
- a feature adds code a user runs often (add its scenario first).

## Adding a component or a scenario

A component module names its compiler (`KIND`), profile, manifest, the programs to put on the device and where
they write counters, the files its scenarios change (`STATE`), and its scenarios. By default each scenario runs
with the component's service restarted; a component may replace that (`begin`, `before`, `after`, `end`, as
`rustdesk` does). A scenario is a function that does the thing, checks that it happened and returns what it saw;
the steps a browser tab can take are in `browser.js`, the USB host's in `hosts.py`.
