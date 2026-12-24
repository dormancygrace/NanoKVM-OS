#!/bin/bash
# Build NanoKVM-Server for the NanoKVM Pro (AX630C) in OUT, with the libraries of the other components there.
#   build-server.sh OUT libs      the libraries linked into it, from the sources the SG2002 build pins
#   build-server.sh OUT server    the server and its helpers, OUT/server-out
#   build-server.sh OUT ipp       the USB printer's helpers, OUT/ipp
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath "${1:?server output directory}")
sdk=$out/sdk
source "$here/functions.sh"
# As on the SG2002: link-time optimization, and -O3 for the libraries of WebRTC and JPEG (soc/sg2002/cpu-profile.json);
# -Os for the rest is for the small caches of the C906. No execution profile: it is recorded on an SG2002
# (server-cpp/profile), and there is no Pro to record one on yet.
export WEBRTC_CFLAGS=-O3 JPEG_CFLAGS=-O3
export NANOKVM_LLVM_SDK=$sdk CROSS=llvm- CFLAGS=-O2 PGO=none LTO=${SERVER_LTO:-full} OPENSSL=$out/openssl ZLIB=$out/zlib
export CMAKE=$(command -v cmake) JOBS=$(nproc)
case $2 in
    libs)
        fetch libwebsockets glaze rapidyaml libjpeg-turbo libspng xz zstd live555 curl transmission \
            libdatachannel libjuice libsrtp usrsctp plog
        # prepare_server unpacks into server/src below out.
        prepare_server
        JPEG_SIMD=ON bash "$repo/server-cpp/build-libs.sh" "$out/server/src" "$out/server-out" ;;
    server) NKOS_SOC=ax630c bash "$repo/server-cpp/build.sh" "$out/server/src" "$out/server-out" ;;
    ipp)
        fetch cups
        prepare_cups
        bash "$repo/server-cpp/build-ipp.sh" "$out/cups" "$out/ipp" ;;
    *) sed -n 2,5p "$0" >&2; exit 2 ;;
esac
