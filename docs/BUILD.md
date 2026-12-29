# Building NanoKVM OS

`soc/sg2002/llvm/build` builds the complete SD card image of NanoKVM OS with LLVM from this repository and the inputs pinned in `platform/sources.lock` and `soc/sg2002/sources.lock`:

- the C library and compiler runtimes, Linux kernel and modules, U-Boot, `fip.bin` and the boot images;
- the SOPHGO media libraries, the board service, the server and the web UI;
- the [core NanoKVM APKs](../scripts/build-alpine-packages.sh), the Alpine root file system and the image.

Host requirements, the steps, the outputs and how they are checked are described in [platform/README.md](../platform/README.md). The installed OS and optional software are Alpine APKs.

The root Makefile uses the same builder: `make fetch` once, then `make platform`
creates a local test image. After `make clean`, the next build makes only the
[components](../platform/README.md#components) whose inputs changed; `make help` lists the targets. `WORK`, `NK_OUT` and `JOBS`
override the work directory, the output directory and build parallelism.

## Working on one component

The web UI can be developed without the full build. The web UI needs Node.js 26 LTS and pnpm 11 or newer (CI uses pnpm 12); the root `.nvmrc` selects Node 26, so with nvm run `nvm install` and `nvm use` from the repository root:

```sh
cd web && pnpm install --frozen-lockfile && pnpm dev
```

The server (`server-cpp/`, C++23, CMake) links the native libraries, OpenSSL and zlib-ng of the same build: its [components](../platform/README.md#components) `server-libs` (the libraries pinned in `platform/sources.lock`) and `server` (`server-cpp/build.sh`) are built apart, so a change of the server's code compiles only the server. See [UPDATES.md](UPDATES.md) for the native APK update flow.

Everything the server needs to know about a chip is in `soc/<chip>/server/`, and `NKOS_SOC` chooses the chip for `server-cpp/build.sh`. The questions are in [`server-cpp/src/device/soc.hpp`](../server-cpp/src/device/soc.hpp): a chip that leaves one without a default unanswered does not build. A new question gets a default, so that a new chip does not change the files of the others. Common server code asks them instead of checking the CPU, and `scripts/check-chip-names.py` refuses the name of a chip in it. `soc/virtual/server/` answers for a chip without hardware: the server's tests use it, and the server part of a new port starts as a copy of it. The models on each chip are described in [`devices/`](../devices/README.md).

## Dependency maintenance

See [DEPENDENCY-UPDATES.md](DEPENDENCY-UPDATES.md) for automatic dependency PRs, native upstream monitoring and the boundaries of each.

## NanoKVM CPU build policy

The [LLVM builder](../soc/sg2002/llvm/README.md#kernel-profile-a)
uses Clang at `-O2` with ThinLTO and IR profile A for the kernel.

`soc/sg2002/cpu-profile.json` defines the CPU policy for our own C/C++ components.
`scripts/nanokvm_cpu_profile.py` supplies the flags to the native library, board
service, USB audio, server and platform builders. Source-owned userspace uses
`-O2`. Both use C906 scheduling
(`-mtune=thead-c906`). Official Alpine packages and prebuilt
SOPHGO algorithm objects are not recompiled by this policy.

Userspace enables the C906 T-Head extensions and XTheadVector. This permits
supported instructions; it does not promise automatic vectorization or a frame
rate increase. Kernel/modules use the integer ISA and `lp64`,
without compiler-generated floating-point or vector operations. U-Boot uses a
separate integer-only C906 profile with `CONFIG_CC_OPTIMIZE_FOR_SPEED=y`. Kbuild's
architecture-specific optimized routines retain their own context handling.

The MPI Makefile patch mirrors the profile so standalone builds do not fall back
to a different optimization level. Update it alongside the JSON.
Component output directories contain `cpu-profile*.json` with the policy hash,
compiler identity and flags used by the build script. These files describe only
our compiled objects, not the flags originally used for vendor binary objects.

The policy also covers the standalone EDID, board-probe and devmem tools.
`soc/sg2002/llvm/audit` traces every program the build runs and rejects GCC,
G++, GNU `as` and GNU `ld`.
