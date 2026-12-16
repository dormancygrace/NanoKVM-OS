#!/bin/bash
# pgo/build-libs.sh MODE OUTPUT: musl, OpenSSL and zlib-ng built as the platform build builds them
# (scripts/build-musl.sh, scripts/build-openssl.py, scripts/build-zlib-ng.sh), for pgo.py record and measure libs.
#   MODE  generate: instrumented (each process writes its counters under /var/tmp/nkos-pgo/{musl,openssl,zlib});
#         use: with the committed profiles (or MUSL_PROFILE, OPENSSL_PROFILE, ZLIB_PROFILE); none: without.
# The environment:
#   TOOLCHAIN  buildroot-output/host of a platform build (bin/riscv64-buildroot-linux-musl-gcc, bin/cmake)
#   DOWNLOADS  that build's download cache (the archives platform/sources.lock names; default
#              ~/build/nanokvm-os/cache/downloads)
#   JOBS       parallel jobs
# OUTPUT gets the libraries, with-libs and the server's wrapper (pgo/libs), the build logs and, with profiles, each
# library's profile-fit.json.
set -euo pipefail
mode=$1 out=$2
repo=$(cd "$(dirname "$0")/.." && pwd)
: "${TOOLCHAIN:?buildroot-output/host of a platform build}" "${DOWNLOADS:=$HOME/build/nanokvm-os/cache/downloads}"
: "${JOBS:=$(nproc)}"
case $mode in generate|use|none) ;; *) echo "MODE: generate, use or none" >&2; exit 2 ;; esac
cross=$TOOLCHAIN/bin/riscv64-buildroot-linux-musl-
lock() { awk -v n="$1" '$1 == n' "$repo/platform/sources.lock"; }
apply() { local p; for p in "$2"/*.patch; do patch -s -p1 --fuzz=0 -d "$1" < "$p"; done; }
rm -rf "$out"
mkdir -p "$out/src"
out=$(realpath "$out")

# musl
archive=$(lock musl | awk '{ print $2 }'); archive=${archive##*/}
mkdir -p "$out/src/musl"
tar -xzf "$DOWNLOADS/$archive" -C "$out/src/musl" --strip-components=1
apply "$out/src/musl" "$repo/platform/musl"
apply "$out/src/musl" "$repo/soc/sg2002/musl"
echo "$archive" | sed -E 's/^musl-([0-9.]+)\.tar\.gz$/\1/' > "$out/src/musl/VERSION"
CROSS="$cross" JOBS="$JOBS" PGO="$mode" PGO_PROFILE="${MUSL_PROFILE:-}" \
    bash "$repo/scripts/build-musl.sh" "$out/src/musl" "$out/musl"

# OpenSSL
archive=$(lock openssl | awk '{ print $2 }')
python3 "$repo/scripts/build-openssl.py" --archive "$DOWNLOADS/${archive##*/}" --output "$out/openssl" \
    --cross-prefix "$cross" --jobs "$JOBS" --pgo "$mode" ${OPENSSL_PROFILE:+--pgo-profile "$OPENSSL_PROFILE"} \
    > "$out/openssl.log" 2>&1 || { tail -20 "$out/openssl.log" >&2; exit 1; }

# zlib-ng
scratch=$(mktemp -d)
tar -xf "$DOWNLOADS/zlib-ng.tar" -C "$scratch"
mkdir -p "$out/src/zlib-ng"
cp -rL "$scratch/." "$out/src/zlib-ng/"
rm -rf "$scratch"
apply "$out/src/zlib-ng" "$repo/soc/sg2002/zlib-ng"
CROSS="$cross" CMAKE="$TOOLCHAIN/bin/cmake" CPU_FLAGS="$(python3 "$repo/scripts/nanokvm_cpu_profile.py" userspace)" \
    JOBS="$JOBS" PGO="$mode" PGO_PROFILE="${ZLIB_PROFILE:-}" \
    bash "$repo/scripts/build-zlib-ng.sh" "$out/src/zlib-ng" "$out/zlib"

cp "$out/musl/ld-musl-riscv64.so.1" "$out/openssl/runtime/usr/lib/libcrypto.so.3" \
    "$out/openssl/runtime/usr/lib/libssl.so.3" "$out/zlib/libz.so.1.3.2.zlib-ng" \
    "$repo/pgo/libs/with-libs" "$out/"
cp "$repo/pgo/libs/server-with-libs" "$out/NanoKVM-Server"
for f in musl/profile-fit.json openssl/profile-fit.json zlib/profile-fit.json; do
    [ -f "$out/$f" ] && head -1 "$out/$f"
done
ls -l "$out" | grep -v '^d\|^total'
