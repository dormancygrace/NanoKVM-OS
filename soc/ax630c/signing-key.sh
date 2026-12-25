#!/bin/bash
# Print the path of the SDK's development key, which signs the images (the boot ROM of the board checks no key).
set -euo pipefail
mkdir -p "${NK_OUT:?}/tmp"
tar -xf "${NK_GIT_DOWNLOADS:?}/ax620e-sdk.tar" -C "$NK_OUT/tmp" tools/imgsign/private.pem
echo "$NK_OUT/tmp/tools/imgsign/private.pem"
