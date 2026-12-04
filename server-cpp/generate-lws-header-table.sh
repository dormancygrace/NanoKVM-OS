#!/bin/bash
# Generate libwebsockets' header lexer with the host compiler after patching its token list.
set -euo pipefail
http=$1/lib/sansio/http
out=$2
mkdir -p "$out"
cc "$http/minilex.c" -o "$out/minilex"
"$out/minilex" > "$out/lextable.h" 2> "$out/minilex.log"
cp "$out/lextable.h" "$http/lextable.h"
