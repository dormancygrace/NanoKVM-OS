#!/usr/bin/env bash
# Exit as git diff --quiet does: 0 if the SG2002 build has the same inputs in both commits.
# Unknown paths are treated as build inputs.
set -euo pipefail
# The other chips' files.
others=()
for dir in soc/*/; do [ "$dir" = soc/sg2002/ ] || others+=(":(exclude)$dir**"); done
# The server consumes only the descriptions of its own boards.
. scripts/check.sh
chips=$(bash scripts/changed-device-chips.sh "$1" "$2")
if check_found -x sg2002 <<< "$chips"; then exit 1; fi
others+=(':(exclude,glob)devices/*/device.yaml')
# Markdown such as kvmapp/zeroclaw/instructions.md is part of the app payload.
git diff --quiet "$1" "$2" -- . \
    ':(exclude)docs/**' ':(exclude)docs-site/**' ':(exclude)tests/**' \
    ':(exclude,glob)*.md' ':(exclude,glob)**/README*.md' \
    ':(exclude)addons/**' "${others[@]}" ':(exclude).github/**'
git diff --quiet "$1" "$2" -- .github/workflows/release-build.yml \
    .github/actions/components .github/actions/firmware-runner .github/actions/llvm-fetch
