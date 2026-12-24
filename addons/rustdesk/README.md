# NanoKVM RustDesk add-on

Optional HDMI/USB HID endpoint for RustDesk clients (AGPL-3.0-only; see
NOTICE). It implements RustDesk password authentication, ID registration and
relay encryption. It obtains encoded HDMI frames and submits USB input to the
existing NanoKVM app.

## Architecture and limits

The daemon uses four root-only Unix sockets under /run/nanokvm-rustdesk.
A JSON version-1 subscription is followed by 40-byte OKVF headers and Annex B
H.264/H.265 frames; codec zero carries a bounded error message. The app shares
its existing encoder. At each login the add-on automatically adopts the shared
selected/active codec (H.265 by default when idle without a selection). Old add-on
codec preferences are ignored. Reconnect after changing the device codec; a client
without support receives a clear error. Device bitrate, GOP and
frame rate remain in the existing Screen settings. No additional codec runs on
the SoC. Maximum 1440x2560 portrait output uses H.265 and requires client support.

Files, clipboard, chat and ATX are not implemented. RustDesk 1.5
sessions attempt encrypted direct TCP by ID using LAN address exchange and NAT
punching, then fall back to encrypted relay. IPv6-only direct-by-ID currently
uses relay. The explicit IP listener remains loopback by default; "Connect by
address" in the settings (`listen_address` 0.0.0.0) opens it on the device's
addresses. A client that connects by address has no key of the device to
check, so such a session is not encrypted; the password is still asked for.

The ID server only passes on the relay and peer addresses a controller asks
for, so the daemon checks them before it connects. A relay must be the
configured relay or ID server host, or have only Internet addresses, and the
daemon connects to the address it checked; a punched peer must be on the
Internet. Private addresses are accepted when the ID server itself is on a
private network. Relay session IDs are at most 64 letters, digits, `-` or `_`.
After login, a controller's packets may be up to 64 KiB.

The daemon accepts WebRTC whenever the installed add-on supports it, whatever
the NanoKVM video transport (Settings > Computer > Video) is. The client chooses: a
request with a WebRTC offer is answered over WebRTC, one without over TCP or
relay. WebRTC uses ICE/DTLS/SCTP through
the server's WebRTC stack (libdatachannel) without decode/re-encode. SDP and ICE use authenticated
encrypted hbbs TCP; the signed RustDesk identity binds the local DTLS fingerprint.
Relay remains available when the ID server cannot route signaling. ICE uses
the STUN and TURN servers of the NanoKVM configuration (stun and turn in
/etc/nkos/server.yaml; by default Google's and Cloudflare's STUN), as the
browser video stream does. Relay-only ICE
requests still use the TCP relay: the add-on does not accept them yet, even
with a TURN server configured. The first data channel must be ordered and fully reliable. Configure the same custom
ID server and public key in the client.

Only one session owns input. An existing browser controller blocks external
input. Browser joins stay view-only while RustDesk owns control; explicit
takeover drains held keys/buttons before new browser input. The heartbeat is
two seconds and expiry ten seconds. Input refusal disables input for that session
while video/audio continue. Absolute scrolling uses the absolute HID interface
and the app's selected pointer translation. Enabled remote access prepares USB
keyboard and both mouse interfaces through the existing validated composition;
unrelated functions are preserved.

The picture contains the target's cursor, and the client is told so: it draws
no pointer of its own. With `local_pointer` (Client pointer in the settings)
the client draws one that moves at once, a blue dot as it gets no cursor
shape, and the target's cursor follows it with the delay of the video.

## Package and settings

nanokvm-rustdesk is a riscv64 package built apart from the OS packages; nanokvm-release depends on it.
It depends on bridge capability version 2 (the control channel described under
"Remote access USB defaults") and WebRTC, audio, auto-codec and USB-defaults
capability version 1 supplied by the updated nanokvm-app, plus OpenRC. Upgrade the application before
this package. Installation alone leaves it stopped. Upgrade restarts only a service
that was running; removal stops it and removes its runlevel entry.

