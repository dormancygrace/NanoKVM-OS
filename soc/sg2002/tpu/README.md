# NanoKVM TPU

The programs that run neural networks on the CV181x TPU: `nanokvm-ocr`
reads the text on the remote screen (the web UI's Read text on the screen,
the MCP tool `screen_text`, the AI agent's `kvm_screen_text`), and
`nanokvm-screen` says what the screen shows, for the screen-crash
notification. They are part of the system; the models they run are
packages released on their own, so that a model can be updated or added
without an OS release.

## In the system

The core package `nanokvm-tpu` installs `/usr/lib/nanokvm-tpu/bin`:

- `nanokvm-ocr`: text detection and recognition on a picture (see the
  source for the protocol).
- `nanokvm-screen`: a desktop, a Windows stop screen, a text console, a
  blank screen or a firmware screen.

Both are linked statically with Sophgo's runtime (cviruntime and cvikernel,
as ported to dma-buf heaps for the mainline driver) and the C++ library:
they need only the C library, about 1.3 MB each. The runtime's tools
(`model_runner`, cnpy) and its PMU profiling are not built. The kernel side
(the `cv181x_tpu` driver, loaded on demand, and the CMA dma-buf heap) is part
of the kernel.

The package provides `nanokvm-tpu-abi=1`. The model packages depend on it:
the models carry command buffers in the layout of this runtime (see Build),
and the programs take them as arguments of a fixed form. A change of either
is a new ABI number and new model packages.

## Model packages

They install `/usr/lib/nanokvm-tpu/models`. Each depends on
`nanokvm-tpu-abi=1`:

| Package | Models |
|---|---|
| `nanokvm-model-ocr` | `ocr-det.cvimodel`, the text detector every language uses |
| `nanokvm-model-ocr-latin` | `latin/`: `ocr-rec.cvimodel`, `ocr-sure.cvimodel`, `ocr-dict.txt` |
| `nanokvm-model-ocr-cyrillic` | `cyrillic/`: `ocr-rec.cvimodel`, `ocr-dict.txt` |
| `nanokvm-model-ocr-chinese` | `chinese/`: `ocr-rec.cvimodel`, `ocr-sure.cvimodel`, `ocr-dict.txt` |
| `nanokvm-model-screen` | `screen.cvimodel`, the screen-state classifier |

`nanokvm-model-screen` is part of every NanoKVM OS (`nanokvm-release`
depends on it); the screen watch uses it only while the screen-crash
notification is on and text recognition is installed and on. The OCR models
are downloaded on request: AI > Text recognition installs or removes a
language. A language depends on `nanokvm-model-ocr`, so installing one
installs the detector too, and removing the last one removes it. Without a
language nothing offers to read the screen.

The add-on workflow (`.github/workflows/addon.yml`) builds them: `convert.sh`
converts the parts the recipe needs (`build-addon.py --parts-only`),
`stage.sh` lays them out, and `build-addon.py --models` packs them. The
package records the converter (image and tpu-mlir) and the SHA-256 of every
model in `/usr/share/NAME/source.json`.

Pull requests build the affected recipes and retain checked APKs for 14 days.
Changes to shared conversion inputs build all five model packages; a language
recipe or calibration change builds that language only. Changes to the pinned
TPU runtime also rebuild every model.

For a release, run **Add-on release** from `main`, selecting one add-on or
`models` for all five. With **Build and check only** enabled, any branch can
be checked without publishing. Otherwise each selected package gets its own
`NAME-VERSION-rN` release, and one APK repository rebuild is requested after
all selected releases have been published. The existing repository signing and
deployment approval still applies; no OS release is created or made latest.
If publication stops after some releases exist, release only the remaining
packages, then rerun the repository workflow if needed.

The first model packages are version `1.0.0` and require NanoKVM OS 4.0.0 or
newer, which includes the TPU runtime. Their versions and APK revisions are
independent of the OS version.

Conversion gives the models checked on the device. tpu-mlir stamps the time
of the conversion and an MD5 the runtime does not check; `cvimodel-dmabuf`
fixes both. Then a conversion from scratch gave byte for byte the detector,
the screen classifier, the Latin models and the Chinese second reading that
were measured. The Cyrillic and Chinese recognizers vary between runs in the
scheduling tpu-mlir records for some layer groups (the order of tile
overlaps; the weights and the groups are the same): on the device they read
a screen with the same text and the same scores as the measured ones.

