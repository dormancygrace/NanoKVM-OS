# The execution profile of NanoKVM-Server

`server.gcda.tar.xz` holds the counters of one run of the server on a NanoKVM, for the server and the static
libraries linked into it (libwebsockets, libdatachannel, libjpeg-turbo, libspng, live555). `build.sh` gives them to
the compiler (`-fprofile-use`): code that ran is laid out and optimized for speed, code that never ran for size.
Against link-time optimization alone the server comes out about 2.8 MB smaller and holds about 4 MB less memory;
its CPU load under a video stream did not change beyond the spread between runs.

The counters name an object by its path below the build's output directory and a static function by a hash of
its source file's path as the compiler was given it. `build.sh` reaches every tree the compiler reads through
its output directory, the toolchain included, and `relpath-cc.sh` makes those paths relative and names the
compiler's own header directories the same way. The same file then serves every build, wherever the sources, the
output and the toolchain lie.

A function changed after the recording has no counts and is compiled as without a profile; the build does not
fail and does not warn. Record again after a larger change of the video, HTTP or WebRTC code, after a change of
a library version in `platform/sources.lock`, and after a compiler update (GCC refuses counters of another
version).

## What the recorded run did

The server built at `-O2` (a profile serves only the optimization level it was recorded at: GCC drops the counts of
functions whose control flow differs). A NanoKVM PCIe at 2560x1440, 60 Hz; the source showed a moving picture; the
viewer was one browser; the computer behind the NanoKVM was a virtual machine with the NanoKVM's USB devices.

1. Direct, WebRTC, MJPEG and tiled MJPEG, each alone, then Direct and WebRTC together; the RTSP stream.
   These streaming scenarios ran with the device set to H.264 and again to H.265.
2. Direct with keyboard and pointer input while the computer installed a Linux system from an image on the SD card,
   from an HTTPS URL and from a file mounted from the browser; the same three installs again with WebRTC.
3. Control with video and audio together; MCP tools (screenshots, input); the ZeroClaw agent.
4. RustDesk relay and direct sessions through the server's bridge, with audio. The client sent input, but the guest
   did not poll the absolute pointer endpoint and the bridge rejected input during the recording.
5. Requests of the web interface's API and of its page, pasting text.

Not in the run: updates, the terminal, recognition of the screen's text, MCP's virtual media tools. Their code
is compiled for size.

## Recording it again

1. Build the instrumented server: the usual build with `PGO=generate` in the environment of
   `server-cpp/build.sh`. It writes its counters to `/var/tmp/nkos-pgo` on the device when it stops.
2. On the device: `mkdir -p /var/tmp/nkos-pgo`, run this server in place of the installed one (it is about 27 MB;
   `/tmp` is mounted noexec), apply the load above, then stop it with `rc-service nanokvm-app stop`.
3. Pack the directory's contents, without the directory itself, and replace the file here:
   `tar -C /var/tmp/nkos-pgo -cf - . | xz -9 > server.gcda.tar.xz`. Remove the directory and restore the server.
