# The execution profile of NanoKVM-Server

`server.gcda.tar.xz` holds the counters of the server's programs on a NanoKVM, for the server and the static
libraries linked into it (libwebsockets, libdatachannel, libjpeg-turbo, libspng, live555) and for nkos-torrent and
libtransmission. `build.sh` gives them to
the compiler (`-fprofile-use`): code that ran is laid out and optimized for speed, code that never ran for size.
Against link-time optimization alone the server comes out about 2.8 MB smaller and holds about 4 MB less memory;
its CPU load under a video stream did not change beyond the spread between runs.

The counters name an object by its path below the build's output directory and a static function by a hash of
its source file's path as the compiler was given it. `build.sh` reaches every tree the compiler reads through
its output directory, the toolchain included, and `relpath-cc.sh` makes those paths relative and names the
compiler's own header directories the same way. The same file then serves every build, wherever the sources, the
output and the toolchain lie.

How it is recorded, weighted and checked is the same for all our profiles: `pgo/README.md`. `manifest.json` says
which scenarios this one was recorded from, on which commit and with what weights (`pgo/pgo.py show server`).
Each optimized build writes `profile-fit.json` beside its programs: the functions that lost their counts since
the recording, those whose lines only moved (they keep their counts) and the source files the recording never
ran.

## LLVM

The release builds the server with Clang (`soc/sg2002/llvm/server`), which reads `llvm/server.proftext.xz`: the
counters of the instrumented Clang build at the same level (`llvm_server_optimization` with
`llvm_server_lto`, `soc/sg2002/cpu-profile.json`), in the text form `llvm-profdata` merges, and `llvm/manifest.json`.
Clang names a static function by the full path of its source file below the build's output directory; the
recorder keeps the part below it (`pgo/components/server.py`, `portable_names`) and `build.sh` puts its own
output directory back, so the same file again serves every build. Without the file the LLVM build has no profile.
