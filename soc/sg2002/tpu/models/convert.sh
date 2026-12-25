#!/bin/bash
# Convert the TPU models to CV181x cvimodels.
#   soc/sg2002/tpu/models/convert.sh OUTPUT [PART...]
# PART: det, latin, chinese, cyrillic, screen; all of them by default. A model
# add-on's build converts only its own (.github/workflows/addon.yml).
# Runs Sophgo's tpu-mlir in its official container (sophgo/tpuc_dev); the
# host needs Docker only. The models are PaddleOCR's (Apache-2.0), INT8:
#   ocr-det.cvimodel               PP-OCRv6 medium detection, 960x320: a 1080p
#                                  screen at half size in two tiles as wide as
#                                  the screen, one above the other (42 MiB of
#                                  TPU memory; in one pass of 960x544 it was 60)
#   LANGUAGE/ocr-rec.cvimodel      a recognizer with seven programs (Chinese:
#   LANGUAGE/ocr-dict.txt          three), 48 high and 160 to 640 wide, sharing
#                                  the weights (a line goes through the
#                                  narrowest that holds it)
#     latin     PP-OCRv6 small with a Latin head (English and the European
#               languages written in Latin letters)
#     chinese   PP-OCRv6 small as it is (Simplified and Traditional Chinese,
#               Japanese, English: 18 708 characters)
#     cyrillic  PP-OCRv5 mobile Cyrillic (Russian, Ukrainian, Belarusian,
#               Serbian, Bulgarian and others, with English)
#   latin/ocr-sure.cvimodel        PP-OCRv6 medium with the same head as the
#   chinese/ocr-sure.cvimodel      small one: the helper reads the lines the
#                                  small model is unsure of again with it
# The PP-OCRv5 recognizer gets its LearnableAffineBlocks folded into the
# convolutions first (fold_affine.py); kept, they run in BF16 at a third of
# the speed. INT8 needs calibration: the tables in calibration/ were measured
# on synthetic screens and text lines, and work for these sources and this
# tpu-mlir only (layer names).
set -euo pipefail
out=$(realpath -m "${1:?usage: convert.sh OUTPUT [PART...]}")
shift
parts=${*:-det latin chinese cyrillic screen}
for part in $parts; do
    case $part in det|latin|chinese|cyrillic|screen) ;; *) echo "convert.sh: unknown part $part" >&2; exit 2 ;; esac
done
here=$(dirname "$(realpath "$0")")
jobs=${NANOKVM_TPU_JOBS:-$(nproc)}
[[ $jobs =~ ^[1-9][0-9]*$ ]] || { echo 'NANOKVM_TPU_JOBS must be positive' >&2; exit 2; }
pip_cache=nanokvm-tpu-pip
cache_owner=
if [ -n "${NANOKVM_TPU_PIP_CACHE:-}" ]; then
    pip_cache=$(realpath -m "$NANOKVM_TPU_PIP_CACHE")
    mkdir -p "$pip_cache"
    cache_owner=$(id -u):$(id -g)
fi
mkdir -p "$out"
cp "$here/sources.txt" "$out/"
# Cache pip downloads locally in a Docker volume, or in the CI cache directory.
docker run --rm -v "$out:/work" -v "$here:/models:ro" -v "$here/../../../../parts/models:/shared:ro" -v "$pip_cache:/root/.cache/pip" -w /work \
    -e OMP_NUM_THREADS="$jobs" -e OPENBLAS_NUM_THREADS="$jobs" -e MKL_NUM_THREADS="$jobs" \
    -e PIP_CACHE_OWNER="$cache_owner" -e PARTS="$parts" "$(cat "$here/converter-image")" bash -euo pipefail -c '
# Root pip requires a root-owned cache. Return a host bind mount to its
# caller even when conversion fails, so actions/cache can archive the files.
if [ -n "$PIP_CACHE_OWNER" ]; then
    restore_pip_cache_owner() { chown -R "$PIP_CACHE_OWNER" /root/.cache/pip; }
    trap restore_pip_cache_owner EXIT
    chown -R 0:0 /root/.cache/pip
fi
want() { case " $PARTS " in *" $1 "*) return 0 ;; esac; return 1; }
# The PaddleOCR inputs each part needs (sources.txt).
needs() {
    case $1 in
        det.tar) want det ;;
        small.tar|medium.tar) want latin || want chinese ;;
        cyrillic.tar) want cyrillic ;;
        *) return 1 ;;
    esac
}
pip install -q --retries 10 --timeout 120 -r /models/requirements.txt
# (the last line counts without its newline too)
while read -r name sha url || [ -n "$name" ]; do
    [ -n "$name" ] && [ "${name#\#}" = "$name" ] || continue
    needs "$name" || continue
    [ -s "$name" ] || wget -q -O "$name" "$url"
    echo "$sha  $name" | sha256sum -c --quiet
    m=${name%.tar}
    rm -rf "$m.src" && mkdir "$m.src"
    tar -xf "$name" -C "$m.src" --strip-components=1
    # PaddleOCR 3 models describe the network in inference.json.
    PIP_NO_INDEX=1 paddle2onnx --model_dir "$m.src" --model_filename inference.json --params_filename inference.pdiparams \
        --save_file "$m.raw.onnx" --opset_version 14 >/dev/null
    # Expose adjacent operators to the Latin head and Cyrillic affine passes.
    onnxoptimizer "$m.raw.onnx" "$m.onnx" -p eliminate_identity
