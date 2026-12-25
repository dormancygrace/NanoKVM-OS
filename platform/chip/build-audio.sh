#!/bin/bash
# build-audio.sh CHIP OUT: usb-audio-capture in OUT/native.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
chip=$1 out=$(realpath "${2:?server output directory}")
sdk=$out/sdk
source "$here/functions.sh"
mkdir -p "$out/native"
# The USB and HDMI audio helper (/kvmapp/system/bin/usb-audio-capture): the
# SG2002 encodes Opus on its small core. A chip without one encodes on the CPU:
# the helper is built with NANOKVM_OPUS_CPU against libopus with its NEON code.
fetch opus tinyalsa
opus=$out/opus
rm -rf "$opus"
mkdir -p "$opus/src"
tar -xzf "$(archive opus)" -C "$opus/src" --strip-components=1
cmake -S "$opus/src" -B "$opus/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$sdk/toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$opus/install" -DBUILD_SHARED_LIBS=OFF \
    -DOPUS_BUILD_PROGRAMS=OFF -DOPUS_BUILD_TESTING=OFF -DOPUS_INSTALL_PKG_CONFIG_MODULE=OFF \
    -DOPUS_INSTALL_CMAKE_CONFIG_MODULE=OFF >/dev/null
cmake --build "$opus/build" >/dev/null
cmake --install "$opus/build" >/dev/null
tiny=$out/tinyalsa
rm -rf "$tiny" "$tiny.git"
unpack_git tinyalsa . "$tiny"
"$sdk/cc" -O2 -Wall -Wextra -Werror -static -DNANOKVM_OPUS_CPU -I"$tiny/include" -I"$tiny/src" \
    -I"$opus/install/include/opus" "$repo/parts/usb-audio-capture/capture.c" \
    "$tiny/src/"{pcm,pcm_hw,limits,snd_card_plugin}.c "$opus/install/lib/libopus.a" -lm \
    -o "$out/native/usb-audio-capture"
llvm-strip "$out/native/usb-audio-capture"
