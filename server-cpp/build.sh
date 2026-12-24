#!/bin/bash
# build.sh SOURCES OUTPUT: NanoKVM-Server and its helpers from the unpacked inputs of platform/sources.lock.
#
# SOURCES holds: libwebsockets/, glaze/, rapidyaml.hpp, libdatachannel/ (with deps/libjuice, deps/libsrtp,
# deps/usrsctp, deps/plog filled in), libjpeg-turbo/, libspng/, xz/, zstd/, live555/, curl/, transmission/. The environment gives
# the rest:
#   NKOS_SOC  the chip: soc/$NKOS_SOC/server is its part of the server (src/device/soc.hpp)
#   NANOKVM_LLVM_SDK  the LLVM build's output directory (its toolchain.cmake, sysroot and libraries)
#   CROSS     the binary utilities' prefix (LLVM's bin/llvm-)
#   CFLAGS    the server CPU profile (scripts/nanokvm_cpu_profile.py server: -O2)
#             Link-time optimization and the recorded execution profile (profile/README.md) are added here,
#             for the server and its static libraries alike.
#   PGO       unset: optimize with the recorded profile profile/llvm/server.proftext.xz (or PGO_PROFILE) when there
#             is one; "generate": the instrumented server that records one; "none": no profile
#   LTO       none, thin or full
#   PROFDATA  with a profile: llvm-profdata of the compiler's LLVM version
#   OPENSSL   the nanokvm-openssl build (include/, libssl.so, libcrypto.so)
#   ZLIB      the zlib-ng build of the tools step (zlib.h, libz.so)
#   NATIVE    the native capture libraries (libkvm.so, libkvm_mmf.so)
#   CMAKE     cmake; ninja is used for every build
#   JOBS      parallel jobs
# OUTPUT gets NanoKVM-Server and the helpers, stripped, and the dependency builds below OUTPUT/deps.
set -euo pipefail
src=$(realpath "$1") out=$2
here=$(cd "$(dirname "$0")" && pwd)
: "${NKOS_SOC:?}" "${NANOKVM_LLVM_SDK:?}" "${CROSS:?}" "${CFLAGS:?}" "${OPENSSL:?}" "${ZLIB:?}" "${NATIVE:?}" "${CMAKE:=cmake}" "${JOBS:=4}"
mkdir -p "$out/deps"
out=$(realpath "$out")
deps=$out/deps
# Every tree the compiler reads is reached through OUTPUT/tree: the recorded execution profile names a static
# function by its source path below OUTPUT, which pgo/components/server.py makes relative and the build below makes
# this build's again.
tree=$out/tree
mkdir -p "$tree"
ln -sfn "$src" "$tree/src"
ln -sfn "$here" "$tree/server-cpp"
ln -sfn "$(realpath "$here/../soc/$NKOS_SOC/server")" "$tree/chip"
ln -sfn "$(realpath "$here/../soc/sg2002/support/additional/kvm/include")" "$tree/kvm-include"
ln -sfn "$(realpath "$OPENSSL")" "$tree/openssl"
ln -sfn "$(realpath "$ZLIB")" "$tree/zlib"
ln -sfn "$(realpath "$NATIVE")" "$tree/native"
# Clang's execution profile (pgo/README.md): profile/llvm/server.proftext.xz, the text form llvm-profdata merges,
# read when it is there.
llvm_profile=${PGO_PROFILE:-$here/profile/llvm/server.proftext.xz}
[[ -n ${PGO:-} ]] || { [[ -f $llvm_profile ]] && PGO=use || PGO=none; }
# LTO: none, thin or full, for the server and its static libraries alike (soc/sg2002/cpu-profile.json
# llvm_server_lto). The compile options reach the link through CMAKE_*_FLAGS.
case ${LTO:-none} in
    none) ;;
    thin|full) CFLAGS="$CFLAGS -flto=$LTO" ;;
    *) echo "LTO=$LTO: use none, thin or full" >&2; exit 2 ;;
