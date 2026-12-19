# LLVM images for NanoKVM

Run `bash soc/sg2002/llvm/build` from a clean checkout on Linux x86-64. The
builder takes a new output directory and produces an SD image with development
keys. It never installs anything on a device. Keep the output separate from
release builds and component caches. The release and output comparison workflows use the same compiler and
payload builder. For a fresh directory, set WORK and run the following.

```bash
export WORK=/absolute/path/to/new-work
bash soc/sg2002/llvm/fetch "$WORK"
source soc/sg2002/llvm/release
export LLVM_ROOT="$WORK/compiler/LLVM-$LLVM_VERSION-Linux-X64"
export C906_ROOT="$WORK/c906/tool"
export NK_DOWNLOADS="$WORK/downloads" NK_GIT_DOWNLOADS="$WORK/downloads"
export NK_OUT="$WORK/os"
bash soc/sg2002/llvm/build
```

CI uses `bash soc/sg2002/llvm/build --payloads` to stop after the audit and
image component hashes. The release job packages those payloads with
`platform/build.sh -o "$NK_OUT/boardbuild" -u packages rootfs image` and
runs `bash soc/sg2002/llvm/finish`. Only the protected signing job signs for
publication. The stock installer uses the same sysroot and LLVM utilities.
Each workflow builds all components; there is no other compiler path.

## Inputs and manual bootstrap

Use the platform Linux build prerequisites, CMake, Ninja, strace with seccomp
support, QEMU user emulation (thead-c906), depmod, patchelf, unzip, the host
libuuid shared library and the Alpine packaging prerequisites. Enable the same
user namespace and binfmt support used by the platform image builder.

The [release file](release) pins the LLVM version and both archive digests.
Upstream watch reads the selected backend's `build/fetch` as data, verifies
both digests against the LLVM release and proposes the matching pins together.
It also refreshes the compiler identifiers in the SG2002 kernel configuration
from the release tag. The full configuration must still match `olddefconfig`.
A new compiler identity changes the kernel, the musl ELF compiler metadata
and the OpenSSL compiler record. The proposal advances their APK revisions
and keeps the matching kernel modules and release and debug paths in sync.
A backend update with the same compiler identity leaves those revisions alone.
The packaging check still compares the resulting payloads with both published
channels, including exfatprogs, which strips compiler metadata.
If verification fails, it opens a review request without changing the pins.
The build compares the release file with the verified backend before fetching
the SDK, including on a compiler cache hit.

