#!/bin/bash
# build.sh SOURCES OUTPUT: NanoKVM-Server and its helpers from the unpacked inputs of platform/sources.lock.
#
# SOURCES holds: libwebsockets/, glaze/, rapidyaml.hpp, libdatachannel/ (with deps/libjuice, deps/libsrtp,
# deps/usrsctp, deps/plog filled in), libjpeg-turbo/, libspng/, live555/, curl/, transmission/. The environment gives
# the rest:
#   CROSS     the toolchain prefix (.../riscv64-buildroot-linux-musl-)
#   CFLAGS    the server CPU profile (scripts/nanokvm_cpu_profile.py server: -O2)
#             Link-time optimization and the recorded execution profile (profile/README.md) are added here,
#             for the server and its static libraries alike.
#   PGO       unset: optimize with the recorded profile; "generate": the instrumented server that records one;
#             "none": no profile. With NANOKVM_LLVM_SDK the profile is profile/llvm/server.proftext.xz (or PGO_PROFILE),
#             and unset means none while there is none
#   LTO       with NANOKVM_LLVM_SDK: none, thin or full (GCC always uses its own LTO)
#   PROFDATA  with NANOKVM_LLVM_SDK and a profile: llvm-profdata of the compiler's LLVM version
#   OPENSSL   the nanokvm-openssl build (include/, libssl.so, libcrypto.so)
#   ZLIB      the zlib-ng build of the tools step (zlib.h, libz.so)
#   NATIVE    the native capture libraries (libkvm.so, libkvm_mmf.so)
#   CMAKE     cmake; ninja is used for every build
#   JOBS      parallel jobs
# OUTPUT gets NanoKVM-Server and the helpers, stripped, and the dependency builds below OUTPUT/deps.
set -euo pipefail
src=$(realpath "$1") out=$2
here=$(cd "$(dirname "$0")" && pwd)
: "${CROSS:?}" "${CFLAGS:?}" "${OPENSSL:?}" "${ZLIB:?}" "${NATIVE:?}" "${CMAKE:=cmake}" "${JOBS:=4}"
mkdir -p "$out/deps"
out=$(realpath "$out")
deps=$out/deps
# Every tree the compiler reads is reached through OUTPUT/tree, and relpath-cc.sh turns the paths below OUTPUT on
# a compiler command line into relative ones. The compiler then sees no directory of this build or of the
# toolchain: the same sources give the same server wherever they and the toolchain lie, and the recorded execution
# profile (profile/), which names a static function by a hash of its source file's path, fits every build.
tree=$out/tree
mkdir -p "$tree"
ln -sfn "$src" "$tree/src"
ln -sfn "$here" "$tree/server-cpp"
ln -sfn "$(realpath "$here/../soc/sg2002/support/additional/kvm/include")" "$tree/kvm-include"
ln -sfn "$(realpath "$OPENSSL")" "$tree/openssl"
ln -sfn "$(realpath "$ZLIB")" "$tree/zlib"
ln -sfn "$(realpath "$NATIVE")" "$tree/native"
if [[ -n ${NANOKVM_LLVM_SDK:-} ]]; then
    # Clang's execution profile (pgo/README.md): profile/llvm/server.proftext.xz, the text form llvm-profdata merges,
    # read when it is there; GCC's profile/server.gcda.tar.xz is not for this compiler.
    llvm_profile=${PGO_PROFILE:-$here/profile/llvm/server.proftext.xz}
    [[ -n ${PGO:-} ]] || { [[ -f $llvm_profile ]] && PGO=use || PGO=none; }
    # LTO: none, thin or full, for the server and its static libraries alike (soc/sg2002/cpu-profile.json
    # llvm_server_lto). The compile options reach the link through CMAKE_*_FLAGS.
    case ${LTO:-none} in
        none) ;;
        thin|full) CFLAGS="$CFLAGS -flto=$LTO" ;;
        *) echo "LTO=$LTO: use none, thin or full" >&2; exit 2 ;;
    esac
