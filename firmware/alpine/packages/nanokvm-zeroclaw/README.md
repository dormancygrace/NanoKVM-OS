# The ZeroClaw add-on and its execution profile

`APKBUILD` pins ZeroClaw's release archive; `scripts/build-zeroclaw-addon.py` builds the package from it with
the RustDesk add-on's toolchain and code generation, at opt-level 2, and `.github/workflows/zeroclaw.yml`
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

## What the recorded sessions did

The agent ran as the server will run it, `zeroclaw acp` on standard input and output, with the NanoKVM's MCP
tools, against Anthropic's API:

1. Twice: a session with a screenshot and its description, a question about the screen, and a second
   screenshot compared with the first; then a session of two short text turns.
2. The last session loaded again in a new process, with one more turn.
3. A screenshot turn cancelled after two seconds.

Not in the sessions: `kvm_actions` (mouse and keyboard), other providers, errors of the provider. Their code is
compiled for size.

## Recording it again

1. Build the instrumented program: `scripts/build-zeroclaw-addon.py` with `--pgo generate` and the usual
   options. It writes `zeroclaw-pgo-generate` (about 100 MB) to the output directory and makes no package.
2. On the device, as the server runs ZeroClaw: `mkdir -p /var/tmp/nanokvm-zeroclaw-pgo`, run this program in
   place of `/usr/bin/zeroclaw` (it does not fit in `/tmp`), hold the sessions above, and let each process end
   by closing its standard input. Each process writes one counter file of about 18 MB there.
3. Merge the files and replace the one here:
   `llvm-profdata merge --text -o zeroclaw.proftext *.profraw && xz -9 zeroclaw.proftext`, without `--sparse`.
   Remove the directory and the program from the device.
