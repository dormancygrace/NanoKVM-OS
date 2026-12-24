#!/bin/bash
# build-libs.sh SOURCES OUTPUT: the libraries NanoKVM-Server links, into OUTPUT/deps, with the environment of
# build.sh. It also applies the patches of the libraries that are compiled with the server (glaze, rapidyaml,
# live555). A change of the server alone keeps these.
source "$(dirname "$0")/build-common.sh"
if [ "$PGO" = use ]; then
    rm -rf "$out/profile"; mkdir -p "$out/profile"
    # The profile names static functions by their source paths below the output directory (pgo/components/
    # server.py portable_names): this build's own.
    xz -dc "$llvm_profile" | sed -E "s|^((tree\|build)/[^;]*;)|$out/\\1|" > "$out/profile/server.proftext"
    # Without main: each program of the build has its own, and the profile holds the recorded programs' (which
    # run it once).
    "${PROFDATA:?the llvm-profdata of this compiler}" merge --no-function='^main$' -o "$out/profile/server.profdata" "$out/profile/server.proftext"
fi

patches "$src/glaze" glaze
patches "$src" rapidyaml
log libwebsockets
patches "$src/libwebsockets" libwebsockets
PATH=$(dirname "$CMAKE"):$PATH bash "$here/build-libwebsockets.sh" "$src/libwebsockets" "$deps/lws" "$toolchain" "$OPENSSL" "$CFLAGS ${NKOS_OPT_LWS:-}"

log libdatachannel
patches "$src/libdatachannel" libdatachannel
NANOKVM_WERROR=0 "$CMAKE" -S "$src/libdatachannel" -B "$deps/ldc.build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
    -DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS=$CFLAGS ${NKOS_OPT_LDC:-}" "-DCMAKE_CXX_FLAGS=$CFLAGS ${NKOS_OPT_LDC:-}" -DCMAKE_INSTALL_PREFIX="$deps/ldc" \
    -DBUILD_SHARED_LIBS=OFF -DUSE_GNUTLS=OFF -DUSE_MBEDTLS=OFF -DUSE_NICE=OFF -DNO_WEBSOCKET=ON -DNO_EXAMPLES=ON \
    -DNO_TESTS=ON -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DOPENSSL_ROOT_DIR="$OPENSSL" -DOPENSSL_INCLUDE_DIR="$OPENSSL/include" \
    -DOPENSSL_SSL_LIBRARY="$OPENSSL/libssl.so" -DOPENSSL_CRYPTO_LIBRARY="$OPENSSL/libcrypto.so" > "$deps/ldc.log" 2>&1 \
    || { tail -30 "$deps/ldc.log" >&2; exit 1; }
ninja -C "$deps/ldc.build" -j "$JOBS" install >> "$deps/ldc.log" 2>&1 || { grep -E "error|FAILED" "$deps/ldc.log" | head -20 >&2; exit 1; }
mkdir -p "$deps/ldc/lib"
find "$deps/ldc.build" -name '*.a' -exec cp {} "$deps/ldc/lib/" \;

log libjpeg-turbo
patches "$src/libjpeg-turbo" libjpeg-turbo
# Require NEON on the Pro. The C906 has RVV 0.7.1, not the required 1.0.
target=$("$NANOKVM_LLVM_SDK/bb-clang" -dumpmachine)
jpeg_simd=OFF
case $target in
    aarch64-*) jpeg_simd=ON ;;
esac
NANOKVM_WERROR=0 "$CMAKE" -S "$src/libjpeg-turbo" -B "$deps/turbo.build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
    -DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS=$CFLAGS ${NKOS_OPT_TURBO:-}" -DWITH_SIMD="$jpeg_simd" -DREQUIRE_SIMD="$jpeg_simd" -DENABLE_SHARED=OFF -DWITH_TURBOJPEG=ON \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_PREFIX="$deps/turbo" > "$deps/turbo.log" 2>&1 \
    || { tail -20 "$deps/turbo.log" >&2; exit 1; }
ninja -C "$deps/turbo.build" -j "$JOBS" install >> "$deps/turbo.log" 2>&1 || { tail -20 "$deps/turbo.log" >&2; exit 1; }
[ -d "$deps/turbo/lib" ] || ln -s lib64 "$deps/turbo/lib"

log "liblzma and libzstd (the decoders of compressed images)"
PATH=$(dirname "$CMAKE"):$PATH bash "$here/build-unpack.sh" "$src/xz" "$src/zstd" "$deps/unpack" "$CFLAGS" "$toolchain"

log "libcurl (to link against; the image's libcurl.so.4 runs)"
NANOKVM_WERROR=0 "$CMAKE" -S "$src/curl" -B "$deps/curl.build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SHARED_LIBS=ON -DBUILD_STATIC_LIBS=OFF -DBUILD_CURL_EXE=OFF -DBUILD_TESTING=OFF -DBUILD_LIBCURL_DOCS=OFF \
    -DBUILD_MISC_DOCS=OFF -DENABLE_CURL_MANUAL=OFF -DCURL_USE_OPENSSL=OFF -DCURL_ENABLE_SSL=OFF -DCURL_USE_LIBPSL=OFF \
    -DCURL_USE_LIBSSH2=OFF -DUSE_NGHTTP2=OFF -DCURL_BROTLI=OFF -DCURL_ZSTD=OFF -DCURL_ZLIB=OFF -DUSE_LIBIDN2=OFF \
    > "$deps/curl.log" 2>&1 || { tail -20 "$deps/curl.log" >&2; exit 1; }
ninja -C "$deps/curl.build" -j "$JOBS" >> "$deps/curl.log" 2>&1 || { tail -20 "$deps/curl.log" >&2; exit 1; }
curl_lib=$(find "$deps/curl.build" -name 'libcurl.so.4' | head -1)
[ -n "$curl_lib" ]

log "libtransmission (for nkos-torrent)"
patches "$src/transmission" transmission
PATH=$(dirname "$CMAKE"):$PATH bash "$here/build-transmission.sh" "$src/transmission" "$deps/transmission" "$toolchain" \
    "$OPENSSL" "$src/curl/include" "$curl_lib" "$CFLAGS $torrent_opt"

chmod -R u+w "$src/live555"
patches "$src/live555" live555
if [ "$PGO" = use ]; then python3 "$here/profile-fit.py" "$deps/profile-fit.txt" "$deps"/*.log; fi