The package is part of every NanoKVM OS: `nanokvm-release` depends on it, and
it updates with the other packages. It stays off until switched on in
Remote access > RustDesk; until then the daemon does not run and the server keeps
no bridge socket open. RustDesk has one management screen with its versions,
ID, temporary password, service switch and password mode. Server and viewer
settings are under Advanced settings. English and Russian labels are
provided.

The private /etc/nanokvm-rustdesk directory contains config.json, the stable ID,
UUID and signing key. User state survives package removal and reinstallation.
Configuration writes are atomic with mode 0600; the status API always omits the permanent password.
Fresh installs default to temporary passwords. The daemon generates ten easy-to-read
characters from OS randomness on each start and after a successful new login.
An authenticated peer may reconnect with its previous credential for thirty
seconds since its last received message, using the same peer ID, name and
nonzero session ID. The cache is bounded to 32 peers; wrong identities and new
sessions require the current password. Wrong passwords never rotate or lock
it: their answer waits 300 ms, and after five recent ones twice as long each
time, up to a minute. All sources count together, since relayed peers share
the relay's address. The count resets after a correct password or 15 quiet
minutes, and a correct password is always admitted at once; the runtime
status shows the recent count and the time of the last one. A connection gets
five password attempts and three empty probes, the client's "is a password
needed" question. Only the admin status API exposes
this password while the service runs; its runtime file has mode 0600 and is removed
on stop. The "New password" action restarts RustDesk and disconnects its sessions.
Existing configurations retain permanent mode on upgrade. Switching to temporary
mode preserves the permanent credential, but accepts only the temporary password.
An empty GUI field in permanent mode preserves the stored password; permanent
passwords need 8-64 UTF-8 bytes. The daemon publishes settings-output.json for the ID and a runtime status
file showing sessions and recent registration acknowledgements. Its log goes
to syslog with the tag `nanokvm-rustdesk`; messages about connections are
limited to 20 lines a minute plus a count of the rest.

Example config.json (automatic temporary password):
{
  "service_enabled": true,
  "use_official_id_server": true,
  "rendezvous_server": "",
  "relay_server": "",
  "server_key": "",
  "password_mode": "temporary",
  "codec": "auto",
  "max_clients": 1
}

CLI validation: nanokvm-rustdesk --check --config /etc/nanokvm-rustdesk/config.json.
Use the normal apk and rc-service/rc-update commands for manual lifecycle.
NANOKVM_RUSTDESK_DATA overrides the identity directory for isolated tests.

## Releases

Run Actions → RustDesk add-on → Run workflow on main after merging a change to
the add-on (`.github/workflows/rustdesk.yml`). It builds and checks the APK,
corresponding source with vendored crates, APKBUILD and checksums, then stages
the APK for Pages; the archive and APKBUILD stay in the run's artifact. A lightweight `nanokvm-rustdesk-VERSION-rN` Git tag reserves the
revision; no add-on GitHub Release is created. N is one more than the highest
tagged revision of VERSION.

The APK is authenticated through the signed add-on repository index. The
completed production workflow schedules **APK repository**, which validates
candidate hashes and package metadata, signs the independent add-on index
with ECDSA, and deploys it to Pages. Approve its protected signing job to make
the add-on available; no OS release is required. PRs and `dry_run` never stage
production candidates. Retry a Pages failure by rerunning APK repository on
main, without rebuilding the add-on.

Pages keeps the current version and two previous versions of each add-on.
Its installed source link opens the Git tree of the version's tag, which
stays. Existing legacy RustDesk Releases keep their source assets so their
installed source links remain valid. Devices update it with the other
packages; APK checks compatibility with their installed OS. OS publication does not pin
or roll back independent add-ons. See [publication and retention](../../docs/UPDATES.md#package-publication-and-retention).

## Build and source

Cargo.lock pins the Rust dependencies; no native codec or crypto library is
required. `rust-toolchain.toml` pins the release compiler and the RISC-V musl
target. Run Cargo from this directory with rustup on PATH: local builds and CI
then use the same compiler. Dependabot checks this toolchain pin daily,
separately from the crate updates. `Cargo.toml`'s `rust-version` remains the
minimum supported compiler, checked separately in CI; it is not the release pin.

Host tests run with `cargo test --locked`. CI also checks all binaries and
features for `riscv64gc-unknown-linux-musl`. The packaging builder records the
compiler selected in this directory. Exported archives include the toolchain
file, vendor/ and .cargo/config.toml and support `--locked --offline` builds and
tests once the pinned compiler and target have been installed. Native Alpine
APKBUILDs continue to use Alpine's Cargo/Rust packages (at least the declared
minimum version); rustup is not required for those distribution builds.