## Models

PaddleOCR (Apache-2.0), converted with Sophgo's tpu-mlir to INT8 for CV181x,
with the normalization fused into the models (8-bit BGR planes in):

- **Detection:** PP-OCRv6 medium, 960×320, on the screen at half size: a
  1080p screen in two tiles as wide as the screen, one above the other,
  the lower one ending at the screen's bottom. One pass of 960×544 took
  60 MiB of TPU memory, three tiles of 960×224 lost words on a dense
  console, and tiles side by side cut the lines. Recognition reads the
  boxes from the full picture. A selected area up to 1280 wide is detected
  at full size, which keeps small text. The server sends at most 1920×1080.
- **Recognition**, one model per language, 48 high, with programs of
  several widths sharing the weights: each line goes through the narrowest
  that holds it, and its TPU time follows the width (6 ms at 160, 23 ms at
  640). `latin` and `cyrillic` have seven programs, 160 to 640 in steps of
  80; `chinese` and the second reading have three (160, 320, 640), because
  each of their programs takes 3 to 4 MiB of TPU memory. The first three
  programs are always 160, 320 and 640: a NanoKVM OS whose helper opens
  three programs reads with those.
  - `latin`: PP-OCRv6 small with its output cut to Latin letters (English
    and the European languages written in Latin letters).
  - `cyrillic`: PP-OCRv5 mobile Cyrillic (Russian, Ukrainian, Belarusian,
    Serbian, Bulgarian and others, with English). Its LearnableAffineBlocks
    are folded into the convolutions first; kept, they run in BF16 at a
    third of the speed.
  - `chinese`: PP-OCRv6 small as it is (Simplified and Traditional Chinese,
    Japanese, English).
- **Second reading:** for `latin` and `chinese`, a line whose least certain
  character is below 0.6 is read again with PP-OCRv6 medium. It loads only
  when a line needs it.
- **Mixed Cyrillic and Latin:** a letter that looks the same in both
  scripts takes the script of the nearest letters that do not.

TPU memory (CMA, shared with video): detection 42 MiB; recognition 7 MiB
(`latin`, `cyrillic`) and 22 MiB (`chinese`); second reading 23 MiB (`latin`)
and 34 MiB (`chinese`). While the TPU runs one model, the helper reads the
next model's file into the page cache. It takes the detector's TPU memory
before reading that file, so the cache does not land in memory the TPU is
about to take back.

Measured on a NanoKVM, whole 1080p screen, with a viewer watching the video:

| Language | Test pages: wrong characters | Time per read |
|---|---|---|
| `latin` | English 0.4 %; German, French, Spanish, Italian, Polish, Czech 0.5–2.7 % | 4.2–4.6 s |
| `cyrillic` | Russian 1.4 %; Russian with English 5.4 % | 2.6–3.9 s |
| `chinese` | Simplified 1.1 %, Traditional 1.9 %, Japanese 1.4 % | 3.7–5.8 s |

On photos of real screens (a GitHub page, a BIOS setup, a kernel panic)
`latin` with the second reading leaves 1.6–2.1 % of characters wrong.

### OCR row sampling

Keep the two narrowing shifts in `sample_row()` for the variable-width OCR
input. The C906 can also shift the rounded 32-bit interpolation result by
16 and store each low byte directly with `th.vsb.v`. Both paths produced
the same bytes. The sampler processes the word's actual width before
padding to the model width, which matters for this choice.

On NanoKVM PCIe (SG2002, GCC 16.2), the direct store reduced CPU time at
all seven model widths from 160 to 640 pixels. At 319 pixels it took 2.12%
longer, while at 320 it took 1.15% less time. A separate sweep covered
145–160 and 305–320 pixels with 20 paired runs per width. The direct store
won at 17 of 32 widths, with a median time reduction of 0.08% across the
640 pairs. These timings cover CPU preparation of 48 rows in three color
planes. An end-to-end OCR speedup on representative screens would justify
revisiting the store.

### OCR class selection

For FP32 class probabilities the decoder reduces blocks of 64 vectors,
then searches the winning block for the first occurrence of the maximum.
On outputs from the released Latin, Cyrillic and Chinese models this
reduced class-selection CPU time by 19–51% across models and program widths.

