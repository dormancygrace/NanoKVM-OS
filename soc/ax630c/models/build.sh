#!/bin/bash
# Use the pinned Pulsar2 OCI filesystem without a Docker daemon. Run the
# compiler offline, with only the disposable build directory mounted.
set -euo pipefail
here=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath "${1:?server output directory}")
cache=$out/downloads
tmp=$(mktemp -d "$out/pulsar.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp"/{image,root,work}
fetch() {
    local url=$1 hash=$2 file=$cache/$3
    if [[ ! -f $file ]]; then
        curl -fsSL --retry 3 "$url" -o "$tmp/download"
        echo "$hash  $tmp/download" | sha256sum -c --quiet
        mv "$tmp/download" "$file"
    else
        echo "$hash  $file" | sha256sum -c --quiet
    fi
}
for name in cyr sure small; do
    read -r _ base model dict < <(grep "^ppocr-$name " "$here/sources.lock")
    fetch "$base/inference.onnx" "$model" "$model.onnx"
    fetch "$base/inference.yml" "$dict" "$dict.yml"
    cp "$cache/$model.onnx" "$tmp/work/$name.onnx"
    cp "$cache/$dict.yml" "$tmp/work/$name.yml"
done
cp "$out/ocr/rec_inference.yml" "$tmp/work/axera.yml"
cp "$here/../sg2002/tpu/models/latin_head.py" "$tmp/work/"
cp "$here/models/prepare.py" "$here/../sg2002/tpu/models/screen/"{synth.py,screen.onnx} "$tmp/work/"
read -r _ url hash < <(grep '^pulsar2 ' "$here/sources.lock")
fetch "$url" "$hash" "${url##*/}"
tar xf "$cache/${url##*/}" -C "$tmp/image"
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
    cp "$tmp/work/out-$name/$name.axmodel" "$out/ocr/models/$name.axmodel"
done
cp "$tmp/work/"{cyr.txt,latin.map,{latin,cyr}-{160,640}.axmodel} "$out/ocr/models/"
