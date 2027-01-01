# musl's string functions on the Pro

`build-musl.sh` builds the C library of the image, `nanokvm-musl`: the musl
release Alpine ships with Alpine's patches (`platform/musl`), and the files
here. Every dynamically linked program of the image uses it, as it takes the
place of Alpine's `musl`
([package](../../../firmware/alpine/packages/README.md#musl-in-place-of-alpines-musl)).

musl has assembly for AArch64 only for `memcpy` and `memset`; its other string
functions are C, byte by byte or eight bytes at a time. The files here take
them from Arm's [Optimized Routines](https://github.com/ARM-software/optimized-routines)
(`string/aarch64`, MIT, revision pinned in [sources.lock](../sources.lock)),
unchanged. Each wrapper gives the Arm function its musl name. `memmove` uses
Arm's scalar `memcpy.S`, which handles overlapping buffers. All of them need only
Armv8.0 with NEON. The image omits the MTE, SVE and MOPS variants.

`memcpy` and `memset` stay musl's own. On the Pro, copying 1216 bytes took
263 ns with musl and 265 ns with Arm v26.07. Filling 1216 bytes took 145 ns
with musl and 155 ns with Arm v26.07.

The table compares Alpine's musl with the build using Arm v26.07 on a Pro
at 1.2 GHz. Times are in ns per call. These measurements predate the change
to the store order in `memmove` for 97–128 bytes.

| Function | musl, 16 / 48 / 200 / 1216 bytes | Arm |
|---|---|---|
| `memmove`, 48 bytes up | 23 / 26 / 631 / 3653 | 16 / 21 / 55 / 268 |
| `memmove`, 48 bytes down | 23 / 27 / 487 / 2750 | 16 / 22 / 57 / 268 |
| `memcmp` | 73 / 184 / 704 / 4561 | 19 / 35 / 116 / 556 |
| `memchr` | 83 / 116 / 243 / 1091 | 41 / 57 / 121 / 520 |
| `memrchr` | 98 / 220 / 864 / 4691 | 30 / 47 / 139 / 667 |
| `strnlen` | 91 / 125 / 252 / 1099 | 29 / 47 / 138 / 664 |
| `strncmp` | 115 / 303 / 1189 / 7123 | 68 / 108 / 270 / 1343 |
| `strlen` | 43 / 80 / 191 / 934 | 20 / 38 / 97 / 483 |
| `strchr` | 54 / 96 / 239 / 1192 | 32 / 55 / 124 / 556 |
| `strchrnul` | 47 / 82 / 230 / 1186 | 30 / 52 / 119 / 553 |
| `strrchr` | 104 / 268 / 1016 / 5995 | 37 / 65 / 152 / 719 |
| `strcmp` | 68 / 175 / 683 / 4074 | 38 / 65 / 144 / 673 |
| `strcpy` | 49 / 114 / 430 / 2525 | 37 / 61 / 150 / 730 |
| `stpcpy` | 43 / 107 / 425 / 2524 | 37 / 62 / 150 / 730 |

`test-strings.c` checks the built library in the build, under QEMU: every
alignment and lengths up to 300 bytes against bytewise references, with each
buffer next to an inaccessible page. The functions read 16 bytes at a time
past the end of a string; the test shows that they never do so across the end
of its page.