else
# The compiler's own header directories (the C library, libstdc++, GCC's) lie where the toolchain is installed.
# relpath-cc.sh names them instead through OUTPUT/tree/sdk: -nostdinc and these lists. The order is the one of a
# toolchain used where it was built, GCC's own directory last (as GCC is configured for musl); a toolchain moved
# after its build puts that directory before the C library's, and would read stdarg.h and stdint.h from it.
sdk=$(realpath "$(dirname "${CROSS}gcc")/..")
ln -sfn "$sdk" "$tree/sdk"
for lang in c c++; do
    # shellcheck disable=SC2086
    "${CROSS}gcc" $CFLAGS -x$lang -E -v /dev/null 2>&1 | sed -n '/^#include <...> search starts here:/,/^End of search list/p' |
        sed '1d;$d' | while read -r dir; do
            dir=$(realpath "$dir")
            case $dir in "$sdk"/*) echo "$tree/sdk${dir#"$sdk"}" ;; *) echo "server: header directory $dir is outside $sdk" >&2; exit 1 ;; esac
        done > "$deps/sysinclude.$lang.found"
    { grep -v '/lib/gcc/[^/]*/[^/]*/include$' "$deps/sysinclude.$lang.found"; grep '/lib/gcc/[^/]*/[^/]*/include$' "$deps/sysinclude.$lang.found"; } > "$deps/sysinclude.$lang"
    [ "$(wc -l < "$deps/sysinclude.$lang")" = "$(wc -l < "$deps/sysinclude.$lang.found")" ] && grep -q '/lib/gcc/' "$deps/sysinclude.$lang"
done
sysroot=$(realpath "$("${CROSS}gcc" -print-sysroot)")
cross_tree=$tree/sdk/bin/$(basename "${CROSS}gcc" -gcc)
launcher="$here/relpath-cc.sh;$out"
CFLAGS="$CFLAGS -flto=$JOBS -fprofile-prefix-path=$out"
fi
src=$tree/src OPENSSL=$tree/openssl ZLIB=$tree/zlib NATIVE=$tree/native
# Whole-program optimization, with the profile unless PGO says otherwise:
#   unset     optimize with the recorded profile
#   generate  the instrumented server that records one (profile/README.md)
#   none      no profile
case "${NANOKVM_LLVM_SDK:+llvm-}${PGO:-use}" in
    llvm-use)
        rm -rf "$out/profile"; mkdir -p "$out/profile"
        # The profile names static functions by their source paths below the output directory (pgo/components/
        # server.py portable_names): this build's own.
        xz -dc "$llvm_profile" | sed -E "s|^((tree\|build)/[^;]*;)|$out/\\1|" > "$out/profile/server.proftext"
        # Without main: each program of the build has its own, and the profile holds the recorded programs' (which
        # run it once).
        "${PROFDATA:?the llvm-profdata of this compiler}" merge --no-function='^main$' -o "$out/profile/server.profdata" "$out/profile/server.proftext"
        # As with GCC, a function whose control flow changed is compiled as without a profile; the compiler warns,
        # and the build moves those warnings to profile-fit.txt and counts them into profile-fit.json (below).
        CFLAGS="$CFLAGS -fprofile-use=$out/profile/server.profdata" ;;
    llvm-generate)
        # Every program writes its counters to /var/tmp/nkos-pgo when it exits, one file per program (%m), merged
        # over its runs; counters updated atomically (the server's threads).
        export CCACHE_DISABLE=1
        CFLAGS="$CFLAGS -fprofile-generate=/var/tmp/nkos-pgo -fprofile-update=atomic"
        pgo_seed=-DNKOS_PGO_SEED=ON ;;
    llvm-none) ;;
    use)
        rm -rf "$out/profile"; mkdir -p "$out/profile"
        # PGO_PROFILE: another recording to build with (pgo/README.md, a candidate before it replaces this one).
        tar -xJf "${PGO_PROFILE:-$here/profile/server.gcda.tar.xz}" -C "$out/profile"
        # A function whose control flow changed since the recording has no counts and is compiled as without a
        # profile, as is a unit the recording did not run; a function whose lines only moved keeps its counts. The
        # compiler says which (warnings, not errors) and the build counts them into profile-fit.json below.
        # -fprofile-use turns the loop vectorizer on unless it is switched off by its own name: the profile's
        # -fno-tree-vectorize does not count for it. Compiler vectorization stays off (XTheadVector).
        CFLAGS="$CFLAGS -fprofile-use -fprofile-dir=$out/profile -fprofile-correction -Wmissing-profile -Wno-error=missing-profile -Wno-error=coverage-mismatch -fno-tree-loop-vectorize" ;;
    generate)
        # Counters only (the toolchain's libgcov has no thread-safe value profilers), updated atomically.
        # An object names its counters' file after its own path, but ccache keys it by source and options only: a
        # unit shared with a helper program would come from the cache under the helper's name. (With -fprofile-use
        # ccache does not find the profile under its mangled name and compiles without caching.)
        export CCACHE_DISABLE=1
        CFLAGS="$CFLAGS -fprofile-generate -fprofile-update=atomic -fno-profile-values -fprofile-dir=/var/tmp/nkos-pgo"
        # And the torrent scenario's seeder (pgo/README.md).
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

if [[ -n ${NANOKVM_LLVM_SDK:-} ]]; then
    toolchain=$NANOKVM_LLVM_SDK/toolchain.cmake
