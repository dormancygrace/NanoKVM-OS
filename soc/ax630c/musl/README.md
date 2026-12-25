# musl's string functions on the Pro

`build-musl.sh` builds the C library of the image, `nanokvm-musl`: the musl
release Alpine ships with Alpine's patches (`platform/musl`), and the files
here. Every dynamically linked program of the image uses it, as it takes the
place of Alpine's `musl`
([package](../../../firmware/alpine/packages/README.md#musl-in-place-of-alpines-musl)).

musl has assembly for AArch64 only for `memcpy` and `memset`; its other string
functions are C, byte by byte or eight bytes at a time. The files here take
them from Arm's [Optimized Routines](https://github.com/ARM-software/optimized-routines)
v26.07 (`string/aarch64`, MIT, pinned in [sources.lock](../sources.lock)),
unchanged: each file only gives Arm's function the name of musl's. `memmove` is
Arm's scalar `memcpy.S`, which takes overlapping buffers. All of them need only
Armv8.0 with NEON; the variants for MTE, SVE and MOPS are not used.

`memcpy` and `memset` stay musl's own: on these cores Arm's current ones are
not faster (1216 bytes: 263 and 265 ns, 145 and 155 ns).

Measured on the Pro at 1.2 GHz, ns per call:

| Function | musl, 16 / 200 / 1216 bytes | Arm |
|---|---|---|
| `memmove`, 48 bytes up | 21 / 629 / 3653 | 16 / 55 / 269 |
| `memmove`, 48 bytes down | 21 / 481 / 2745 | 16 / 57 / 268 |
| `memcmp` | 75 / 703 / 4168 | 22 / 103 / 513 |
| `memchr` | 66 / 223 / 1071 | 39 / 124 / 524 |
| `strlen` | 48 / 193 / 935 | 21 / 101 / 484 |
| `strchr` | 64 / 245 / 1198 | 35 / 126 / 560 |
| `strcmp` | 68 / 683 / 4086 | 33 / 141 / 673 |

`test-strings.c` checks the built library in the build, under QEMU: every
alignment and lengths up to 300 bytes against bytewise references, with each
buffer next to an inaccessible page. The functions read 16 bytes at a time
past the end of a string; the test shows that they never do so across the end
of its page.
