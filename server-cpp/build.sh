#!/bin/bash
# build.sh SOURCES OUTPUT: NanoKVM-Server and its helpers from the unpacked inputs of platform/sources.lock, with
# the libraries build-libs.sh made in OUTPUT.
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
#   CMAKE     cmake; ninja is used for every build
#   JOBS      parallel jobs
# OUTPUT gets NanoKVM-Server and the helpers, stripped, and the dependency builds below OUTPUT/deps.
source "$(dirname "$0")/build-common.sh"
: "${NKOS_SOC:?}"
[ -d "$deps/transmission" ] || { echo "$deps: run build-libs.sh first" >&2; exit 2; }
ln -sfn "$here" "$tree/server-cpp"
ln -sfn "$(realpath "$here/../soc/$NKOS_SOC/server")" "$tree/chip"
kvm_vision=$here/../soc/sg2002/support/additional/kvm/include
ln -sfn "$(realpath "$kvm_vision")" "$tree/kvm-include"
curl_lib=$(find "$deps/curl.build" -name 'libcurl.so.4' | head -1)
[ -n "$curl_lib" ]
# The server links a stand-in for libkvm.so with the functions of kvm_vision.h, so a change of the capture library
# alone does not rebuild the server. libkvm.py check compares the two finished files.
python3 "$here/libkvm.py" stub "$kvm_vision/kvm_vision.h" > "$out/libkvm.c"
mkdir -p "$out/native"
"$NANOKVM_LLVM_SDK/bb-clang" -shared -fPIC -Wl,-soname,libkvm.so -o "$out/native/libkvm.so" "$out/libkvm.c"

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
    -DKVM_INCLUDE="$tree/kvm-include" -DKVM_LIB_DIR="$out/native" -DTURBOJPEG_ROOT="$deps/turbo" \
    -DSPNG_SRC="$out/build/ext/spng" -DZLIB_ROOT="$ZLIB" -DUNPACK_ROOT="$deps/unpack" -DCURL_INCLUDE="$src/curl/include" -DCURL_LIB="$curl_lib" \
    -DLDC_ROOT="$deps/ldc" -DLIVE555_SRC="$out/build/ext/live555" \
    -DTRANSMISSION_SRC="$src/transmission" -DTRANSMISSION_ROOT="$deps/transmission" -DTORRENT_OPT="$torrent_opt" -DLIVE555_OPT="${NKOS_OPT_LIVE555:-}" -DSPNG_OPT="${NKOS_OPT_SPNG:-}" ${pgo_seed:-} > "$out/server.cmake.log" 2>&1 || { tail -30 "$out/server.cmake.log" >&2; exit 1; }
ninja -C "$out/build" -j "$JOBS" > "$out/server.log" 2>&1 || { grep -E -A3 "error|FAILED" "$out/server.log" | head -40 >&2; exit 1; }
for exe in "$out"/build/NanoKVM-Server "$out"/build/nkos-*; do
    [ -f "$exe" ] || continue
    "${CROSS}strip" --strip-unneeded --remove-section=.comment --remove-section=.note -o "$out/$(basename "$exe")" "$exe"
done
ls -l "$out"/NanoKVM-Server "$out"/nkos-*
# How well the profile fits these sources (pgo/README.md, "When to record again"): functions that lost their counts
# (control flow changed), functions whose lines only moved (counts kept), units the recording did not run.
if [ "${PGO:-use}" = use ]; then
    python3 "$here/profile-fit.py" "$out/profile-fit.txt" "$out/server.log"
    cat "$deps/profile-fit.txt" >> "$out/profile-fit.txt"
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
