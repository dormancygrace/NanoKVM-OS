# Hot kernel text

The kernel places the code of its frequent paths together at the start of
`.text`, in a fixed order, instead of where the link order happens to put
it. Kernel patch `0088` and the list `platform/kernel/hot-text.lds`.

## Why

The C906 L1 instruction cache is 32 KiB: two ways of 16 KiB with 64-byte
lines. The code of a system call, a wakeup or a context switch is spread over
the 7 MB of kernel text, and its lines share cache sets and evict each other.
Which ones collide depends on everything linked before them, so any change
anywhere in the kernel moved its hot paths by tens of percent:

- 4 KiB of padding in `init/main.c`: `stat()` 6 % faster.
- `-mbranch-cost=1` left the instruction counts unchanged but doubled the
  I-cache misses of a pipe round trip (114 to 216 per round trip, 46 % more
  time) and cut those of `stat()` from 10 to 3 (18–28 % less time).

With the hot code in a fixed order, its placement no longer depends on the
rest of the kernel: after the same 4 KiB padding none of the listed functions,
nor the entry code before them, moved.

## Layout

At the start of `.text` (`arch/riscv/kernel/vmlinux.lds.S`):

1. the exception entry (`.irqentry.text`: `handle_exception`,
   `ret_from_exception`, `__switch_to`) and the noinstr text (system call and
   interrupt entry);
2. the scheduler core: `kernel/sched/core.o`'s `.sched.text` (`__schedule`,
   `schedule`), then the rest of `.sched.text`, which keeps its bounds;
3. the listed functions, starting at a fixed offset in the I-cache way
   (0x780): the functions shared by the system-call paths, then each path's own
   functions (pipe, read, write, stat, open, getppid, page fault, Ethernet and
   Wi-Fi send and receive), so that a path is the shared block plus one run.
   The shared block and the pipe path have a spare line after each function.
   The paths' own runs lie two lines lower in the cache than the shared block
   (a gap of one way less two lines between them);
4. a slot of one I-cache way (16 KiB) for the functions of `stat()` of a
   missing name (the slow lookup and the negative dentry), at a measured
   offset in the slot. Being a whole way, the slot leaves the cache sets of the
   code after it unchanged.

The start of the list does not follow the code before it. It used to begin on
the line after the scheduler core; Linux 7.3.6 made `schedule()` 18 bytes
longer, the core ended 20 bytes later, and the whole list moved by one line
against the exception entry. Moving it back by that line made a pipe round
trip 11 % slower (100 instead of 88 I-cache misses): the best place had moved
with the scheduler code. The offset is measured, with the gap and the slot
offset, against the list where the scheduler core put it: times from pathbench
(three-character names) and page faults on the release kernels, cycles and
I-cache misses per call on the same configuration with the counting module.
The gap costs 16 KiB of kernel text; with the fixed data offsets after it,
the kernel takes 32 KiB more memory.

| Path | List after the scheduler core | Fixed list start |
|---|---|---|
| `open()`+`close()`, depth 1 / 4 / 8 | 6.50–6.57 / 6.92–7.00 / 7.89–8.10 µs | 5.56–5.59 / 6.24–6.33 / 7.17–7.32 µs |
| `stat()` of a missing name | 6.49–6.58 µs | 5.41–5.44 µs |
| `stat()`, depth 1 / 4 / 8 | 3.33–3.37 / 4.04–4.06 / 4.97–5.08 µs | 3.32–3.35 / 3.99–4.01 / 4.94–5.00 µs |
| page fault (anonymous, first touch) | 18.0–18.1 µs | 18.0–18.1 µs |
| pipe round trip (cycles, I-cache misses) | 28.2–29.1 k, 85–89 | 28.2–29.2 k, 88 |
| `open()` depth 4 (I-cache misses) | 9.3–10.6 | 2.6–3.4 |

A pipe round trip still takes about 7 more I-cache misses than with Linux
7.3.4 (81) for the same number of instructions; the difference is in the
context switch (a `sched_yield()` round trip: 19 against 22–23). Other starts
of the list (two lines lower to two lines higher), the earlier list
offsets, the open run alone two lines higher and the runs after the shared
block one line either way were all slower for the pipe.