else
toolchain=$deps/toolchain.cmake
cat > "$toolchain" <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR riscv64)
set(CMAKE_C_COMPILER $cross_tree-gcc)
set(CMAKE_CXX_COMPILER $cross_tree-g++)
# The static libraries hold compiler bytecode, which only the plugin-aware archiver indexes.
set(CMAKE_AR $cross_tree-gcc-ar)
set(CMAKE_RANLIB $cross_tree-gcc-ranlib)
# The launcher runs every compile and every link: the link passes the same options to the link-time compiler.
set(CMAKE_C_COMPILER_LAUNCHER "$launcher")
set(CMAKE_CXX_COMPILER_LAUNCHER "$launcher")
set(CMAKE_C_LINKER_LAUNCHER "$launcher")
set(CMAKE_CXX_LINKER_LAUNCHER "$launcher")
set(CMAKE_SYSROOT $tree/sdk${sysroot#"$sdk"})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
# The optimization level is the profile's, in CFLAGS: Release only adds NDEBUG (by default it appends -O3 after it).
set(CMAKE_C_FLAGS_RELEASE "-DNDEBUG" CACHE STRING "")
set(CMAKE_CXX_FLAGS_RELEASE "-DNDEBUG" CACHE STRING "")
EOF
# The patches of each library, in name order (libdatachannel's also patch its libjuice).
fi
patches() {
    local dir=$1 p
    for p in "$here/patches/$2"/*.patch; do
        [ -f "$p" ] || continue
        patch -d "$dir" -p1 -s -N < "$p"
    done
}

if [[ -n ${NANOKVM_LLVM_SDK:-} ]]; then patches "$src/glaze" glaze; patches "$src" rapidyaml; fi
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
# Scalar: its RISC-V vector code needs RVV 1.0, the C906 has 0.7.1.
NANOKVM_WERROR=0 "$CMAKE" -S "$src/libjpeg-turbo" -B "$deps/turbo.build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
    -DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS=$CFLAGS ${NKOS_OPT_TURBO:-}" -DWITH_SIMD=OFF -DENABLE_SHARED=OFF -DWITH_TURBOJPEG=ON \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_PREFIX="$deps/turbo" > "$deps/turbo.log" 2>&1 \
    || { tail -20 "$deps/turbo.log" >&2; exit 1; }
ninja -C "$deps/turbo.build" -j "$JOBS" install >> "$deps/turbo.log" 2>&1 || { tail -20 "$deps/turbo.log" >&2; exit 1; }
[ -d "$deps/turbo/lib" ] || ln -s lib64 "$deps/turbo/lib"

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
ln -sfn ../../tree/src/libspng/spng "$out/build/ext/spng"
NANOKVM_WERROR=0 "$CMAKE" -S "$tree/server-cpp" -B "$out/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_C_FLAGS=$CFLAGS" "-DCMAKE_CXX_FLAGS=$CFLAGS" \
    -DLWS_ROOT="$deps/lws" -DOPENSSL_ROOT="$OPENSSL" -DGLAZE_ROOT="$src/glaze" -DRYML_HEADER="$src/rapidyaml.hpp" \
    -DKVM_INCLUDE="$tree/kvm-include" -DKVM_LIB_DIR="$NATIVE" -DTURBOJPEG_ROOT="$deps/turbo" \
    -DSPNG_SRC="$out/build/ext/spng" -DZLIB_ROOT="$ZLIB" -DCURL_INCLUDE="$src/curl/include" -DCURL_LIB="$curl_lib" \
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
    if [[ -n ${NANOKVM_LLVM_SDK:-} ]]; then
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
    else
    dropped=$(cat "${logs[@]}" | grep -c -e 'does not match its profile data' -e 'profile data may be corrupted' || true)
    moved=$(cat "${logs[@]}" | grep -c 'source locations for function .* have changed' || true)
    missing=$(cat "${logs[@]}" | grep -c 'profile count data file not found' || true)
    # The provenance of the profile this build read: the manifest next to it when that manifest names this very file
    # (by its SHA-256); otherwise unknown (a candidate given by PGO_PROFILE without its manifest).
    profile_used=${PGO_PROFILE:-$here/profile/server.gcda.tar.xz}
    fi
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
shown = next((f'server-cpp/profile/{n}' for n in ('server.gcda.tar.xz', 'llvm/server.proftext.xz')
              if profile.endswith(f'server-cpp/profile/{n}')), profile)
print(json.dumps({'component': 'server', 'profile': shown, 'profile_sha256': digest,
                  'recorded': (rec.get('source') or 'unknown')[:10], 'dropped': dropped, 'moved': moved,
                  'units_without_profile': missing, 'functions_ran': ran,
                  'stale': bool(ran) and dropped * 10 > ran}))
PY
    log "profile fit: $dropped functions without counts, $moved with moved lines, $missing units without a profile"
fi