For an unsigned local test package from the repository root, with cargo,
fakeroot, apk-tools 3 mkpkg and the LLVM build's compiler and musl sysroot
available (LLVM_ROOT, C906_ROOT and NANOKVM_LLVM_SDK as for
soc/sg2002/llvm; scripts/addon_llvm.py, `.github/actions/llvm-sdk`), which
link the daemon with Clang and LLD:
fakeroot python3 scripts/build-rustdesk-addon.py --apk /path/to/host-apk --output work/rustdesk-artifacts --source-url https://github.com/dormancygrace/NanoKVM-OS/tree/nanokvm-rustdesk-VERSION-rN/addons/rustdesk

The builder optimizes with the recorded execution profile (pgo/README.md); it
needs rustup's `llvm-tools` component, which rust-toolchain.toml selects.
`--pgo generate` builds only the instrumented daemon that records a new profile.

The exported source can also cross-build directly without repository scripts.
The binary links the linker's musl, which must be 1.2.6 or later (the LLVM
build's is): rustup's own musl for this target starts threads on a misaligned stack, so
`.cargo/config.toml` turns self-contained linking off. Put rustup's
`libunwind.a` alone in a directory and repeat the configured flags with that
directory added:
mkdir -p /tmp/rust-unwind && cp "$(rustc --print sysroot)/lib/rustlib/riscv64gc-unknown-linux-musl/lib/self-contained/libunwind.a" /tmp/rust-unwind/
CARGO_TARGET_RISCV64GC_UNKNOWN_LINUX_MUSL_LINKER=/path/to/riscv64-musl-clang CARGO_TARGET_RISCV64GC_UNKNOWN_LINUX_MUSL_RUSTFLAGS="<the rustflags of .cargo/config.toml> -C link-arg=-L/tmp/rust-unwind" cargo build --locked --offline --release --target riscv64gc-unknown-linux-musl

