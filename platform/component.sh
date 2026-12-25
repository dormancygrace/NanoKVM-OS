#!/bin/bash
# component.sh OUTPUT FUNCTION...: run functions of build.sh that need no compiler, as one component
# (components.toml, scripts/components.py).
set -euo pipefail
export LC_ALL=C TZ=UTC
here=$(cd "$(dirname "$0")" && pwd)
repo=$(dirname "$here")
out=$1
shift
dl=${NK_GIT_DOWNLOADS:?} img=$out/images
mkdir -p "$img"
source "${NK_FUNCTIONS:?}"
for function in "$@"; do "$function"; done
