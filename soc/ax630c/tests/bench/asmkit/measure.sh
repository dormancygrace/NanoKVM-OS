#!/bin/sh
# Compares the installed libraries with the new ones in this directory. Installs nothing. About a minute.
# Run on an otherwise idle device: sh measure.sh > result.txt
cd "$(dirname "$0")" || exit 1
echo "== $(uname -r), $(openssl version)"; cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null
for side in installed new; do
    case $side in
        installed) loader=/lib/ld-musl-aarch64.so.1 libs=/usr/lib bin=/usr/bin/openssl ;;
        new) loader=./ld-musl-aarch64.so.1 libs=. bin=./openssl ;;
    esac
    echo "== strings, $side"; taskset 2 "$loader" ./strbench
    # The installed C library in both cases, so that only OpenSSL differs.
    echo "== openssl, $side"
    speed() { LD_LIBRARY_PATH=$libs taskset 2 "$bin" speed -seconds 2 "$@" 2>/dev/null | tail -n 3; }
    speed -bytes 1216 -evp aes-128-gcm
    speed -bytes 16384 -evp aes-128-gcm
    speed ecdhx25519
    speed ML-KEM-768
    speed X25519
done
