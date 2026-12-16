# NanoKVM firmware sources

Sources and records that the platform build uses, next to the code in
`soc/sg2002/support/` and the build scripts in `platform/` and `scripts/`. How to build is
in [docs/BUILD.md](../docs/BUILD.md) and [platform/README.md](../platform/README.md).

| Directory | Contents |
|---|---|
| [alpine/](alpine/README.md) | Alpine base: OpenRC services, `/etc` files, compatibility scripts, package lists and signing keys |
| [boards/](boards/README.md) | SG2002 device trees for alpha, beta and PCIe, and the first-boot board detection |
| [buildroot/](buildroot/README.md) | Buildroot external tree: cross toolchain, host tools and initramfs utilities only |
| `cpu/` | Generators of the C906 crypto assembly in the kernel patches, OpenSSL and the RustDesk add-on |
| `crypto/` | OpenSSL patches for the C906 and the SG2002 crypto engine, with their generators and tests |
| `mpi/` | Media library compatibility code and the vendor ISP object list |
| `probes/` | EDID profile generators (`edid120/`) used by the platform build |
| `sensor/` | LT6911 HDMI receiver driver patches |
| `services/` | Serial console and serial bridge services with their tests |
| `sources/` | BusyBox 1.36.1 source, kept for the GPL while v2.0-b4 is supported |
| [toolchain/](toolchain/thead/README.md) | C906 compiler and instruction notes |
| `sources.json` | Kernel, json-c and miniz details that the MPI build and update scripts read; the pins themselves are in `platform/sources.lock` |

## C906 notes

- The C906 implements XTheadVector, the T-Head draft vector extension, not
  RVV 1.0. Code built for standard RVV must not run on it.
- Every NanoKVM-built C/C++ component uses `-mno-fence-tso`: the C906 raises
  SIGILL on `fence.tso`. The flags come from `soc/sg2002/cpu-profile.json`
  through `scripts/nanokvm_cpu_profile.py`, and
  `scripts/audit-kbuild-profile.py` checks the kernel build for it. See the
  CPU profile section of [docs/BUILD.md](../docs/BUILD.md).