esac
src=$tree/src OPENSSL=$tree/openssl ZLIB=$tree/zlib NATIVE=$tree/native
# Whole-program optimization, with the profile unless PGO says otherwise:
#   unset     optimize with the recorded profile
#   generate  the instrumented server that records one (profile/README.md)
#   none      no profile
case $PGO in
    use)
        rm -rf "$out/profile"; mkdir -p "$out/profile"
        # The profile names static functions by their source paths below the output directory (pgo/components/
        # server.py portable_names): this build's own.
        xz -dc "$llvm_profile" | sed -E "s|^((tree\|build)/[^;]*;)|$out/\\1|" > "$out/profile/server.proftext"
        # Without main: each program of the build has its own, and the profile holds the recorded programs' (which
        # run it once).
        "${PROFDATA:?the llvm-profdata of this compiler}" merge --no-function='^main$' -o "$out/profile/server.profdata" "$out/profile/server.proftext"
        # A function whose control flow changed is compiled as without a profile; the compiler warns,
        # and the build moves those warnings to profile-fit.txt and counts them into profile-fit.json (below).
        CFLAGS="$CFLAGS -fprofile-use=$out/profile/server.profdata" ;;
    generate)
        # Every program writes its counters to /var/tmp/nkos-pgo when it exits, one file per program (%m), merged
        # over its runs; counters updated atomically (the server's threads).
        export CCACHE_DISABLE=1
        CFLAGS="$CFLAGS -fprofile-generate=/var/tmp/nkos-pgo -fprofile-update=atomic"
        pgo_seed=-DNKOS_PGO_SEED=ON ;;
    none) ;;
    *) echo "PGO=$PGO: use use, generate or none" >&2; exit 2 ;;
esac
log() { printf '== server: %s\n' "$*"; }
# Libraries with a level of their own (soc/sg2002/cpu-profile.json, chosen by measurement, pgo/README.md "The
# optimization level"): libdatachannel with libjuice, libsrtp and usrsctp (webrtc_optimization, WEBRTC_CFLAGS)
# and libjpeg-turbo (jpeg_optimization, JPEG_CFLAGS); the level goes after the server's in CFLAGS. With LTO each
# function keeps the level of its own unit. NKOS_OPT_LWS, _LDC, _TURBO, _LIVE555, _SPNG set another level for a
# measurement.
level() { printf '%s\n' $1 | grep -m1 '^-O' || true; }
: "${NKOS_OPT_LDC:=$(level "${WEBRTC_CFLAGS:-}")}" "${NKOS_OPT_TURBO:=$(level "${JPEG_CFLAGS:-}")}"

