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

The built library against Alpine's on the Pro at 1.2 GHz, ns per call:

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
