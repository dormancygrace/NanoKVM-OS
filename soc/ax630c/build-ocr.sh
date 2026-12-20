#!/bin/bash
# Build the Pro screen text helper against the same libaxnpu as axrun.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?server build directory}
src=$out/npu/c_src
ocr=$out/ocr
mkdir -p "$ocr/models"
while read -r name url sha; do
    case "$name" in
        ocr-det|ocr-rec) dest=$ocr/models/$name.axmodel ;;
        ocr-keys) dest=$ocr/rec_inference.yml ;;
        *) continue ;;
    esac
    file=$out/downloads/${url##*/}
    [[ -f $file ]] || curl -fsSL --retry 3 "$url" -o "$file"
    echo "$sha  $file" | sha256sum -c --quiet
    cp "$file" "$dest"
done < "$here/sources.lock"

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
"$out/sdk/cc" -O3 -Wall -Wextra -Werror -I"$src" "$here/rootfs/nanokvm-ocr.c" \
    "$ocr/ocr.c" -L"$out/native" -laxnpu -lm -o "$out/native/nanokvm-ocr"
llvm-strip "$out/native/nanokvm-ocr"