Each listed function starts at a fixed offset from the first one
(`. = MAX(., __hot_list + OFFSET);`, written by `scripts/kernel-hot-text/pin.py`
from a measured kernel). The order alone does not hold the layout: when a call
becomes short enough for linker relaxation, the function shrinks and every one
after it moves by a line, and the measured placement of every later path with
it. With the offsets, a shorter function leaves a gap; a longer one pushes the next one,
and the layout needs measuring again. All of the hot text is kept (`KEEP`)
when the linker discards unreferenced code, for the same reason: three
functions of the noinstr text that nothing calls moved the list by five
lines, and `open()` became 25 % slower.

Every built-in function is compiled into its own section and starts on a
64-byte line. The line alignment comes from the linker script (`SUBALIGN(64)`)
instead of `-falign-functions=64`: with relaxation, GCC's per-function
`.align` leaves its NOPs at the start of each function section (ld does not
remove them there), which made the image 700 KiB larger. Modules keep
`-falign-functions=64` from the CPU profile. The image is 33 KiB smaller than
before.

## Data

The C906 D-cache is 64 KiB, four ways of 16 KiB. The system call and network
paths read the system call table, the file, socket and protocol operations,
`init_net` and the hash tables on every call, so the cache sets of the data
matter as much as those of the code. Patch `0089` fixes them:

- The read-only data starts at offset 0x0000 in the way, the tables after the
  kallsyms tables in `.rodata` at 0x0380, and `.bss` at 0x1000: the offsets
  of the measured kernel. Without them the read-only data moves with the size
  of the init sections, the operation tables with the number of functions
  (kallsyms), and `.bss` with everything before it.
- `.data` starts with `init_thread_union`, aligned to 16 KiB, and needs no
  offset.
- The data, read-only data and bss of every linked object are kept when
  unreferenced sections are discarded, so nothing inside them moves either.

What moving them cost, with the code at its offsets: trimmed exports moved the
read-only data 12 KiB and a `stat()` call went from 0.1 to 2.9 D-cache read
misses; the data of discarded objects moved `init_net` and `tcp_hashinfo` by
4 KiB and Ethernet TCP send had 5 % more I-cache, 10 % more D-cache and 15 %
more jTLB misses. With `.data` and `.bss` back in place but the read-only data
still elsewhere, `open()` went from 0.1 to 4.3 D-cache read misses: what
counts is where the data lies against each other, not one section alone.

## Unused code and exports

The kernel is linked with `--gc-sections` (`CONFIG_LD_DEAD_CODE_DATA_ELIMINATION`)
and exports only the symbols its modules use (`CONFIG_TRIM_UNUSED_KSYMS`). The
out-of-tree modules are built after the kernel, so the exports they import are
listed in `platform/kernel/ksyms-keep.txt` (`scripts/kernel-ksyms/generate.sh`);
a module that needs one missing from the list fails its modpost. The code is
compiled without `-fdata-sections` (patch `0090`): with it GCC 16 generates
different code for functions that address static data, and even with every hot
function at its offset a pipe round trip took 17 % more cycles (I-cache misses
81 to 99). The kernel image is 10.75 MB → 9.37 MB (the boot image 7.25 → 6.72 MB)
and the system has 884 KB more memory (MemTotal).

The same paths, release kernel, against `main` (pathbench, three passes per
boot; cycles and I-cache misses per call from the C906 PMU):

| Path | main | unused code discarded |
| --- | ---: | ---: |
| `stat()`, 1 / 4 / 8 path components | 3.31 / 4.01 / 4.99 µs | 3.34 / 4.07 / 5.01 µs |
| `open()` + `close()`, 1 / 4 / 8 components | 6.55 / 7.41 / 8.31 µs | 6.47 / 7.50 / 8.42 µs |
| `stat()` of a missing name | 5.85 µs | 5.89 µs |
| pipe round trip | 28,700 cycles, 81 I-misses | 29,900 cycles, 89 I-misses |

The pipe round trip of `main` itself took 28,700–31,100 cycles over three
boots. Ethernet TCP send and UDP receive (100 Mbit/s, C906 counters over the
whole transfer) have the same I-cache, D-cache and jTLB misses as `main`.

