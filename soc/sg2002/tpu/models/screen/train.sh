#!/bin/bash
# Train the screen-state classifier and measure its INT8 calibration table.
#   soc/sg2002/tpu/models/screen/train.sh WORK
# Draws 30 000 synthetic screens to learn from and 3 000 to check against
# (synth.py), trains on the CPU (train.py) and writes
# parts/models/screen/screen.onnx and ../calibration/screen.cali. Runs in Sophgo's
# tpu-mlir container, which has PyTorch; the host needs Docker only. The
# seeds are fixed, so a run draws the same screens.
set -euo pipefail
work=$(realpath -m "${1:?usage: train.sh WORK}")
here=$(dirname "$(realpath "$0")")
shared=$(realpath "$here/../../../../../parts/models/screen")
mkdir -p "$work"
docker run --rm -v "$work:/work" -v "$here/..:/models:ro" -v "$shared:/screen:ro" -v nanokvm-tpu-pip:/root/.cache/pip -w /work \
    "$(cat "$here/../converter-image")" bash -euo pipefail -c '
pip install -q --retries 10 --timeout 120 -r /models/requirements-tools.txt
rm -rf train valid calibration
python3 /screen/synth.py train 30000 1
python3 /screen/synth.py valid 3000 2
python3 /screen/train.py train valid screen.onnx
# Calibration on fresh screens of every class.
python3 /screen/synth.py calibration 400 3
mkdir -p calibration/all && find calibration -mindepth 2 -name "*.png" -exec cp {} calibration/all/ \;
model_transform.py --model_name screen --model_def screen.onnx --input_shapes "[[1,3,128,224]]" \
    --mean 0,0,0 --scale 0.0039216,0.0039216,0.0039216 --pixel_format bgr --mlir screen.mlir >/dev/null
run_calibration.py screen.mlir --dataset calibration/all --input_num 400 -o screen.cali >/dev/null
'
cp "$work/screen.onnx" "$shared/screen.onnx"
cp "$work/screen.cali" "$here/../calibration/screen.cali"
sha256sum "$shared/screen.onnx"