For a manual bootstrap, use the `backend` commit in [fetch](fetch) from
[nanokvm-llvm](https://github.com/dormancygrace/nanokvm-llvm).
In the example, `LLVM_REPO` names that checkout and
`WORK` is an absolute scratch directory outside the source tree. Use paths
without spaces. Start from the NanoKVM OS repository.

```bash
export NK_DOWNLOADS="$WORK/cache/downloads"
export NK_GIT_DOWNLOADS="$WORK/downloads"
source soc/sg2002/llvm/release
export LLVM_ROOT="$WORK/compiler/LLVM-$LLVM_VERSION-Linux-X64"
export C906_ROOT="$WORK/c906/tool"
export NK_OUT="$WORK/llvm-image"

python3 soc/sg2002/llvm/llvm_release.py "$LLVM_REPO/build/fetch" | diff -u soc/sg2002/llvm/release - || exit 1
bash "$LLVM_REPO/build/fetch" "$WORK/compiler"
mkdir -p "$NK_DOWNLOADS"
cp -n "$WORK/compiler/llvm-project-$LLVM_VERSION.src.tar.xz" "$NK_DOWNLOADS/"
bash "$LLVM_REPO/build/build" "$LLVM_ROOT" "$NK_DOWNLOADS/llvm-project-$LLVM_VERSION.src.tar.xz" "$WORK/c906"
bash "$LLVM_REPO/build/check" "$C906_ROOT"
bash platform/build.sh -o "$WORK" fetch
```

Populate the archive cache before building. The existing platform download
cache can be used directly. Required paths under `NK_DOWNLOADS` are

```text
llvm-project-$LLVM_VERSION.src.tar.xz
buildroot-2026.11.tar.xz
busybox-1.38.0.tar.bz2
musl-1.2.6.tar.gz
opus-1.6.1.tar.gz
buildroot/musl-compat-headers/queue.h
buildroot/f2fs-tools/f2fs-tools-1.16.0.tar.gz
buildroot/util-linux/util-linux-2.42.3.tar.xz
```

The builder extracts compatibility headers and package patches from Buildroot.
No Buildroot compiler or target sysroot is required. Web and Alpine package
managers still use their normal repositories and caches.

```bash
bash soc/sg2002/llvm/build
cd "$NK_OUT/boardbuild/release/image"
sha256sum -c SHA256SUMS
```

The debug kernel (`platform/README.md`) is the same build with `NANOKVM_KERNEL_PROFILE=debug` in a new `NK_OUT`;
its image is `SD-NanoKVM-OS-VERSION-debug.img.zip`, signed with the test keys.

```bash
NANOKVM_KERNEL_PROFILE=debug bash soc/sg2002/llvm/build
```

## Kernel profile A

The release builder uses the pinned Clang at `-O2`, ThinLTO with LLD at
`--lto-O2` and the checked-in IR profile for Linux 7.3.9 r1. The Clang
configuration (`soc/sg2002/kernel/config`) also disables `COMPAT_BRK`. Function
alignment is left to the compiler.

A was collected with nanokvm-llvm `5cf5ebd2`. The earlier compiler pin
`c787703b` added the packed XTheadVector changes of PRs 44–50 and the C and
C++ intrinsics of PRs 52–63. The release compiles with `-fno-vectorize`, so
the packed changes reach only loops that request vectorization themselves.
The same sources built with `05f10eab` and `c787703b` give the same
instruction sequences in all release payloads and the kernel, and neither
build reports a profile warning; only addresses and the module hashes in
ThinLTO's `.llvm.` names differ, because the build paths differ. Repeat
this comparison before the next pin change.

The Linux 7.3.9 refresh of A used NanoKVM Cube with an active H.265
viewer at 60 fps throughout. The target shares of the counter sum are
46% video, 20% kernel microbenchmarks, 18% bidirectional Ethernet, 8%
HTTPS and 8% LZ4 zram. Ethernet replaces the PCIe Wi-Fi segment of the
previous training run. Training used the 7.3.9 sources before removal of
the Realtek module and a ThinLTO kernel with build ID
`2b6f92c45b19b849c4976f66ad328027b859bfff`. The profile covers only the
built-in objects selected by `kernel-pgo.patch`.

Collect separate before/after deltas from the instrumented kernel with
`-fprofile-generate -fprofile-update=atomic -mllvm -disable-vp` and
`-mllvm -enable-name-compression=false` instead of profile use. Retain
ThinLTO and match the IR generation flags. Reject negative deltas, empty
segments and dumps with a different build ID or counter layout. For
each segment with count sum S and target percentage P, multiply the
counters by round(30 × max(S/P) × P/S) before summing across segments.
The maximum is taken over all five segments.

Modules, boot firmware and the server do not consume it.

`kernel-a.proftext.xz` contains LLVM's text representation in training
record order. File-local names use `@KERNEL@/` for the source root.
`kernel-profile.py` verifies the archive, substitutes the absolute kernel
source directory and indexes the records with the pinned llvm-profdata.
This keeps local functions matched when CI uses a different output path.
The indexed file is build-local. Inspect it after the Linux step with

```bash
"$LLVM_ROOT/bin/llvm-profdata" show "$NK_OUT/boardbuild/kernel/build/kernel.profdata"
```

Profile A has 21,137 indexed functions and 199,088 blocks. When changing
the kernel or compiler, inspect the Linux build log for control-flow hash
mismatches and discarded counts. Refresh the profile with matching IR
instrumentation, preserve the file-local prefix convention and update the
archive digest in the converter together.

## Boot firmware

The C906 port builds OpenSBI with `-Os` and full LTO for C code. Assembly
keeps its original flags. The manifest checks that the RX and RW regions
still fit the 128 KiB and 64 KiB PMP allocations. Plain `-Os` with this
Clang version needs a larger RX region. U-Boot uses `-O2` without LTO.
The build checks that the appended device tree starts at `_end` and
rejects RISC-V ALIGN relocations in kernel modules.

## What is checked

* Verify platform source pins, bootstrap a musl sysroot with compiler-rt,
  libc++, libc++abi and libunwind, and use Clang, its assembler and LLD.
* Compare the kernel configuration with the reviewed Clang delta, check
  module dependencies, verify FIP and build all five FIT variants.
* Fail on warning diagnostics in the payload stage logs and the separate
  firmware, module, tool, server dependency and TPU build logs. The audit
  reports the file, line and original diagnostic. Configure probe transcripts
  and upstream test fixtures are not build output. Only the web UI stage
  treats pnpm's tarball speed notice as informational. The notice remains
  in the log. Other warnings and ignored make errors fail the build.
* Trace build stages through payload assembly. Reject successful launches
  of GCC, G++, generic compiler wrappers, GNU as and plain ld. Check the
  RISC-V payload ELFs for unwanted shared compiler runtimes. Read
  `tool-audit.txt`, `elf-audit.txt` and `toolchain.sha256` in `NK_OUT`.
* Package with abuild in a separate user namespace. Verify the builder's
  installed package list, the server loader dependencies under QEMU, image
  hashes and ZIP integrity. The host, prebuilt firmware and third-party
  Alpine packages are outside the compiler audit. Alpine NUT pulls in
  libstdc++ and libgcc for UPS support.

Clang compiles the vector paths written with the XTheadVector intrinsics of
nanokvm-llvm (`riscv_vector.h`): the server, the OCR helper and OpenSSL's
ML-KEM. The release still disables compiler vectorization. Where
instructions written out in inline assembly measured faster on the SG2002
than the intrinsics, Clang builds those instead: SRTP's four-lane SHA-1
and OCR argmax and row sampling. WebSocket unmasking uses the intrinsics
with both compilers, which give the same loop.

For namespace-owned output, run the following from the repository before
discarding the build directory.

```bash
bash platform/build.sh -d -o "$NK_OUT/boardbuild" clean
```