toolchain=$NANOKVM_LLVM_SDK/toolchain.cmake
# The patches of each library, in name order (libdatachannel's also patch its libjuice).
patches() {
    local dir=$1 p
    for p in "$here/patches/$2"/*.patch; do
        [ -f "$p" ] || continue
        patch -d "$dir" -p1 -s -N < "$p"
    done
}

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
# At the torrent profile's level (soc/sg2002/cpu-profile.json torrent_optimization), after the server's in CFLAGS.
torrent_opt=$(level "${TORRENT_CFLAGS:--O3}")
PATH=$(dirname "$CMAKE"):$PATH bash "$here/build-transmission.sh" "$src/transmission" "$deps/transmission" "$toolchain" \
    "$OPENSSL" "$src/curl/include" "$curl_lib" "$CFLAGS $torrent_opt"

log "live555 (built with the server)"
chmod -R u+w "$src/live555"
patches "$src/live555" live555

log NanoKVM-Server
# CMake names the object of a source outside its trees by the source's full path. Reached through OUTPUT/build,
# these libraries get object names without the directories of this build.
mkdir -p "$out/build/ext"
ln -sfn ../../tree/src/live555 "$out/build/ext/live555"
ln -sfn ../../tree/chip "$out/build/ext/chip"
ln -sfn ../../tree/src/libspng/spng "$out/build/ext/spng"
NANOKVM_WERROR=0 "$CMAKE" -S "$tree/server-cpp" -B "$out/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_C_FLAGS=$CFLAGS" "-DCMAKE_CXX_FLAGS=$CFLAGS" \
    -DNKOS_SOC="$NKOS_SOC" -DREPO_DIR="$(dirname "$here")" -DCHIP_DIR="$out/build/ext/chip" -DLWS_ROOT="$deps/lws" -DOPENSSL_ROOT="$OPENSSL" -DGLAZE_ROOT="$src/glaze" -DRYML_HEADER="$src/rapidyaml.hpp" \
    -DKVM_INCLUDE="$tree/kvm-include" -DKVM_LIB_DIR="$NATIVE" -DTURBOJPEG_ROOT="$deps/turbo" \
    -DSPNG_SRC="$out/build/ext/spng" -DZLIB_ROOT="$ZLIB" -DUNPACK_ROOT="$deps/unpack" -DCURL_INCLUDE="$src/curl/include" -DCURL_LIB="$curl_lib" \
    -DLDC_ROOT="$deps/ldc" -DLIVE555_SRC="$out/build/ext/live555" \
    -DTRANSMISSION_SRC="$src/transmission" -DTRANSMISSION_ROOT="$deps/transmission" -DTORRENT_OPT="$torrent_opt" -DLIVE555_OPT="${NKOS_OPT_LIVE555:-}" -DSPNG_OPT="${NKOS_OPT_SPNG:-}" ${pgo_seed:-} > "$out/server.cmake.log" 2>&1 || { tail -30 "$out/server.cmake.log" >&2; exit 1; }
ninja -C "$out/build" -j "$JOBS" > "$out/server.log" 2>&1 || { grep -E "error|FAILED" "$out/server.log" | head -30 >&2; exit 1; }
for exe in "$out"/build/NanoKVM-Server "$out"/build/nkos-*; do
    [ -f "$exe" ] || continue
    "${CROSS}strip" --strip-unneeded --remove-section=.comment --remove-section=.note -o "$out/$(basename "$exe")" "$exe"
done
ls -l "$out"/NanoKVM-Server "$out"/nkos-*
# How well the profile fits these sources (pgo/README.md, "When to record again"): functions that lost their counts
# (control flow changed), functions whose lines only moved (counts kept), units the recording did not run.
if [ "${PGO:-use}" = use ]; then
    logs=("$out/server.log" "$deps"/*.log)
    # Clang warns once per function whose control flow changed (its counts dropped); it has no notion of moved
    # lines, nor does it name units without a profile. Those warnings say how stale the profile is, not what is
    # wrong with the code: they leave the build logs (the release build fails on any warning) for profile-fit.txt.
    python3 - "$out/profile-fit.txt" "${logs[@]}" <<'PY'
import re, sys
stale = re.compile(r'warning: .*: function control flow change detected \(hash mismatch\) .* \[-Wbackend-plugin\]$')
summary = re.compile(r'^(\d+) warnings? generated\.$')
with open(sys.argv[1], 'w') as fit:
    for path in sys.argv[2:]:
        lines, moved, kept = open(path, errors='replace').read().splitlines(), 0, []
        for line in lines:
            if stale.search(line):
                fit.write(line + '\n')
                moved += 1
                continue
            m = summary.match(line.strip())
            if m and moved:
                left = int(m.group(1)) - moved
                moved = 0
                if left <= 0:
                    continue
                line = f'{left} warning{"s" if left > 1 else ""} generated.'
            kept.append(line)
        if len(kept) != len(lines):
            open(path, 'w').write('\n'.join(kept) + '\n')
PY
    dropped=$(wc -l < "$out/profile-fit.txt")
    moved=0 missing=0
    profile_used=$llvm_profile
    python3 - "$profile_used" "$(dirname "$profile_used")/manifest.json" "$dropped" "$moved" "$missing" > "$out/profile-fit.json" <<'PY'
import hashlib, json, sys
profile, manifest, dropped, moved, missing = sys.argv[1], sys.argv[2], *map(int, sys.argv[3:])
digest = hashlib.sha256(open(profile, 'rb').read()).hexdigest()
try:
    rec = json.load(open(manifest)).get('recorded', {})
except (FileNotFoundError, ValueError):
    rec = {}
if rec.get('sha256') != digest:
    rec = {}
ran = rec.get('functions_ran') or 0
shown = 'server-cpp/profile/llvm/server.proftext.xz' if profile.endswith('server-cpp/profile/llvm/server.proftext.xz') \
    else profile
print(json.dumps({'component': 'server', 'profile': shown, 'profile_sha256': digest,
                  'recorded': (rec.get('source') or 'unknown')[:10], 'dropped': dropped, 'moved': moved,
                  'units_without_profile': missing, 'functions_ran': ran,
                  'stale': bool(ran) and dropped * 10 > ran}))
PY
    log "profile fit: $dropped functions without counts, $moved with moved lines, $missing units without a profile"
fi