## Screen classifier

[Screen classifier](../../../parts/models/screen/), ours (GPL-3.0-or-later): a small CNN (0.4 M weights, input
224×128, INT8) that says what the screen shows: `normal` (a desktop or an
application), `bsod` (a Windows stop screen, blue, green or black, old and
new), `console` (a text console, where a kernel panic shows), `blank`, or
`firmware` (BIOS setup, GRUB, a text installer: blue screens that are not a
crash). The server's screen watcher runs it on a still screen and reads a
`bsod` or `console` with the OCR before it reports a crash.

The [training script](models/screen/train.sh) uses screens drawn by
[`synth.py`](../../../parts/models/screen/synth.py) because there are no free
pictures of real crash screens to learn from. It writes the shared model to
[`parts/models/screen/screen.onnx`](../../../parts/models/screen/screen.onnx)
and the TPU calibration table to [`models/calibration/screen.cali`](models/calibration/screen.cali).

- **Accuracy on synthetic screens:** 99.7 % right on 3 000 screens it had not seen, none of them a desktop taken for a crash. The INT8 model on the TPU agreed on 299 of 300.
- **On a real screen:** a desktop in a dark browser read as `normal` at 0.89 in the server, which scales the capture by block means (0.72 when scaled bilinearly, with `console` at 0.12). The watcher reads a screen with the OCR from 0.7.
- **Speed:** 16–18 ms with loading.
- **The OCR check on full HD drawings:**
  - stop screens: the crash words were found on 7 of 8. The miss had only Cyrillic text, which the Latin recognizer does not read; the stop code line is in English in every language of Windows.
  - kernel panics: found on all 8 consoles, from 25 to 67 lines per screen.

## Build

The programs: `platform/build.sh tpu`. The runtime's source is the
`tpu-runtime` entry of `soc/sg2002/sources.lock` (cviruntime, cvikernel, the
model schema and flatbuffers, pinned by Git tree ids); `patches/` holds two
fixes for musl, makes the tools optional, takes the runtime version from
the pin instead of Git and the build date, and fixes the compiler warnings
(the build has none).

The models:

    soc/sg2002/tpu/models/convert.sh MODELS [PART...]
    soc/sg2002/tpu/models/stage.sh MODELS OUTPUT

`convert.sh` runs in the official `sophgo/tpuc_dev` container, so the host
needs only Docker; a PART (`det`, `latin`, `chinese`, `cyrillic`, `screen`)
limits it to those models. `NANOKVM_TPU_JOBS` sets the OpenMP, OpenBLAS and
MKL thread limits (default: `nproc`). Pip downloads are cached in the
`nanokvm-tpu-pip` Docker volume, or in the host directory set by
`NANOKVM_TPU_PIP_CACHE` (cached between GitHub Actions runs). `models/sources.txt` pins its inputs by SHA-256. INT8
needs calibration: the tables in `models/calibration/` were measured on
synthetic screens and text lines, and fit these sources and this tpu-mlir
only (they name layers). After Paddle2ONNX exports each graph, the converter
removes ONNX `Identity` nodes so the Cyrillic recognizer's affine blocks can
fold into the adjacent convolutions before INT8 compilation. `stage.sh` stores the models' command buffers in
the form the runtime would give them at load (`helpers/cvimodel-dmabuf.c`),
which saves that step on the device. It takes the runtime's source from the
`tpu-runtime` pin of `soc/sg2002/sources.lock` (checked by tree id) and needs
only Git and a C compiler on the host.

A failed TPU run ends the read with exit status 1, never a partial or empty
result. To check that on a device, link a test `nanokvm-ocr` with
`tests/forward-failure.c` and `-Wl,--wrap=CVI_NN_Forward` (the platform's
compiler, the tpu step's command) and run
`tests/forward-failure.sh HELPER PICTURE`: it fails the detector's and a
recognizer's run in turn.

The daily upstream watch (`.github/upstream-watch.json`) opens a
notification PR for new commits on the runtime branch, a new PP-OCR
generation (PaddleX model list and PaddlePaddle on Hugging Face) and a new
tpu-mlir. It does not change the pins: a new runtime can change the command
buffer layout the models carry (a new ABI), and a new model needs
conversion, calibration and a check of accuracy and speed on a device.