done < sources.txt
dict() {  # MODEL: the dictionary is part of the model configuration
    python3 -c "
import sys, yaml
chars = yaml.safe_load(open(sys.argv[1] + \".src/inference.yml\"))[\"PostProcess\"][\"character_dict\"]
open(sys.argv[1] + \".dict.txt\", \"w\", encoding=\"utf-8\").write(\"\n\".join(chars) + \"\n\")
" "$1"
}
if want latin; then
    python3 /shared/latin_head.py small.src small.onnx latin.head.onnx latin.dict.txt
    python3 /shared/latin_head.py medium.src medium.onnx latin-sure.head.onnx latin-sure.dict.txt
    # The sure model reads with the dictionary of the small one.
    cmp latin.dict.txt latin-sure.dict.txt
fi
if want chinese; then
    cp small.onnx chinese.head.onnx
    cp medium.onnx chinese-sure.head.onnx
    dict small
    dict medium
    mv small.dict.txt chinese.dict.txt
    cmp chinese.dict.txt medium.dict.txt
fi
if want cyrillic; then
    dict cyrillic
    python3 /models/fold_affine.py cyrillic.onnx cyrillic.head.onnx
fi

# The TPU does the normalization (fused preprocessing): the models take 8-bit
# BGR planes, the layout VPSS can produce. PaddleOCR normalizes BGR with the
# ImageNet mean and std (detection) and to [-1, 1] (recognition).
if want det; then
    model_transform.py --model_name ocr_det --model_def det.onnx --input_shapes "[[1,3,320,960]]" \
        --mean 123.675,116.28,103.53 --scale 0.017125,0.017507,0.017429 --pixel_format bgr --mlir det.mlir >/dev/null
    model_deploy.py --mlir det.mlir --quantize INT8 --calibration_table /models/calibration/det.cali --chip cv181x \
        --fuse_preprocess --customization_format BGR_PLANAR --model ocr-det.cvimodel >/dev/null
fi
recognizer() {  # MODEL OUTPUT WIDTH...
    # --merge_weight shares the weights with every model deployed before in
    # the same directory: one directory per recognizer.
    local m=$1 output=$2 programs=()
    shift 2
    rm -rf $m.build && mkdir $m.build
    for width; do
        (cd $m.build &&
        model_transform.py --model_name ocr_${m/-/_}_$width --model_def ../$m.head.onnx --input_shapes "[[1,3,48,$width]]" \
            --mean 127.5,127.5,127.5 --scale 0.0078431,0.0078431,0.0078431 --pixel_format bgr --mlir $m$width.mlir >/dev/null &&
        model_deploy.py --mlir $m$width.mlir --quantize INT8 --calibration_table /models/calibration/$m.cali \
            --chip cv181x --fuse_preprocess --customization_format BGR_PLANAR \
            --merge_weight --model $m$width.cvimodel >/dev/null)
        programs+=($m.build/$m$width.cvimodel)
    done
    model_tool --combine "${programs[@]}" -o "$output" >/dev/null
}
# The TPU time of a line follows the program width (6 ms at 160, 23 ms at 640), and most lines of a screen fall
# between 320 and 640: the recognizers have a program every 80. The first three programs are the ones a helper
# that opens three expects. The second reading keeps three: each program of the bigger model takes 2 MB of the
# file and 2.7 MiB of TPU memory, for a twentieth of the lines.
widths="160 320 640 240 400 480 560"
sure_widths="160 320 640"
for m in latin chinese cyrillic; do
    want $m || continue
    mkdir -p $m
    cp $m.dict.txt $m/ocr-dict.txt
    # Chinese keeps three as well: its 18 708 characters make a program of the recognizer 4 MiB of TPU memory,
    # and seven would take more with the second reading (75 MiB) than the detector does (42 MiB).
    if [ $m = chinese ]; then recognizer $m $m/ocr-rec.cvimodel $sure_widths; else recognizer $m $m/ocr-rec.cvimodel $widths; fi
    [ $m = cyrillic ] || recognizer $m-sure $m/ocr-sure.cvimodel $sure_widths
done
# The screen-state classifier, ours (screen/): trained on synthetic screens
# by screen/train.sh; it takes the B, G and R planes scaled to 0..1.
if want screen; then
    model_transform.py --model_name screen --model_def /shared/screen/screen.onnx --input_shapes "[[1,3,128,224]]" \
        --mean 0,0,0 --scale 0.0039216,0.0039216,0.0039216 --pixel_format bgr --mlir screen.mlir >/dev/null
    model_deploy.py --mlir screen.mlir --quantize INT8 --calibration_table /models/calibration/screen.cali --chip cv181x \
        --fuse_preprocess --customization_format BGR_PLANAR --model screen.cvimodel >/dev/null
fi
: > SHA256SUMS
for f in ocr-det.cvimodel screen.cvimodel */ocr-*.cvimodel */ocr-dict.txt; do
    [ ! -f "$f" ] || sha256sum "$f" >> SHA256SUMS
done
'
cat "$out/SHA256SUMS"
