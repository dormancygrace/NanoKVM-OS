# NanoKVM firmware sources

Sources and records that the platform build uses, next to the code in
`soc/sg2002/support/` and the build scripts in `platform/` and `scripts/`.
The SG2002-only sources (boards, Buildroot, C906 crypto, media library
helpers, sensor patches, toolchain notes) are in [soc/sg2002](../soc/sg2002/README.md). How to build is
in [docs/BUILD.md](../docs/BUILD.md) and [platform/README.md](../platform/README.md).

| Directory | Contents |
|---|---|
| [alpine/](alpine/README.md) | Alpine base: OpenRC services, `/etc` files, compatibility scripts, package lists and signing keys |
| `probes/` | EDID profile generators (`edid120/`) used by the platform build |
| `services/` | Serial console and serial bridge services with their tests |
| `sources.json` | Kernel, json-c and miniz details that the MPI build and update scripts read; the pins themselves are in `platform/sources.lock` |

## C906 notes

- The C906 implements XTheadVector, the T-Head draft vector extension, not
  RVV 1.0. Code built for standard RVV must not run on it.
- Every NanoKVM-built C/C++ component uses `-mno-fence-tso`: the C906 raises
  SIGILL on `fence.tso`. The flags come from `soc/sg2002/cpu-profile.json`
  through `scripts/nanokvm_cpu_profile.py`, and
  `scripts/audit-kbuild-profile.py` checks the kernel build for it. See the
  CPU profile section of [docs/BUILD.md](../docs/BUILD.md).
