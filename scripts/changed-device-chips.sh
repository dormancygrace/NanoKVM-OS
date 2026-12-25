#!/usr/bin/env bash
# Report both chips when a device changes chip. A description can be present on just one side.
set -euo pipefail
git diff --no-renames --name-only -z "$1" "$2" -- ':(glob)devices/*/device.yaml' |
    while IFS= read -r -d '' file; do
        git grep -hE '^soc: +' "$1" "$2" -- ":(literal)$file"
    done | awk -F '[[:space:]]+' '{print $2}' | sort -u
