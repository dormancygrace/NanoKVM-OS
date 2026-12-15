#!/usr/bin/env bash
# Build only the USB printer's IPP engine and capture helper. No scheduler or network service.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
src=$(realpath "$1")
out=$(realpath -m "$2")
mkdir -p "$out"
cd "$src"
for p in "$here"/patches/cups/*.patch; do patch --fuzz=0 -p1 < "$p"; done
flags="${CFLAGS:- -O2} -ffunction-sections -fdata-sections -ffile-prefix-map=$src=cups -ffile-prefix-map=$here=server-cpp"
if [[ -n ${NANOKVM_LLVM_SDK:-} ]]; then
    cc=$NANOKVM_LLVM_SDK/bb-clang
    cxx=$NANOKVM_LLVM_SDK/cxx
    runtime=()
else
    runtime=(-static-libstdc++ -static-libgcc)
cc=${CROSS:-}gcc
cxx=${CROSS:-}g++
fi
host=()
if [[ -n ${CROSS:-} ]]; then host=(--host="$("$cc" -dumpmachine)"); fi
CC="$cc" CXX="$cxx" AR="${CROSS:-}ar" RANLIB="${CROSS:-}ranlib" CFLAGS="$flags" CXXFLAGS="$flags" \
CPPFLAGS="-I$here/src ${ZLIB:+-I$ZLIB}" LDFLAGS="${ZLIB:+-L$ZLIB}" PKGCONFIG=/usr/bin/false \
NANOKVM_WERROR=0 ./configure "${host[@]}" --disable-shared --enable-static --disable-pam --disable-dbus \
  --disable-gssapi --disable-libusb --with-dnssd=no --with-tls=no
make -C cups -j"${JOBS:-4}" libcups.a
make -C tools ippeveprinter.o
"$cc" $flags -I"$here/src" -c "$here/ipp/delivery.c" -o tools/nkos-delivery.o
"$cc" -Wl,--gc-sections -o "$out/nkos-ipp-engine" tools/ippeveprinter.o tools/nkos-delivery.o cups/libcups.a \
  ${ZLIB:+-L"$ZLIB"} -lz -pthread -lm
"$cxx" $flags -std=c++20 -I. ${ZLIB:+-I"$ZLIB"} -I"$here/src" "$here"/ipp/*.cpp \
  cups/libcups.a ${ZLIB:+-L"$ZLIB"} -lz -pthread -lm -Wl,--gc-sections \
  "${runtime[@]}" -o "$out/nkos-ipp"
"${CROSS:-}strip" "$out/nkos-ipp" "$out/nkos-ipp-engine"
cp LICENSE "$out/cups-LICENSE"
