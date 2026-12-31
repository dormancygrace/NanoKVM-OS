# The execution profile of NanoKVM-Server

`llvm/server.proftext.xz` holds the counters of the server's programs on an emulated NanoKVM (`pgo/README.md`,
"Without a device"), for the server and the static libraries linked into it (libwebsockets, libdatachannel,
libjpeg-turbo, libspng, live555) and for nkos-torrent and libtransmission, in the text form `llvm-profdata`
merges. `build.sh` gives them to Clang (`-fprofile-use`): code that ran is laid out and optimized for speed,
code that never ran for size. The counters come from the instrumented build at the same level
(`llvm_server_optimization` with `llvm_server_lto`, `soc/sg2002/cpu-profile.json`); the release builds the
server in `soc/sg2002/llvm/server`.

Clang names a static function by the full path of its source file below the build's output directory. The
recorder keeps the part below it (`pgo/components/server.py`, `portable_names`) and `build.sh` puts its own
output directory back, so the same file serves every build. Without the file the build has no profile.

How it is recorded, weighted and checked is the same for all our profiles: `pgo/README.md`. `llvm/manifest.json`
says which scenarios this one was recorded from, on which commit and with what weights (`pgo/pgo.py show
server`). Each optimized build writes `profile-fit.json` beside its programs: the functions that lost their
counts since the recording.
