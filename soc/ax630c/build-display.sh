#!/bin/bash
# build-display.sh OUT: the board service with the mini-display in OUT/kvm_system.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath "${1:?server output directory}")
sdk=$out/sdk
repo=$(cd "$here/../.." && pwd)
source "$repo/scripts/check.sh"
# The board service, kvm_system, from the SG2002's sources, with the
# mini-display's status and knob menu (display/) in place of its OLED pages,
# and without its I2C, button and Wi-Fi setup parts (NKOS_PANEL_FB).
ks=$repo/soc/sg2002/support/kvm_system/main kb=$out/kvm_system
rm -rf "$kb" && mkdir -p "$kb"
inc=(-I"$ks/include" -I"$repo/soc/sg2002/support/additional/kvm/include" -I"$here/display")
for d in "$ks"/lib/*/; do inc+=(-I"$d"); done
objs=()
for s in $(find "$ks" -name '*.c' -o -name '*.cpp' | grep -v /oled_detect.cpp | sort) \
    "$repo/soc/sg2002/support/additional/kvm/src/vi_state_shared.cpp" "$here"/display/*.cpp; do
    o=$kb/$(basename "${s%.*}").o
    case $s in
    *.c) "$sdk/cc" -std=gnu11 -O2 -Wall -Wextra -ffunction-sections -fdata-sections -DNANOKVM_OS -DNKOS_PANEL_FB "${inc[@]}" -c "$s" -o "$o" ;;
    *) "$sdk/cxx" -std=gnu++17 -O2 -Wall -Wextra -ffunction-sections -fdata-sections -DNANOKVM_OS -DNKOS_PANEL_FB "${inc[@]}" -c "$s" -o "$o" ;;
    esac
    objs+=("$o")
done
"$sdk/cxx" "${objs[@]}" -static -pthread -Wl,--gc-sections -Wl,-z,defs -o "$kb/kvm_system"
llvm-nm "$kb/kvm_system" | check_absent 'kvm_system: I2C code in the Pro build' -i i2c
llvm-strip "$kb/kvm_system"