Without the offsets and the slot, the same discarding made `stat()` 12–50 %
and `open()` 11–25 % slower.

## Effect

Release kernel, NanoKVM PCIe, the same image booted twice, against `main`
booted three times (time per call; CPU counters from the C906 PMU):

| Path | main | hot text | I-cache misses per call |
| --- | ---: | ---: | --- |
| pipe round trip between two processes | 34.2 µs | 27.3 µs (−20 %) | 116 → 93 |
| `stat()`, 1 / 4 / 8 path components | 6.0 / 6.7 / 7.6 µs | 3.3 / 4.0 / 4.9 µs (−44 / −40 / −35 %) | 13 → 0.6 |
| `open()` + `close()`, 1 / 4 / 8 components | 9.3 / 9.5 / 10.5 µs | 6.5 / 7.3 / 8.3 µs (−30 / −23 / −21 %) | 27 → 12 |
| `stat()` of a missing name | 8.3 µs | 5.9 µs (−29 %) | |
| `getppid()` | 0.42 µs | 0.40 µs (−6 %) | 0 |
| anonymous page fault | 20.9 µs | 20.2 µs (−4 %) | |
| fork + wait | 587 µs | 577 µs (−2 %) | |

Instruction counts are unchanged; the time comes from I-cache misses (about
180 ns each).

Whole workloads, four boots of each kernel alternated (results beyond the
spread between the boots of the same kernel):

| Workload | main | hot text |
| --- | ---: | ---: |
| WireGuard between two network namespaces on the device, TCP | 78.0 Mbit/s | 81.8 Mbit/s (+5 %) |
| the same at 20 Mbit/s, CPU per MB | 163 ms | 157 ms (−3.5 %) |
| Ethernet receive at 40 Mbit/s, CPU per MB | 36.0 ms | 32.2 ms (−10 %) |
| zram read | 106 MB/s | 108 MB/s (+2 %) |

Within the spread, no change: TCP over Ethernet at line rate (94.9 Mbit/s;
CPU per MB +3 %, spread 6 %), WireGuard to the PC over the product's tunnel,
the web UI's cold load, SSH backup and upload (upload +5 %, spread 7 %),
Wi-Fi, SD card and filesystem tests.

The H.264 stream to a browser over Wi-Fi, with the same deterministic
animation on the captured screen for every boot (60 fps, 2.63 MB/s), three
boots each: 33.5 % CPU on main, 33.8 % with the hot text; the server process
used 116.5 and 118 ms per MB (+1.3 %). Its own kernel paths are not in the
list: appending them moved the earlier functions through linker relaxation
(shorter calls) and cost the pipe, open and fork paths far more than the
1.6 % it saved on the stream.

## Re-pinned after the CLINT timer and huge pages

The S-mode CLINT timer (patch `0093`) made the timer functions in the list longer, and transparent huge pages
(`CONFIG_TRANSPARENT_HUGEPAGE`) made the memory functions of the write and page-fault paths longer. Each pushed
the functions after it: of the 396 pinned entries only 113 stayed at their offsets, the end of the list moved by
up to 3 KiB, and two entries (`shmem_get_folio_gfp.isra.0`, `free_one_page.constprop.1`) matched nothing any more
because GCC named those functions differently. The list was then pinned again to the layout the kernel had (those two
entries removed: the functions lie outside the list in the measured kernel); the pinned kernel is byte-identical to
it.

That layout was measured against the kernels before both changes and with the timer alone, each booted twice on
the same device (pathbench and a pipe/page-fault bench, three passes per boot, ranges over all six):

| Path | before both | timer only | timer + huge pages (pinned now) |
| --- | ---: | ---: | ---: |
| pipe round trip | 29.0–30.4 µs | 28.5–31.0 µs | 23.0–24.7 µs |
| `open()`+`close()`, 1 / 4 / 8 components | 5.90–6.03 / 6.63–6.82 / 7.53–7.63 µs | 5.89–6.00 / 6.58–6.73 / 7.57–7.71 µs | 5.50–5.71 / 6.26–6.44 / 7.13–7.29 µs |
| `stat()` of a missing name | 5.74–5.88 µs | 6.41–6.62 µs | 5.30–5.34 µs |
| `stat()`, 1 / 4 / 8 components | 3.46–3.53 / 4.17–4.27 / 5.09–5.15 µs | 3.43–3.46 / 4.14–4.24 / 5.10–5.15 µs | 3.46–3.51 / 4.14–4.21 / 5.08–5.22 µs |
| anonymous page fault | 18.5–18.8 µs | 18.4–18.6 µs | 20.8–21.0 µs |

