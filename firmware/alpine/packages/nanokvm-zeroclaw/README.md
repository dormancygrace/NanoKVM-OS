# The ZeroClaw add-on and its execution profile

`APKBUILD` pins ZeroClaw's release archive; `scripts/build-zeroclaw-addon.py` builds the package from it with
the RustDesk add-on's toolchain and code generation, at opt-level "s" (measured: pgo/README.md), and `.github/workflows/zeroclaw.yml`
publishes it.

`zeroclaw.proftext.xz` holds the counters of ZeroClaw's Rust code from agent sessions on a NanoKVM, in LLVM's
text format. It must keep the functions that never ran, with their zero counts: a function missing from the
profile is optimized as without one and stays among the code that runs, and with a sparse profile
(`--sparse`) the program kept its full memory use. The build turns it into an indexed profile with the toolchain's `llvm-profdata` (rustup's
`llvm-tools` component) and gives it to the compiler (`-C profile-use`): code that ran is laid out and optimized
for speed, code that never ran for size. Against opt-level 2 alone, an agent session (start, a screenshot turn,
a text turn) needs about 14 MB less memory at its peak and 12 % less user CPU, and the program is about 4 MB
smaller.

The counters name a function by its mangled symbol, which carries the hash of its crate and its version. A
function changed after the recording, or a crate of another version, has no counts and is compiled as without a
profile; the build does not fail. Record again after an update of ZeroClaw or of the Rust toolchain.

## The recorded sessions

The agent runs as the server runs it, `zeroclaw acp` on standard input and output, with the NanoKVM's MCP tools,
against the provider configured on the device. The sessions are the scenarios of `pgo/components/zeroclaw.py`,
recorded and weighted as all our profiles are (`pgo/README.md`); `manifest.json` says which ran and with what
weight (`pgo/pgo.py show zeroclaw`). Not in them: `kvm_actions` (mouse and keyboard), other providers, errors of
the provider; their code is compiled for size.

## Recording it again

`pgo/README.md`, "Recording": `scripts/build-zeroclaw-addon.py --pgo generate` (it writes
`zeroclaw-pgo-generate`, about 100 MB, and makes no package), then `pgo/pgo.py record zeroclaw --with agent` on a
device with ZeroClaw configured, and `pgo/pgo.py merge zeroclaw`. The profile must keep the functions that never
ran (the merge writes a dense text profile).
