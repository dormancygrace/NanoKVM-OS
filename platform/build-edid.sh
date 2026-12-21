#!/bin/bash
# Generate the monitor profiles shared by SG2002 and AX630C.
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
py=$1
dest=$2
mkdir -p "$dest"
e=$(mktemp -d)
trap 'rm -rf "$e"' EXIT
export PYTHONDONTWRITEBYTECODE=1
cp "$repo/soc/sg2002/support/nanokvm_update_edid/E21_NanoKVM.bin" "$e/"
"$py" "$repo/soc/sg2002/scripts/build-qhd-edid.py" --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-QHD30.bin"
"$py" "$repo/soc/sg2002/scripts/build-monitor-edids.py" --input "$e/E21_NanoKVM.bin" --output "$e/monitor-profiles"
"$py" "$repo/firmware/probes/edid120/build_experimental_edid.py" \
    --input "$e/NanoKVM-QHD30.bin" --output "$e/NanoKVM-720p120.bin" --force
"$py" "$repo/firmware/probes/edid120/build_experimental_qhd40.py" \
    --input "$e/NanoKVM-720p120.bin" --output "$e/NanoKVM-QHD40.bin" --force
"$py" "$repo/firmware/probes/edid120/build_experimental_fhd_high.py" --rate 75 \
    --input "$e/NanoKVM-QHD40.bin" --output "$e/NanoKVM-final-video-profiles.bin" --force
"$py" "$repo/firmware/probes/edid120/build_final_monitor_profiles.py" \
    --input "$e/NanoKVM-final-video-profiles.bin" --output "$e/monitor-profiles" "${@:3}"
"$py" "$repo/soc/sg2002/scripts/build-portrait-edid.py" --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-portrait-1080x1920.bin"
"$py" "$repo/soc/sg2002/scripts/build-portrait-edid.py" --profile hd --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-portrait-720x1280.bin"
"$py" "$repo/soc/sg2002/scripts/build-portrait-edid.py" --profile max --input "$e/E21_NanoKVM.bin" --output "$e/NanoKVM-portrait-1440x2560.bin"
"$py" "$repo/soc/sg2002/scripts/build-portrait-edid.py" --rates --input "$e/E21_NanoKVM.bin" --output "$e/portrait-rates"
"$py" "$repo/soc/sg2002/scripts/build-wide-monitor-edids.py" --input "$e/E21_NanoKVM.bin" --output "$e/wide-rates"
cp "$e/NanoKVM-QHD30.bin" "$e"/NanoKVM-portrait-*.bin "$e"/portrait-rates/NanoKVM-portrait-*.bin "$e"/monitor-profiles/NanoKVM-monitor-*.bin \
    "$e"/monitor-profiles/NanoKVM-cube-monitor-*.bin "$e"/wide-rates/NanoKVM-monitor-*.bin "$dest/"
cp "$e/monitor-profiles/NanoKVM-monitor-auto.bin" "$dest/NanoKVM-final-video-profiles.bin"
cp "$e/E21_NanoKVM.bin" "$dest/NanoKVM-stock.bin"
# Last, so the generator chain keeps its pinned inputs: every profile but
# the stock one lets the source send full-range RGB.
find "$dest" -name 'NanoKVM-*.bin' ! -name NanoKVM-stock.bin -print0 |
    xargs -0 "$py" "$repo/soc/sg2002/scripts/edid-rgb-range.py"