The page fault is the one path that got slower. A kernel with the same list and without transparent huge pages
keeps every pinned function at its offset (the memory functions are shorter again, so the space before each pin
grows). Booted four times in turn with the kernel above, it takes 18.6–18.9 µs per page fault against
20.8–20.9 µs, and a pipe round trip of 22.4–26.3 µs (mean 24.7) against 21.5–24.9 µs (mean 23.5); `open()` and
`stat()` stay within the ranges above. Turning huge pages off at run time (`never`) on the kernel above leaves the
fault at 20.8–20.9 µs: the cost is in the code built in. The kernel is built without transparent huge pages,
trading about 1.2 µs per pipe round trip for 2 µs per page fault; the web server's CPU for new TLS connections and
for downloads is the same with both.

## Functions that outgrew their place (Linux 7.3.7)

Linux 7.3.7 made seven functions of the receive path longer than the space before the next pin:
`gro_receive_skb` (+28 bytes), `dev_gro_receive` (+358), `kfree_skb_partial` (+114),
`napi_skb_free_stolen_head` (+18), `tcp_queue_rcv` (+48), `tcp_data_queue` (+40) and `tcp_try_rmem_schedule`
(+90). Each pushed the functions after it: 113 of the 395 pinned functions moved by 64 to 832 bytes, and with the
end of the list the slot of `stat()` of a missing name and all the code after it.

Those seven functions now lie in the slot, after the functions of the missing-name lookup: the slot had 10.7 KiB
free and they take 10.3 KiB. Every other pinned function stays at its offset, the slot and the code after it keep
their cache sets, and the kernel takes no more memory. Only the seven functions have new cache sets.

Linux 7.3.6 of the previous release and 7.3.7 with this layout were each booted five times in turn, 7.3.7 with
the list unchanged twice (pathbench and the pipe/page-fault bench, three passes per boot; cycles and I-cache
misses per call from the C906 PMU on two boots of each; ranges over all passes):

| Path | 7.3.6 | 7.3.7, list unchanged | 7.3.7, this layout |
| --- | ---: | ---: | ---: |
| `stat()` of a missing name | 5.23–5.34 µs | 6.29–6.36 µs | 5.23–5.39 µs (one pass of 15: 6.12) |
| `stat()`, 1 / 4 / 8 components | 3.41–3.54 / 4.12–4.27 / 5.07–5.16 µs | 3.42–3.47 / 4.12–4.19 / 5.07–5.12 µs | 3.43–3.51 / 4.13–4.23 / 5.05–5.18 µs |
| pipe round trip | 23.2–25.1 µs | 24.4–27.5 µs | 24.5–27.4 µs |
| pipe round trip, I-cache misses | 71–91 | 79–100 | 78–102 |
| anonymous page fault | 18.4–18.6 µs | 18.5–18.6 µs | 18.4–18.8 µs |

With the list unchanged the slot moved, and `stat()` of a missing name took 19 % longer in every pass; with the
seven functions in the slot it is back. `open()`+`close()` varied by up to 0.3 µs from boot to boot with each
kernel (and up to 0.8 µs in single passes) and showed no difference beyond that.

A pipe round trip costs about 1 µs more on 7.3.7 with either list, with the same number of instructions. The
scheduler functions on that path did not move, but 7.3.7 changed them: the I/O-wait accounting moved into the
wakeup (`kernel/sched/core.c`), and `__schedule`, `try_to_wake_up` and the load-average functions became 10 to
68 bytes longer in place. Their placement has not been measured again for 7.3.7.

