# The ZeroClaw add-on and its execution profile

`APKBUILD` pins ZeroClaw's release archive; `scripts/build-zeroclaw-addon.py` builds the package from it with
the RustDesk add-on's toolchain and code generation, at opt-level "s" (measured: pgo/README.md), and `.github/workflows/zeroclaw.yml`
publishes it. The packages of all chips are built from this recipe (`--chip`) with this one profile. The names
of the functions also carry the target, so the build for another chip than the SG2002 always renames them and
compiles twice.

`zeroclaw.proftext.xz` holds the counters of ZeroClaw's Rust code from agent sessions on a NanoKVM, in LLVM's
text format. It must keep the functions that never ran, with their zero counts: a function missing from the
profile is optimized as without one and stays among the code that runs, and with a sparse profile
(`--sparse`) the program kept its full memory use. The build turns it into an indexed profile with the toolchain's `llvm-profdata` (rustup's
`llvm-tools` component) and gives it to the compiler (`-C profile-use`): code that ran is laid out and optimized
for speed, code that never ran for size. Against opt-level 2 alone, an agent session (start, a screenshot turn,
a text turn) needs about 14 MB less memory at its peak and 12 % less user CPU, and the program is about 4 MB
smaller.

The counters name a function by its mangled symbol, which carries the hash of its crate's version and of the
versions of the crates it depends on: an update of one crate renames the functions of every crate above it. The
build counts the functions LLVM finds no counters for (Cargo builds registry crates with `--cap-lints allow`,
which silences those warnings: a wrapper around rustc caps them at warn instead). When there are some, it renames
the profile's records of the same functions under their old names (`scripts/rust_profile_rename.py`, as for
RustDesk: `addons/rustdesk/pgo/README.md`), writes the renamed profile to `work/zeroclaw-dist/zeroclaw.renamed.proftext.xz`
and builds again with it; commit that file here to build once. `source.json` in the package (`execution_profile`)
says what was renamed and what still has no counts. A function changed after the recording has no counts either
and is compiled as without a profile; with more than a tenth of the profile's functions without counts or changed,
the build fails. For another chip than the SG2002 the limit is a fifth: it has functions that the recording cannot
have (about 9,000 for the Pro with the compiler of the recording), and the SG2002's build finds a profile that is
out of date. Record again after an update of ZeroClaw itself or of the Rust toolchain.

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
