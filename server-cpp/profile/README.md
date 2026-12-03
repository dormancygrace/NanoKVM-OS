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