TCP receive, TCP send and UDP receive over Wi-Fi at 20 Mbit/s had the same C906 counters with all three kernels,
within the spread between runs. That path runs `tcp_queue_rcv`, `tcp_data_queue` and `tcp_try_rmem_schedule`
thousands of times per second but the GRO functions rarely; Ethernet receive, which runs `dev_gro_receive` and
`gro_receive_skb` for every packet, was not measured.

## The list start for Linux 7.3.7

Linux 7.3.7 changed scheduler functions on the pipe and context-switch paths in place: `try_to_wake_up` is
68 bytes longer from its ninth line on, `__schedule` 10 bytes from its fourth, and the load-average functions
differ from their first instruction. With the list where it was (0x740 in the I-cache way), a pipe round trip
took about 2 µs longer than with Linux 7.3.6, and a context switch between two processes calling `sched_yield()`
had 14.5 I-cache misses instead of 10.1. As after Linux 7.3.6, the best start of the list moved with the
scheduler code: it now begins one line later, at 0x780, and the code before it is unchanged.

Release kernels, the previous Linux 7.3.6 and 7.3.7 with each list start, booted in turn (pathbench and the
pipe/page-fault bench; cycles and I-cache misses per context switch from the C906 PMU, the `sched_yield()`
partner yielding throughout; ranges over the boots: 7.3.6 three, 0x740 and 0x780 two, 0x700 and 0x7c0 one):

| Path | 7.3.6 | 0x700 | 0x740 | 0x780 (now) | 0x7c0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| pipe round trip | 22.8–25.2 µs | 24.4–25.0 µs | 25.5–25.8 µs | 23.3–23.9 µs | 26.4 µs |
| `open()`+`close()`, 1 / 4 / 8 components | 5.5–6.3 / 6.3–6.9 / 7.1–7.9 µs | 6.8–7.6 / 7.7–8.5 / 8.6–9.4 µs | 5.4–6.5 / 6.1–7.3 / 7.1–8.3 µs | 4.9–5.0 / 5.6–5.7 / 6.5–7.3 µs | 5.5 / 6.3 / 7.2 µs |
| `stat()` of a missing name | 5.23–5.28 µs | 5.72–5.76 µs | 5.22–5.30 µs | 5.31–5.35 µs | 5.24 µs |
| anonymous page fault | 18.4–18.5 µs | 18.2–18.3 µs | 18.5–18.6 µs | 18.3–18.4 µs | 18.4 µs |
| `sched_yield()` switch, I-cache misses | 10.1 | 9.6 | 14.5 | 12.6–12.9 | 8.9 |

`stat()` with names of 1, 4 and 8 components stayed within 0.05 µs. At 0x780 a pipe round trip is back at its
7.3.6 time and `open()` is 10 % faster, for 0.08 µs more in `stat()` of a missing name. Pinning
`try_to_wake_up` one line earlier instead, so that its moved tail returns to its old cache sets, made a pipe
round trip 2 µs slower still.

Network over Wi-Fi at 20 Mbit/s with the list at 0x780 against 7.3.6, two boots each, two runs per boot (C906
counters over each run of about 37 MB): TCP receive, TCP send and UDP receive took the same CPU time per MB
within the spread. TCP receive had 1 % more I-cache misses (21.9–22.2 against 21.7–21.9 million per run), TCP
send and UDP receive the same within the spread. Ethernet receive, which runs the relocated GRO functions for every
packet, is not measured.

## Changing the list

The list is measured, not derived: a pipe round trip moved by 15 % when a few
functions of the spaced part changed. To make a new one for another kernel
version:

1. Build and boot the debug kernel (`NANOKVM_KERNEL_PROFILE=debug`; it has the
   function profiler).
2. On the device, with `scripts/kernel-hot-text/paths.c` built statically:
   `profile.sh /path/to/paths OUTDIR` for the system-call paths, and
   `profile.sh - OUTDIR idle 22` with nothing running, then
   `profile.sh - OUTDIR ethtx 22` (and `ethrx`, `wifitx`, `wifirx`) while a PC
   sends or receives 12 MiB over that link.
3. On the build host, with a release kernel build that has patch 0088:
   `scripts/kernel-hot-text/generate.py --kbuild BUILD/kernel/build
   --profiles OUTDIR --cross PREFIX --out platform/kernel/hot-text.lds`.
