#!/bin/bash
# Generate the libwebsockets header lexer in the caller's private, patched source tree.
set -euo pipefail
http=$1/lib/sansio/http
out=$2
mkdir -p "$out"
cc=${HOSTCC:-cc}
# minilex decodes against the table compiled into it. Generate first, then compile its self-check
# beside the new header so all eight variants are checked before installing it.
"$cc" -DNANOKVM_GENERATE_LEXTABLE "$http/minilex.c" -o "$out/minilex"
"$out/minilex" > "$out/lextable.h"
cp "$http/minilex.c" "$http/lextable-strings.h" "$out/"
"$cc" "$out/minilex.c" -o "$out/minilex-check"
"$out/minilex-check" > /dev/null 2> "$out/minilex.log" || {
    cat "$out/minilex.log" >&2
    exit 1
}
cp "$out/lextable.h" "$http/lextable.h"
