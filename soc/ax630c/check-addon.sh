#!/usr/bin/env bash
# A program of an add-on must not have AES or SHA instructions: these cores lack them, but the CPU model that runs its
# tests has them.
#   check-addon.sh PROGRAM   (LLVM_ROOT: the compiler)
set -euo pipefail
code=$(mktemp)
trap 'rm -f "$code"' EXIT
"$LLVM_ROOT/bin/llvm-objdump" -d --no-show-raw-insn --mattr=+aes,+sha2 "$1" > "$code"
if grep -E '\s(aes(e|d|mc|imc)|sha(1|256)[a-z0-9]+|pmull2?\s.*\.1q)\b' "$code"; then
    echo "$1: AES or SHA instructions" >&2
    exit 1
fi