4. Boot the release kernel with the new list and compare the paths above with
   the old list (the I-cache miss counts need the PMU events of the debug
   kernel or a counting module) before committing it.
5. Pin the measured layout: `scripts/kernel-hot-text/pin.py --kbuild
   BUILD/kernel/build --cross PREFIX --list platform/kernel/hot-text.lds --out
   platform/kernel/hot-text.lds`, with the build of the kernel that was measured.
   Keep the slot at the end of the old list.

Names the kernel no longer has match nothing and are ignored.

A release build checks that every pinned function starts at its offset
(`scripts/kernel-hot-text/check.py`) and stops otherwise, naming the functions that
moved. After a kernel update this is usually a function that grew past the next pin,
which pushes every function after it. `scripts/kernel-hot-text/relocate.py --kbuild
BUILD/kernel/build --cross PREFIX --list platform/kernel/hot-text.lds --out
platform/kernel/hot-text.lds`, with that build, moves such functions into the free
space of the missing-name slot, so every other function keeps its offset and only the
moved ones get new cache sets. Rebuild, and compare the paths of the moved functions
with the previous kernel on the device before committing. A pinned name the kernel no
longer has (GCC names some functions after an optimization, such as `.isra.0`) also
stops the build: give the entry the function's new name, or remove it.

## Refining a pinned list with ordered traces

The profiles used by `generate.py` give the initial grouping. To choose a
move within a checked layout, preserve the order of instruction
fetches. In one two-way set, repeating A B C A B C misses six times per
period under LRU. A A B B C C misses three times with the same counts.

Give `replay.py` one file per workload, one hexadecimal virtual address
from the linked release `vmlinux` per line, in execution order. Undo any
runtime slide first. Include repetitions, calls, returns and interleaved
work in the order observed on the core. Use equal operation counts where
possible. A histogram or a list of sampled hot PCs loses reuse distances.

An alternative input is an ordered trace from a separate diagnostic build.
For GCC `-fsanitize-coverage=trace-pc`, record the return address of each
hook minus the running kernel's `_stext` as a little-endian u32. Exclude
the recorder from instrumentation, start after warmup and reject buffer
overflow. Keep the matching instrumented ELF. The release image needs no
hooks. For example, with separate files for TCP, UDP and pipe:

```sh
tools=scripts/kernel-hot-text
"$tools/project.py" --debug "$DIAG" --kbuild "$RELEASE" --cross "$CROSS" \
    --out traces tcp.pc udp.pc pipe.pc
"$tools/replay.py" --kbuild "$RELEASE" --cross "$CROSS" \
    --list platform/kernel/hot-text.lds --after skb_release_data \
    traces/tcp.pc.hex traces/udp.pc.hex traces/pipe.pc.hex \
    --variant traces/tcp.pc.one traces/udp.pc.one traces/pipe.pc.one > moves.csv
```

`project.py` matches unique function names, subtracts the hook calls and
scales offsets to the release function size. It maps the first site to the
entry. The `.one` projection uses one address per site. The `.hex` projection
also follows sequential lines up to the next site or 128 bytes. Both are
estimates. Compilers can change block order, and uninstrumented assembly,
speculative fetches and intervening user code can all affect eviction.

`replay.py` models 256 sets of two 64-byte lines with LRU replacement.
It warms each set with one pass, then counts misses on the next. For each
line-aligned function that fits in one way, it removes the original lines
and merges their accesses into the candidate sets in time order. The
destination is a free interval between consecutive pins. Check that the
gap has no other use before moving code. The tool leaves the list intact.

CSV deltas are misses over the whole trace relative to the existing list.
Sort priority is the largest increase on any trace (zero if none), then
the least favorable sum across workloads among the supplied projections.
Negative deltas mean fewer misses. Long traces weigh more in the sum.
Recompute after each move because the effects interact. Relink, check all
pins and compare symbols. Measure cycles, I-cache misses and fetch stalls
on uninstrumented kernels, including open/close and pipe under memory
pressure. A zero delta on a partially traced path gives no timing guarantee.

### Assembly and kernel transitions

