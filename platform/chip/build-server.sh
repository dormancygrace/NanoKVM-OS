#!/bin/bash
# Build NanoKVM-Server for a chip in OUT, with the libraries of the other components there.
#   build-server.sh CHIP OUT libs      the libraries linked into it, from the sources the SG2002 build pins
#   build-server.sh CHIP OUT server    the server and its helpers, OUT/server-out
#   build-server.sh CHIP OUT ipp       the USB printer's helpers, OUT/ipp
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
chip=$1 out=$(realpath "${2:?server output directory}")
sdk=$out/sdk
source "$here/functions.sh"
# The execution profile recorded for this chip (pgo/README.md), if there is one: server-cpp's own is the SG2002's.
profile=$repo/soc/$chip/profile/server/server.proftext.xz
[ -n "${PGO_PROFILE:-}" ] || [ ! -f "$profile" ] || export PGO_PROFILE=$profile
[ -n "${PGO:-}" ] || PGO=${PGO_PROFILE:+use}
[ "${PGO:-none}" != use ] || : "${PGO_PROFILE:?no profile is recorded for this chip}"
# Link-time optimization, as on the SG2002; -Os is for the small caches of the C906.
export NANOKVM_LLVM_SDK=$sdk CROSS=llvm- CFLAGS=-O2 PGO=${PGO:-none} LTO=full OPENSSL=$out/openssl ZLIB=$out/zlib
export PROFDATA=$(command -v llvm-profdata) CMAKE=$(command -v cmake) JOBS=$(nproc)
case $3 in
    libs)
        fetch libwebsockets glaze rapidyaml libjpeg-turbo libspng xz zstd live555 curl transmission \
            libdatachannel libjuice libsrtp usrsctp plog
        # prepare_server unpacks into server/src below out.
        prepare_server
        JPEG_SIMD=ON bash "$repo/server-cpp/build-libs.sh" "$out/server/src" "$out/server-out" ;;
    server) NKOS_SOC=$chip bash "$repo/server-cpp/build.sh" "$out/server/src" "$out/server-out" ;;
    ipp)
        fetch cups
        prepare_cups
        bash "$repo/server-cpp/build-ipp.sh" "$out/cups" "$out/ipp" ;;
    *) sed -n 2,5p "$0" >&2; exit 2 ;;
esac
