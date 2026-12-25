# shellcheck shell=bash
# Sourced by build-libs.sh and build.sh (its header describes the environment): the sources, compiler options and
# execution profile both use.
set -euo pipefail
src=$(realpath "$1") out=$2
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
source "$here/../scripts/check.sh"
: "${NANOKVM_LLVM_SDK:?}" "${CROSS:?}" "${CFLAGS:?}" "${OPENSSL:?}" "${ZLIB:?}" "${CMAKE:=cmake}" "${JOBS:=4}"
mkdir -p "$out/deps"
out=$(realpath "$out")
deps=$out/deps
# Every tree the compiler reads is reached through OUTPUT/tree: the recorded execution profile names a static
# function by its source path below OUTPUT, which pgo/components/server.py makes relative and the build below makes
# this build's again.
tree=$out/tree
mkdir -p "$tree"
ln -sfn "$src" "$tree/src"
ln -sfn "$(realpath "$OPENSSL")" "$tree/openssl"
ln -sfn "$(realpath "$ZLIB")" "$tree/zlib"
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
src=$tree/src OPENSSL=$tree/openssl ZLIB=$tree/zlib
# Whole-program optimization, with the profile unless PGO says otherwise:
#   unset     optimize with the recorded profile
#   generate  the instrumented server that records one (profile/README.md)
#   none      no profile
case $PGO in
    use)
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

# libtransmission and nkos-torrent, at the torrent profile's level (soc/sg2002/cpu-profile.json torrent_optimization), after the server's in CFLAGS.
torrent_opt=$(level "${TORRENT_CFLAGS:--O3}")
toolchain=$NANOKVM_LLVM_SDK/toolchain.cmake
# The patches of each library, in name order (libdatachannel's also patch its libjuice).
patches() {
    local dir=$1 p
    for p in "$here/patches/$2"/*.patch; do
        [ -f "$p" ] || continue
        patch -d "$dir" -p1 -s -N < "$p"
    done
}