A diagnostic recorder can interleave ordinary trace-pc offsets with
little-endian u32 markers. Set bit 31 for a marker and put its ID in the
remaining bits. Use a single ordered buffer for both event types. Record
entry once the trap frame is saved, distinguish user and kernel origins,
and record the return before restoring registers. Place separate markers
on each side of a call so the callee's events stay between them. Record
loop visits individually. Neither the recorder nor the marker sites are
part of the release image.

Pass `--paths scripts/kernel-hot-text/c906-r7.paths` to `project.py` for
the corresponding r7 event IDs. The file starts with the release ELF build
ID, then one range per line: decimal ID, unique symbol, hexadecimal byte
offset and exclusive end offset. Multiple ranges for one ID run in file
order. For example, the user ecall skips the kernel-only stack setup in
`handle_exception`. Both projections preserve every line of the specified
ranges. An unknown marker, mismatched build ID or out-of-bounds range
stops projection. Recheck the ranges against disassembly when changing
kernel builds. Keep the diagnostic hooks consistent with the ID table.

The ranges describe ordinary paths. They omit variable parts of indirect
store loops, exceptional fixups and some C helpers. The switch and return
markers preserve ordering across tasks, but the model does not fill in
instructions executed by userspace between calls.

### Joint placement

Add `--moves 3 --beam 8` to the replay command to search up to three moves.
Each step retains the best placement for each distinct group of functions,
then extends the eight highest-ranked groups. It rejects overlapping
destinations and moves each function at most once. At each depth it
replays the changed sets before scoring the next move. Two moves can evict
one another's lines even if their destinations are disjoint. The search
can miss an optimum if a useful intermediate placement was discarded.

The CSV includes shorter layouts too. Read each row as a complete
alternative to the original list. For equal weight across workloads, add
`--relative`. It sums the changes in parts per million of each trace's
baseline miss count (minimum denominator one), keeping the least favorable
projection. The first sort key and the individual trace columns remain
absolute miss deltas. Compare both rankings on hardware, especially when
some workloads have few modeled misses.

## Linux 7.3.8

Four functions grew past the following pin. Moving all four to the slot at the end
would require 0x4a1c bytes in a 0x4000-byte I-cache way. The padding before
`prandom_u32_state` has room at the original cache-set indices of
`__tlb_remove_folio_pages`, `next_uptodate_folio`, `ip_protocol_deliver_rcu`
and `pskb_trim_rcsum_slow`. Moving the last of these leaves space for
`__netif_receive_skb_core.constprop.0` to grow in place.

GCC inlines `mas_state_walk` in this build, so its former standalone entry is
removed. Of the remaining 387 pinned entries, 383 keep their offsets and four
move by whole 16 KiB ways. The linked release kernel retains all 387 starting
cache sets.

## Linux 7.3.8 r7

With DNOTIFY disabled, the list has 386 entries. Leave the space formerly
used by `dnotify_flush` between `locks_remove_posix` and `file_close_fd`
so the later functions keep their cache sets.

The scheduler core precedes the pinned list. Check `io_schedule_timeout`,
`__schedule` and `schedule` in the linked image when changing options that
affect the bit fields in `task_struct`. For example, disabling COMPAT_BRK
removes `brk_randomized`, which changes the instructions GCC emits for
`in_iowait` in `io_schedule_timeout` on this build. The scheduler can then
move even when every entry in the list passes the offset check. Compare
both a pipe round trip and open/close with HDMI streaming and at idle.

The release check also verifies the byte offsets of `handle_exception`,
`__schedule` and `schedule` within a 16 KiB I-cache way. A failure before
`__hot_list` calls for inspecting the scheduler disassembly and its
predecessors. Changing pins inside the list cannot move this earlier code.
Update `ENTRY_OFFSETS` only after measuring the new placement on the board.

The r7 list uses three positions in the gap after `__tlb_remove_folio_pages`.
Keep `skb_release_data`, `pick_task_fair` and `__local_bh_enable_ip` together
when comparing against the previous layout. To check open/close during
ZRAM page-out, measure the calling thread's CPU time alongside elapsed time.
Reverse the order of open/close and stat across trials. A whole-core counter
window includes work by the compression process when the caller is preempted.
