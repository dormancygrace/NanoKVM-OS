# The execution profile of the RustDesk add-on

`nanokvm-rustdesk.proftext.xz` holds the counters of the daemon's Rust code from sessions on a NanoKVM, in
LLVM's text format. `scripts/build-rustdesk-addon.py` turns it into an indexed profile with the toolchain's
`llvm-profdata` (the `llvm-tools` component of `rust-toolchain.toml`) and gives it to the compiler
(`-C profile-use`): code that ran is laid out and optimized for speed, code that never ran for size. The file
keeps the functions that never ran, with their zero counts; without them that code would be optimized as if
there were no profile.

## Effect

The table shows daemon CPU time over 60 seconds of H.265 at 60 fps on a NanoKVM (SG2002).
It compares the recorded profile at `0dbf780a` (curve25519-dalek 5.0.0) with the previous
opt-level 3 build, alternating two runs of each.

| Session | opt-level 3, no profile | opt-level 2 with the measured profile |
| --- | --- | --- |
| By ID through the relay, video only | 177, 178 ticks | 160, 161 ticks (−10 %) |
| By ID through the relay, with sound and input | 461, 463 ticks | 402, 412 ticks (−12 %) |
| By address, with sound and input | 434, 429 ticks | 383, 383 ticks (−11 %) |
| WebRTC, with sound and input | 380, 372 ticks | 322, 323 ticks (−14 %) |

Without a profile, opt-level 2 and 3 took the same time in every session measured; level 2 makes the
smaller program, and a profile recorded only from video sessions gave smaller gains than the five-session profile in the other three.
The measured program was about 250 KB larger than at opt-level 3 without a profile, and its peak memory was
about 270 KB higher.

The counters name a function by its mangled symbol, which carries the hash of its crate's version and build
settings. A function changed after the recording has no counts and is compiled without a profile; the builder
reports how many there are and fails when they are more than a tenth of the profile, as they are after an
update of the Rust toolchain, of a crate or of the release profile. Record the profile again then, and after
larger changes of the session code.

## What the recorded sessions do

`load/` is the other side of the sessions (`rdload`). It runs on the NanoKVM beside the daemon and fakes
the ID server and the relay on 127.0.0.1, the app's HID and audio sockets, and the app's WebRTC bridge
socket (mounted over the app's in the daemon's own mount namespace). The video is the app's real HDMI stream;
nothing reaches USB. The sessions are the scenarios of `pgo/components/rustdesk.py`, one daemon each, recorded
and weighted as all our profiles are (`pgo/README.md`); `manifest.json` says which ran, how long and with what
weight, and `pgo/pgo.py show rustdesk` lists them.

Sound is a 20 ms Opus-sized packet stream. Input is a pointer that moves every frame (absolute, as the desktop
client sends it), a click and a wheel step about once a second, ten key presses a second as the desktop
client's keycodes, and some characters and Backspace as older clients send them.

Not in the sessions: relative pointer mode, clipboard and file requests (refused by the daemon), errors of the
ID server or relay, direct connections by ID (NAT punching). Their code is compiled for size.

## Recording it again

`pgo/README.md`, "Recording": the instrumented daemon (`scripts/build-rustdesk-addon.py --pgo generate`) and the
load built for the device from `load/` with the same linker and flags as the daemon (the `.cargo/config.toml` of
the add-on applies; add the `libunwind.a` directory as the README of the add-on describes:
`cargo build --locked --release --target riscv64gc-unknown-linux-musl`), both in one directory, then
`pgo/pgo.py record rustdesk` and `pgo/pgo.py merge rustdesk`. The device needs an HDMI picture, H.264 or H.265,
and no RustDesk configuration of its own (`/etc/nanokvm-rustdesk` absent).

`rdload` also measures: with `--pidfile` it prints the daemon's CPU ticks over the session (the table above).
