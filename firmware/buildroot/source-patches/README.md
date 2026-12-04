# Buildroot platform source patches

Apply the numbered patches in filename order, with zero fuzz, to the Buildroot
archive pinned in `platform/sources.lock`. `platform/build.sh` does this before
configuring `nanokvm_platform_defconfig`.

- `0006-components-refresh.patch`: updates Automake, libtool, patchelf, pkgconf,
  flit-core and util-linux on the platform dependency graph.
- `0009-host-tools-refresh.patch`: builds U-Boot tools 2026.10 from the same
  checksummed Git tag archive as the bootloader.
- `0010-warnings-as-errors.patch`: enables the platform warning policy in the
  target compiler wrapper.

The operating system uses Alpine APK recipes; native MPI json-c is pinned
separately in `firmware/sources.json`.
Host U-Boot tools in this profile use GnuTLS, not host OpenSSL; FIT signature
support is not selected. Do not infer system OpenSSL versions from Buildroot.

Changes invalidate the platform toolchain input fingerprint. Do not relabel
old output as rebuilt: a change here needs a complete platform build and a
test of its output.

Buildroot 2026.11 selects separate libtool support patches for 2.6.0 and
2.6.2. The local refresh adjusts the 2.6.2 patch used by the platform.
