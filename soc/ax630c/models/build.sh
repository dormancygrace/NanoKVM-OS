#!/bin/bash
# build.sh OUT: every model of the Pro in OUT/ocr/models. Upstream publishes some compiled; the others are compiled
# from ONNX with the pinned Pulsar2 OCI filesystem, without a Docker daemon. The compiler runs offline, with only
# the disposable build directory mounted.
set -euo pipefail
here=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath "${1:?server output directory}")
chip=ax630c
source "$here/../../platform/chip/functions.sh"
models=$out/ocr/models
mkdir -p "$models"
tmp=$(mktemp -d "$out/pulsar.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp"/{image,root,work}
model() { # URL SHA256 NAME: the verified file dl/NAME
    local url=$1 hash=$2 file=$dl/$3
    if [[ ! -f $file ]]; then
        curl -fsSL --retry 3 "$url" -o "$tmp/download"
        echo "$hash  $tmp/download" | sha256sum -c --quiet
        mv "$tmp/download" "$file"
    else
        echo "$hash  $file" | sha256sum -c --quiet
    fi
}
# A single upstream revision owns the three matching files.
read -r _ base det rec keys < <(lock ppocr-ax630c)
for file in "$det" "$rec" "$keys"; do model "$base/${file%=*}" "${file##*=}" "$(basename "${file%=*}")"; done
cp "$dl/$(basename "${det%=*}")" "$models/ocr-det.axmodel"
cp "$dl/$(basename "${rec%=*}")" "$models/ocr-rec.axmodel"
cp "$dl/$(basename "${keys%=*}")" "$tmp/work/axera.yml"
# The runtime adds the CTC blank and trailing space to the dictionary.
python3 - "$tmp/work/axera.yml" > "$models/ocr-dict.txt" <<'PY'
import sys
import yaml

with open(sys.argv[1], encoding="utf-8") as f:
    keys = yaml.safe_load(f)["PostProcess"]["character_dict"]
if len(keys) != 18708 or any(not k or "\n" in k or "\r" in k for k in keys):
    sys.exit("unexpected PP-OCRv6 character dictionary")
sys.stdout.buffer.write(("\n".join(keys) + "\n").encode())
PY
for name in cyr sure small; do
    read -r _ base model dict < <(lock "ppocr-$name")
    model "$base/inference.onnx" "$model" "$model.onnx"
    model "$base/inference.yml" "$dict" "$dict.yml"
    cp "$dl/$model.onnx" "$tmp/work/$name.onnx"
    cp "$dl/$dict.yml" "$tmp/work/$name.yml"
done
cp "$here/../../parts/models/latin_head.py" "$tmp/work/"
cp "$here/models/prepare.py" "$here/../../parts/models/screen/"{synth.py,screen.onnx} "$tmp/work/"
fetch pulsar2
tar xf "$(archive pulsar2)" -C "$tmp/image"
cd "$tmp/image"
mapfile -t layers < <(jq -r '.[0].Layers[]' manifest.json)
for layer in "${layers[@]}"; do
    tar --no-same-owner --no-same-permissions -xf "$layer" -C "$tmp/root"
done
mkdir -p "$tmp/root/work"
config=$(jq -r '.[0].Config' manifest.json)
env_args=()
while IFS='=' read -r key value; do
    case "$key" in
        PATH|PYTHONPATH|PULSAR2_VERSION|PULSAR2_COMMIT|CONCURRENCY) env_args+=(--setenv "$key" "$value") ;;
    esac
done < <(jq -r '.config.Env[]' "$config")
# The inner shell expands the model names in its own working directory.
# shellcheck disable=SC2016
bwrap --unshare-all --die-with-parent --uid 0 --gid 0 --bind "$tmp/root" / \
    --proc /proc --dev /dev --tmpfs /tmp --bind "$tmp/work" /work --chdir /work --clearenv \
    --setenv USER root --setenv HOME /root --setenv LANG C.UTF-8 --setenv OMP_NUM_THREADS 4 \
    --setenv OPENBLAS_NUM_THREADS 1 "${env_args[@]}" /bin/bash -ec '
        ln small.yml inference.yml
        python3 latin_head.py . small.onnx latin.onnx latin.txt
        python3 prepare.py
        for width in 160 640; do
            for name in cyr latin; do
                (cd "$width" && pulsar2 build --config "$name.json")
                cp "$width/out-$name/$name.axmodel" "$name-$width.axmodel"
            done
        done
        for name in cyr screen sure; do
            pulsar2 build --config "$name.json"
            test -s "out-$name/$name.axmodel"
        done
    '
for name in cyr screen sure; do
    cp "$tmp/work/out-$name/$name.axmodel" "$models/$name.axmodel"
done
cp "$tmp/work/"{cyr.txt,latin.map,{latin,cyr}-{160,640}.axmodel} "$models/"