Install the Rust riscv64gc-unknown-linux-musl target first. The builder produces a static RV64GC
binary (its only vector instructions are the frame cipher's two C906 kernels)
and root:root payload ownership. It exports
adapted source, Cargo.lock, vendored dependencies and packaging recipes as a
separate source archive, kept with the build; it is not published. The APK installs only
LICENSE, NOTICE, upstream.json and source.json (the Git tree URL), alongside
the binary and lifecycle files. It never installs the source archive or vendored
crates. The installed web link opens the source tree of the exact package revision.
The builder performs no signing, publication or installation.

For Alpine repository builds, place the exported source archive next to
firmware/alpine/packages/nanokvm-rustdesk/APKBUILD, generate abuild checksums
and build on riscv64 Alpine. Signing and repository publication belong to the
normal release workflow, after a test on a device. GUI installation requires
a configured repository containing the package.

## Testing

Host tests cover the protocol password challenge, rejected logins, continued
video during a slow HID reply, input mapping, crypto/framing and persistent
identity.
Test live HDMI, USB, client compatibility and registration on your own device
before relying on the add-on.

## Versions and upstream reference

The add-on has its own Cargo/APK version. `upstream.json` records the audited
RustDesk 1.5.5 protocol reference and exact source commits; it is embedded in
the daemon and installed alongside it so the UI follows the installed package.
This is a partial protocol endpoint, not a full RustDesk fork.
RustDesk 1.5.5 uses the same session and rendezvous schemas as 1.5.4.
The protocol additions of 1.5.1 are optional. Trusted-device v2 credentials,
OS-login messages and remote-USB control are not implemented or advertised;
password authentication and the existing KX v0/v1 paths remain in use.
`nanokvm-rustdesk --version` prints both versions without starting the service.
The network version remains the reference version, not the newest client release.

The reference pair follows published stable releases of
[RustDesk](https://github.com/rustdesk/rustdesk/releases): `rustdesk_commit`
resolves the release tag, and `hbb_common_commit` is the `libs/hbb_common`
submodule commit in that exact RustDesk tree. Neither follows a moving branch.
The upstream watcher opens one review PR with both commits for each new stable
release; it ignores standalone changes to `hbb_common/main` and prereleases.
Review and port relevant protocol changes, run the add-on tests, then update
all three reference fields and NOTICE together. A notification PR does not
claim that the protocol has already been adapted. Normal builds use our local
implementation and Cargo.lock; they do not fetch RustDesk or hbb_common.


TCP/relay advertises KX v1, which derives independent transmit/receive keys with
the upstream BLAKE2b transcript. Legacy v0 controllers remain supported; an
unoffered version fails closed. WebRTC carries the same protobuf messages over
DTLS, advertises KX v0 in the signed identity, and does not add secretbox framing.
The IPC bridge and daemon bound message sizes, fragment reassembly, ICE queues,
pending handshakes and session teardown. View-only ControlPermissions cannot
submit HID, acquire an input lease or send release events.

Client OptionMessage.disable_keyboard is honored at login and during a session.
Switching to view-only discards queued movement, releases held input and ends
its input lease; remote keyboard options cannot override server-side permissions.

## Default transport policy (0.3.0-r2)

webrtc_enabled is not set by hand: the NanoKVM server writes it (true when the
installed add-on supports transport settings, false otherwise) and restarts a
running daemon when it changes. A configuration without the field keeps WebRTC
off. Classic TCP rendezvous attempts encrypted
direct TCP and local-address connection before relay. A direct listener is
created only for a bounded ID-server request; the permanent direct-IP listener
keeps its existing loopback default. Authentication, signed identity, KX v1,
view-only and viewer limits apply to these direct sessions.

The official 1.5 client does not try TCP in a round that contains a WebRTC offer.
For TCP connections by ID, disable WebRTC in that client too. Requests forcing
relay, or declaring symmetric NAT, retain relay fallback. Unsupported KCP/UDP
requests can use the client's TCP leg when no WebRTC offer is present.

## Optional USB audio

Sound from the connected computer uses the existing optional USB speaker
function. Transmit sound prepares USB audio while remote access is enabled;
choose the NanoKVM USB audio output on that computer. No keyboard/mouse
function is required for sound.

The app shares one existing Opus capture/encoder with browser listeners:
48 kHz, stereo, 20 ms packets. RustDesk forwards the encoded packets unchanged
inside the same authenticated encrypted TCP, relay or optional WebRTC session.
The normal RustDesk mute option detaches its audio subscription; video continues.
Unmute and USB rebind reconnect to the current capture. There is no microphone
or bidirectional voice-call support. No extra codec process runs per viewer.
A slow connection keeps only recent sound instead of accumulating a backlog.
Video does the same: a frame the connection is not ready for within 250 ms is
dropped, and so are the frames after it until the next keyframe, which is
requested then and every second until it arrives. A slow viewer sees fewer
frames instead of losing the session.

The fourth root-only socket, audio.sock, uses bounded OKAF v1 headers. Requests
for info query the USB function without starting ALSA capture. The bridge and
Rust daemon bound packet sizes to 1275 bytes and release subscriptions on
mute, disconnect or shutdown. Rendezvous audio permission uses the canonical
1.5 two-bit permission slot and cannot be overridden by a client option.

## Remote access USB defaults

The enabled daemon asks the private app bridge to prepare USB before accepting
connections, including on boot and service restart. Enabling remote access also
prepares USB keyboard and both absolute/relative mouse. The app uses its existing
validated, serialized composition and preserves other functions and pointer
profile. Endpoint budget failures are reported; unrelated functions are not
silently removed. Disabling RustDesk does not disable shared USB functions.

Transmit sound defaults to enabled for new and legacy configs; audio_enabled=false
disables RustDesk sound and client permission while leaving shared USB audio
available to other viewers. Enabling it prepares USB audio automatically. The
source computer must select the NanoKVM speaker output. Keyboard/mouse errors
disable that session's input without ending video/audio; reconnect after restoring
USB input. Individual HID frames time out after three seconds.

When the USB profile exposes only the relative mouse, the application bridge
converts Android absolute positions into screen pixel deltas, preserves small
movements and sends large deltas as multiple USB reports. Its first position
anchors the session. The normal two-mouse profile still uses absolute input.
Gadget writes use bounded nonblocking syscalls; a missing readiness event must
not hold input indefinitely. Login announces the negotiated keyboard permission
on every connection. The application waits up to two seconds for the first
usable encoder frame without changing HDMI power intent.

Input goes to the app bridge on control.sock, like the other three sockets
reachable by root only (directory 0700, socket 0600, peer uid 0); the bridge
asks for nothing more. Each RustDesk session keeps one connection, opened with
its first frame: `OKHC`, version 1, three reserved bytes and the 16-byte
session id. A frame is a count of 1 to 8 and that many 8-byte records, a kind
and 7 payload bytes:

| Kind | Payload |
| --- | --- |
| 1 keyboard | modifiers, six key usages |
| 2 relative pointer | buttons, x, y, wheel (signed bytes, x and y within ±127) |
| 3 absolute pointer | buttons, x and y (u16 little-endian, 0 to 32767), wheel |
| 4 heartbeat | |
| 5 close | |
| 6 prepare USB | belongs to no session; alone in its frame |

The bridge answers every frame with one status byte: 0 done, 1 another
controller holds input (the session waits for it), 2 the session lost input,
3 invalid record, 4 timed out, 5 the USB write or preparation failed. The
records of a frame run in order within two seconds altogether and the first
failure ends the frame. Only a report takes the input lease; the bridge keeps
a session, with what it holds, until its close record or ten seconds without
a frame, whether or not its connection is still open. The steps of one
relative movement share a frame, written at once.

A connection that fails is replaced within the same three seconds and the
frame is sent once more; a frame that timed out or was refused is not
repeated. Keyboard and absolute pointer reports carry the whole state, so a
repeated one changes nothing, and a relative frame can at most move the
pointer twice. The bridge closes connections only when the app stops, which
also releases every held key and button. An app that is killed releases
nothing, with or without this channel; the session's next keyboard or
pointer report then sets the state right.

## Display association

This endpoint advertises one HDMI capture. A generic absolute USB mouse maps to
the Windows primary display, so a secondary HDMI capture needs correct display
association: with two monitors, control works when the captured NanoKVM
display is the primary one. OS monitor enumeration and capture switching
require a host helper and additional capture/selection support; they are not
implemented in this version.

## C906 build

The release build is the C906 build: `cargo build --locked --offline --release --target riscv64gc-unknown-linux-musl` with the existing cross-linker environment (the native Alpine recipe uses `--target riscv64-alpine-linux-musl`). The release profile selects optimization level 2, full LTO and one codegen unit; `.cargo/config.toml` enables static CRT, the scalar T-Head extensions every C906 implements and unaligned loads and stores (the C906 executes them itself; without the flag LLVM reads a word at an unknown alignment byte by byte) for both targets, so no extra option is needed. Keep the explicit `--target`: it confines the flags to target code (build scripts and proc-macros are built for the host). The settings above apply to every release build. The packaging builder also optimizes with the execution profile recorded on a NanoKVM (pgo/README.md: 10 to 14 % less CPU per session) and records the exact flags, compiler identity and profile in build-profile.json. This Rust backend does not implement RVV 0.7.1, so compiled code is scalar; the only vector instructions are the two generated kernels of the frame cipher (see "C906 framing and Salsa testing").

Local unpublished APK/source pairs can be built with --local-only instead of --source-url; source.json records the local archive digest and publication state. This avoids claiming a public download exists before publication.

## C906 framing and Salsa testing

The frame reader and writer reuse a bounded payload buffer. Protobuf output is
encoded behind a reserved 16-byte tag prefix, and XSalsa20-Poly1305 processes
that buffer in place. The existing tag-prefix wire format, KX directions and
nonce counter rules are retained. Buffers above 1 MiB are released after the
frame; the maximum wire frame is 8 MiB.

A video frame is not copied on its way: the bridge reader takes a buffer with
room around the payload, that of an earlier frame unless it grew above 1 MiB,
and reads into it without filling it first, the
session writes the RustDesk message headers into that room, and the same
buffer is encrypted and sent. A test compares the message with what prost
encodes.

Production uses the XSalsa20-Poly1305 of `src/frame_crypto.rs`. Its plain
Rust part (Salsa20 with the 16 state words in registers and whole-word XOR,
Poly1305 in radix 2^64 with 128-bit products) does short frames, what is left
over of long ones, and everything in the host tests. On the SG2002, whole
groups of five blocks go to two generated C906 kernels, the designs of the
OS's ChaCha20 and Poly1305: four blocks in XTheadVector lanes and a fifth in
scalar registers, their instructions interleaved.

- `src/salsa20_c906.S` (`soc/sg2002/cpu/go-crypto-c906/gen_salsa20_c906.py`):
  320 bytes per group, from the first whole group after the frame's first 32
  bytes.
- `src/poly1305_c906.S` (`gen_poly1305_vector.py --rust`): 80 bytes per group
  in radix 2^26, from four groups on.

Their vector and XTheadBb instructions are `.4byte` words that the generators
check against GNU as, so rustc's own assembler builds them; CI checks that the
files are what the generators write.

The kernels execute vector instructions without asking the kernel first, as
the server's OpenSSL does. Every NanoKVM OS kernel starts a program with
vector state enabled (`CONFIG_RISCV_ISA_V_DEFAULT_ENABLE=y` in every kernel
built from this repository, which includes every kernel shipped with the
bridge this add-on depends on), neither the daemon nor
its service turns it off, and kernel patch 0078 keeps it from being turned
off at all. So the add-on needs no kernel newer than the one of the OS it can
be installed on, and its start need not wait for a reboot.

The cipher is tested byte for byte against `crypto_secretbox`, and like it
wipes the key when the session ends and the per-frame key material after each
frame. The host tests run the plain Rust; on the device, 1319 lengths from 0
to 262221 bytes at odd alignments give the reference's bytes, with changed
tags and frames refused.

One frame in place, encrypt (decrypt is the same):

| frame | `crypto_secretbox` | plain Rust | with the C906 kernels |
| --- | ---: | ---: | ---: |
| 64 bytes | 5.7 us | 4.3 us | 4.4 us |
| 1400 bytes | 56.8 us | 34.6 us | 20.7 us |
| 16 KiB | 625 us (26 MB/s) | 370 us (44 MB/s) | 186 us (88 MB/s) |
| 256 KiB | 10.7 ms | 6.0 ms | 3.0 ms |

In plain Rust, Poly1305 takes 86 us of the 370 (149 us in RustCrypto's) and
Salsa20 the rest: 1.1 us per 64-byte block, about one instruction per cycle
on its 960 round instructions.

On 64-bit Arm (the NanoKVM Pro) whole groups go through
`src/frame_crypto_neon.rs`, the same kernels in NEON intrinsics: Salsa20 in
groups of five blocks, Poly1305 in groups of 64 bytes from four groups on. The
Pro's Cortex-A53 has no instructions for AES or SHA either, so there is no
faster cipher to prefer. On a NanoKVM Pro at 1.2 GHz, MB/s:

| bytes | Salsa20, plain Rust | Salsa20, NEON | Poly1305, plain Rust | Poly1305, NEON |
| --- | ---: | ---: | ---: | ---: |
| 1280 | 195 | 222 | 424 | 572 |
| 16384 | 198 | 227 | 430 | 620 |

Together that is about 135 MB/s and 165 MB/s for a frame of 16 KiB.

For a new package revision, the packaging builder also accepts
`--package-revision N`. Run its ownership stage under `fakeroot`, keep each
output directory separate, and keep the matching source archive with the APK.
