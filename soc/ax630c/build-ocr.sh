#!/bin/bash
# Build the Pro screen text helper against the same libaxnpu as axrun.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?server build directory}
src=$out/npu/c_src
ocr=$out/ocr
mkdir -p "$ocr/models"
# A single upstream revision owns the three matching files.
read -r _ base det rec keys < <(grep '^ppocr-ax630c ' "$here/sources.lock")
fetch_model() {
    local path=${1%=*} sha=${1##*=} dest=$2
    local file=$out/downloads/${path##*/}
    [[ -f $file ]] || curl -fsSL --retry 3 "$base/$path" -o "$file"
    echo "$sha  $file" | sha256sum -c --quiet
    cp "$file" "$dest"
}
fetch_model "$det" "$ocr/models/ocr-det.axmodel"
fetch_model "$rec" "$ocr/models/ocr-rec.axmodel"
fetch_model "$keys" "$ocr/rec_inference.yml"

# The runtime adds the CTC blank and trailing space to the dictionary.
python3 - "$ocr/rec_inference.yml" > "$ocr/models/ocr-dict.txt" <<'PY'
import sys
import yaml

with open(sys.argv[1], encoding="utf-8") as f:
    keys = yaml.safe_load(f)["PostProcess"]["character_dict"]
if len(keys) != 18708 or any(not k or "\n" in k or "\r" in k for k in keys):
    sys.exit("unexpected PP-OCRv6 character dictionary")
sys.stdout.buffer.write(("\n".join(keys) + "\n").encode())
PY
patch --batch --fuzz=0 -o "$ocr/ocr.c" "$src/ocr.c" < "$here/rootfs/ocr-planar.patch"
flags=(-O3 -Wall -Wextra -Werror -I"$src")
"$out/sdk/cc" "${flags[@]}" -c "$ocr/ocr.c" -o "$ocr/ocr.o"
"$out/sdk/cxx" "${flags[@]}" -I"$here/../sg2002/tpu/helpers" "$here/rootfs/nanokvm-ocr.cpp" \
    "$ocr/ocr.o" -L"$out/native" -laxnpu -lm -o "$out/native/nanokvm-ocr"
"$out/sdk/cc" -O3 -Wall -Wextra -Werror -I"$src" "$here/rootfs/nanokvm-screen.c" \
    -L"$out/native" -laxnpu -lm -o "$out/native/nanokvm-screen"
llvm-strip "$out/native/nanokvm-ocr" "$out/native/nanokvm-screen"
