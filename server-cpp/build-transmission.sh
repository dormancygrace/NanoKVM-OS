#!/bin/bash
# build-transmission.sh SOURCE OUTPUT TOOLCHAIN_FILE OPENSSL CURL_INCLUDE CURL_LIB CFLAGS: libtransmission (Transmission,
# pinned in platform/sources.lock) as nkos-torrent uses it: the static library and the static builds of its bundled
# libraries (libevent, libdeflate, libutp, dht, libpsl, libnatpmp, miniupnpc, libb64), on our OpenSSL and the
# image's libcurl; no daemon, clients, utilities, web assets, translations or tests. OUTPUT gets lib/ (every static
# library) and the source tree's headers stay where they are (include libtransmission/... from SOURCE).
set -euo pipefail
source "$(dirname "$0")/../scripts/check.sh"
src=$1 out=$2 toolchain=$3 ssl=$4 curl_include=$5 curl_lib=$6 cflags=$7
build=$out.build
rm -rf "$build" "$out"
NANOKVM_WERROR=0 cmake -S "$src" -B "$build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DCMAKE_BUILD_TYPE=Release \
  "-DCMAKE_C_FLAGS=$cflags" "-DCMAKE_CXX_FLAGS=$cflags" \
  -DENABLE_DAEMON=OFF -DENABLE_GTK=OFF -DENABLE_QT=OFF -DENABLE_MAC=OFF -DENABLE_UTILS=OFF -DENABLE_CLI=OFF \
  -DENABLE_TESTS=OFF -DENABLE_NLS=OFF -DINSTALL_WEB=OFF -DINSTALL_DOC=OFF -DINSTALL_LIB=OFF -DREBUILD_WEB=OFF \
  -DRUN_CLANG_TIDY=OFF -DENABLE_UTP=ON -DWITH_CRYPTO=openssl -DWITH_INOTIFY=OFF -DWITH_SYSTEMD=OFF \
  -DUSE_SYSTEM_EVENT2=OFF -DUSE_SYSTEM_DEFLATE=OFF -DUSE_SYSTEM_DHT=OFF -DUSE_SYSTEM_MINIUPNPC=OFF \
  -DUSE_SYSTEM_NATPMP=OFF -DUSE_SYSTEM_UTP=OFF -DUSE_SYSTEM_B64=OFF -DUSE_SYSTEM_PSL=OFF \
  -DOPENSSL_ROOT_DIR="$ssl" -DOPENSSL_INCLUDE_DIR="$ssl/include" \
  -DOPENSSL_SSL_LIBRARY="$ssl/libssl.so" -DOPENSSL_CRYPTO_LIBRARY="$ssl/libcrypto.so" \
  -DCURL_INCLUDE_DIR="$curl_include" -DCURL_LIBRARY="$curl_lib" > "$build.log" 2>&1 \
  || { tail -30 "$build.log" >&2; exit 1; }
ninja -C "$build" transmission >> "$build.log" 2>&1 || check_log "$build.log"
mkdir -p "$out/lib"
find "$build" -name '*.a' -exec cp {} "$out/lib/" \;
# Headers generated at configure time (version.h) live in the build tree.
mkdir -p "$out/include/libtransmission"
find "$build" -path '*/libtransmission/*.h' -exec cp {} "$out/include/libtransmission/" \;
ls "$out/lib"
