# The execution profile of NanoKVM-Server

`server.gcda.tar.xz` holds the counters of one run of the server on a NanoKVM, for the server and the static
libraries linked into it (libwebsockets, libdatachannel, libjpeg-turbo, libspng, live555). `build.sh` gives them to
the compiler (`-fprofile-use`): code that ran is laid out and optimized for speed, code that never ran for size.
Against link-time optimization alone the server comes out about 2.8 MB smaller and holds about 4 MB less memory;
its CPU load under a video stream did not change beyond the spread between runs.

The counters name an object by its path below the build's output directory and a static function by a hash of
its source file's path as the compiler was given it. `build.sh` reaches every source tree through its output
directory and `relpath-cc.sh` makes those paths relative, so the same file serves every build directory. The
headers of the toolchain keep their full paths: a static function defined in one of them finds its counters only
where the toolchain lies at the path of the recording build.

A function changed after the recording has no counts and is compiled as without a profile; the build does not
fail and does not warn. Record again after a larger change of the video, HTTP or WebRTC code, after a change of
a library version in `platform/sources.lock`, and after a compiler update (GCC refuses counters of another
version).

## What the recorded run did

A NanoKVM PCIe at 2560x1440, 60 Hz, the source showing a full-screen moving picture; one browser as the viewer:

1. Direct H.265, 60 s.
2. WebRTC H.265 together with the MJPEG stream, 60 s.
3. Tiled MJPEG, 40 s.
4. A few requests of the web interface's API and of its page.
5. With the device's codec set to H.264: Direct, 40 s, then WebRTC, 40 s.

Not in the run: RustDesk sessions, the RTSP stream, audio, HID input, virtual media, updates, the terminal.
Their code is compiled for size.

## Recording it again

1. Build the instrumented server: the usual build with `PGO=generate` in the environment of
   `server-cpp/build.sh`. It writes its counters to `/var/tmp/nkos-pgo` on the device when it stops.
2. On the device: `mkdir -p /var/tmp/nkos-pgo`, run this server in place of the installed one (it is about 27 MB;
   `/tmp` is mounted noexec), apply the load above, then stop it with `rc-service nanokvm-app stop`.
3. Pack the directory's contents, without the directory itself, and replace the file here:
   `tar -C /var/tmp/nkos-pgo -cf - . | xz -9 > server.gcda.tar.xz`. Remove the directory and restore the server.
