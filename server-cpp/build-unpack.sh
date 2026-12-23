#!/bin/bash
# build-unpack.sh XZ_SOURCE ZSTD_SOURCE OUTPUT CFLAGS [TOOLCHAIN_FILE]: the decoders of compressed images
# (src/storage/unpack.cpp), liblzma and libzstd (pinned in platform/sources.lock), as static libraries without their
# encoders, threads and programs. Without a toolchain file they are built for the host (tests/run.sh). OUTPUT gets
# include/ and lib/.
set -euo pipefail
xz=$1 zstd=$2 out=$3 cflags=$4 toolchain=${5:-}
rm -rf "$out" "$out.xz.build" "$out.zstd.build"
common=(-G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS=$cflags" "-DCMAKE_INSTALL_PREFIX=$out"
  -DCMAKE_INSTALL_LIBDIR=lib)
[ -z "$toolchain" ] || common+=("-DCMAKE_TOOLCHAIN_FILE=$toolchain")
library() {
  local name=$1 source=$2 build=$out.$1.build
  shift 2
  { NANOKVM_WERROR=0 cmake -S "$source" -B "$build" "${common[@]}" "$@" && ninja -C "$build" install; } \
    > "$build.log" 2>&1 || { tail -30 "$build.log" >&2; exit 1; }
  rm -rf "$build"
}
library xz "$xz" -DBUILD_SHARED_LIBS=OFF -DXZ_ENCODERS= -DXZ_THREADS=no -DXZ_NLS=OFF -DXZ_DOC=OFF \
  -DXZ_LZIP_DECODER=OFF -DXZ_MICROLZMA_ENCODER=OFF -DXZ_MICROLZMA_DECODER=OFF \
  -DXZ_TOOL_XZ=OFF -DXZ_TOOL_XZDEC=OFF -DXZ_TOOL_LZMADEC=OFF -DXZ_TOOL_LZMAINFO=OFF -DXZ_TOOL_SCRIPTS=OFF
library zstd "$zstd/build/cmake" -DZSTD_BUILD_SHARED=OFF -DZSTD_BUILD_PROGRAMS=OFF -DZSTD_BUILD_TESTS=OFF \
  -DZSTD_BUILD_COMPRESSION=OFF -DZSTD_BUILD_DICTBUILDER=OFF -DZSTD_LEGACY_SUPPORT=OFF -DZSTD_MULTITHREAD_SUPPORT=OFF
