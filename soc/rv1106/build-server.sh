#!/bin/bash
# Build NanoKVM-Server and its helpers for the Luckfox PicoKVM Lite (RV1106).
#
#   soc/rv1106/build-server.sh -o OUT
#
# The sources are those of the SG2002 build, fetched and checked by
# platform/build.sh into OUT/downloads. The libraries the server links
# against (OpenSSL, libcurl, libc++) are Alpine 3.25's for armv7, installed
# in OUT/sysroot with apk.static, and the image installs the same packages;
# zlib is zlib-ng, built here, which the image gets in place of Alpine's. libkvm is rootfs/kvm_rv1106.c: V4L2 capture from the TC358743 and
# the rockchip-vepu540c encoder. The USB printer's IPP helpers and the
# webcam's nkos-uvc and the computer agent's nkos-agent are the SG2002's.
# Needs clang, lld and the llvm tools of nanokvm-llvm, cmake, ninja, Perl,
# patch, apk.static and the platform/build.sh prerequisites.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
usage() { sed -n 2,14p "$0"; exit 2; }
out=''
while getopts o: opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;;
        *) usage ;;
    esac
done
[ -n "$out" ] || usage
case $out/ in "$repo"/*) echo "OUT must be outside the repository" >&2; exit 2 ;; esac
mkdir -p "$out"

# The pinned sources, with the functions of the SG2002 build.
eval "$(bash "$repo/platform/build.sh" -o "$out" component-functions)"
here_rv=$here
here=$repo/platform
dl=$out/downloads
img=$out/images  # used by web() from component-functions
export img
lock_files
locks+=("$here_rv/sources.lock")
fetch cups libwebsockets glaze rapidyaml libjpeg-turbo libspng xz zstd live555 curl transmission \
    libdatachannel libjuice libsrtp usrsctp plog alpine-armv7 node pnpm zlib-ng tinyalsa opus
prepare_server
prepare_cups
# The web UI, as for the SG2002: OUT/images/web.
web
here=$here_rv

# The armv7 sysroot. The keys are those of the pinned minirootfs.
sys=$out/sysroot keys=$out/apk-keys
read -r _ url _ < <(grep -E '^alpine-armv7[[:space:]]' "$here/sources.lock")
rm -rf "$sys" "$keys"
mkdir -p "$keys"
tar -xzf "$dl/${url##*/}" -C "$keys" --strip-components=4 ./etc/apk/keys
source "$here/alpine.sh"
# apk refuses --usermode to root, which needs none
usermode=(--usermode)
[ "$(id -u)" != 0 ] || usermode=()
apk.static --arch armv7 --root "$sys" --initdb "${usermode[@]}" --no-scripts --no-cache --keys-dir "$keys" \
    -X "$alpine_repo/main" -X "$alpine_repo/community" \
    add "${server_packages[@]}" > "$out/sysroot.log"
apk.static --root "$sys" info -v 2>/dev/null | sort > "$out/sysroot-packages.txt"

# The compilers and the CMake toolchain file server-cpp/build.sh takes.
sdk=$out/sdk
mkdir -p "$sdk/resource"
# The compiler's own headers with Alpine's armv7 compiler-rt.
ln -sfn "$(clang -print-resource-dir)/include" "$sdk/resource/include"
ln -sfn "$sys/usr/lib/llvm23/lib/clang/23/lib" "$sdk/resource/lib"
source "$here/userspace-target.sh"
flags="${userspace_target[*]} --sysroot=$sys -resource-dir=$sdk/resource"
flags="$flags -rtlib=compiler-rt -unwindlib=libunwind -fuse-ld=lld -Wno-unused-command-line-argument"
# The C++ runtime is linked in, as on the SG2002: Alpine's libc++.a lacks
# libc++abi, so libc++ in this directory, searched first, is a linker script
# with all three archives.
mkdir -p "$sdk/lib"
printf 'GROUP(%s/usr/lib/libc++.a %s/usr/lib/libc++abi.a %s/usr/lib/libunwind.a)\n' "$sys" "$sys" "$sys" > "$sdk/lib/libc++.a"
flags="$flags -L$sdk/lib"
# By their paths: server-cpp/build.sh puts cmake's directory, which may hold
# another clang, in front of PATH.
printf '#!/bin/sh\nexec %s %s "$@"\n' "$(command -v clang)" "$flags" > "$sdk/cc"
printf '#!/bin/sh\nexec %s %s -stdlib=libc++ -nostdinc++ -isystem %s "$@"\n' "$(command -v clang++)" "$flags" "$sys/usr/include/c++/v1" > "$sdk/cxx"
chmod 0755 "$sdk/cc" "$sdk/cxx"
cat > "$sdk/toolchain.cmake" <<CMAKE
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER $sdk/cc)
set(CMAKE_CXX_COMPILER $sdk/cxx)
set(CMAKE_ASM_COMPILER $sdk/cc)
set(CMAKE_AR $(command -v llvm-ar))
set(CMAKE_RANLIB $(command -v llvm-ranlib))
set(CMAKE_SYSROOT $sys)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
CMAKE
ln -sfn cc "$sdk/bb-clang"

# Alpine's OpenSSL in the layout server-cpp/build.sh takes: the image runs the
# server with the same package's libraries, which pick their NEON code at
# run time.
ssl=$out/openssl zlib=$out/zlib
rm -rf "$ssl"
mkdir -p "$ssl/include"
ln -s "$sys/usr/include/openssl" "$ssl/include/openssl"
for lib in libssl libcrypto; do
    ln -s "$sys/usr/lib/$lib.so" "$sys/usr/lib/$lib.a" "$ssl/"
done
# zlib-ng in place of Alpine's zlib, as on the other boards, with its NEON
# code compiled in: every RV1106 has NEON, so nothing is detected at run
# time, and the Cortex-A7 has none of the Armv8 CRC32 and PMULL instructions.
rm -rf "$out/zlib-src" "$zlib"
unpack_git zlib-ng . "$out/zlib-src"
cmake -S "$out/zlib-src" -B "$zlib" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$sdk/toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DZLIB_COMPAT=ON -DWITH_NEON=ON -DWITH_ARMV8=OFF \
    -DWITH_RUNTIME_CPU_DETECTION=OFF -DWITH_GTEST=OFF -DBUILD_TESTING=OFF > "$out/zlib.log"
cmake --build "$zlib" --target zlib-ng >> "$out/zlib.log"
# Retain the versioned entry points of the Alpine library we replace.
zlib_exports() {
    llvm-readelf -W --dyn-syms "$1" | awk '$4 == "FUNC" && $5 == "GLOBAL" && $7 != "UND" { print $8 }' | LC_ALL=C sort -u
}
zlib_exports "$sys/usr/lib/libz.so" > "$zlib/alpine.exports"
zlib_exports "$zlib/libz.so" > "$zlib/ng.exports"
LC_ALL=C comm -23 "$zlib/alpine.exports" "$zlib/ng.exports" > "$zlib/missing"
if [ -s "$zlib/missing" ]; then
    echo "zlib-ng is missing Alpine symbols" >&2
    cat "$zlib/missing" >&2
    exit 1
fi

mkdir -p "$out/native"
# Capture through the VICAP and encode with the VEPU540C.
"$sdk/cc" -O2 -Wall -Wextra -Werror -fPIC -shared -Wl,-soname,libkvm.so -Wl,-z,defs -Wl,--exclude-libs,ALL \
    -I"$repo/soc/sg2002/support/additional/kvm/include" -o "$out/native/libkvm.so" "$here/rootfs/kvm_rv1106.c"

# The sound helper (/kvmapp/system/bin/usb-audio-capture), as on the AX630C:
# Opus is encoded on the CPU, so it is built with NANOKVM_OPUS_CPU against
# libopus with its NEON code. It reads the HDMI sound's ALSA card.
read -r _ url _ < <(grep -E '^opus[[:space:]]' "$repo/platform/sources.lock")
opus=$out/opus
rm -rf "$opus"
mkdir -p "$opus/src"
tar -xzf "$dl/${url##*/}" -C "$opus/src" --strip-components=1
cmake -S "$opus/src" -B "$opus/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$sdk/toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$opus/install" -DBUILD_SHARED_LIBS=OFF \
    -DOPUS_BUILD_PROGRAMS=OFF -DOPUS_BUILD_TESTING=OFF -DOPUS_INSTALL_PKG_CONFIG_MODULE=OFF \
    -DOPUS_INSTALL_CMAKE_CONFIG_MODULE=OFF >/dev/null
cmake --build "$opus/build" >/dev/null
cmake --install "$opus/build" >/dev/null
tiny=$out/tinyalsa
rm -rf "$tiny" "$tiny.git"
unpack_git tinyalsa . "$tiny"
"$sdk/cc" -O2 -Wall -Wextra -Werror -static -DNANOKVM_OPUS_CPU -I"$tiny/include" -I"$tiny/src" \
    -I"$opus/install/include/opus" "$repo/soc/sg2002/support/usb-audio-capture/capture.c" \
    "$tiny/src/"{pcm,pcm_hw,limits,snd_card_plugin}.c "$opus/install/lib/libopus.a" -lm \
    -o "$out/native/usb-audio-capture"
llvm-strip "$out/native/usb-audio-capture"

# The USB printer: server-cpp/build-ipp.sh with this compiler (it calls the C
# compiler bb-clang, the name of the SG2002 build's), into OUT/ipp.
NANOKVM_LLVM_SDK=$sdk CROSS=llvm- CFLAGS=-O2 ZLIB=$zlib JOBS=$(nproc) \
    bash "$repo/server-cpp/build-ipp.sh" "$out/cups" "$out/ipp" > "$out/ipp.log" 2>&1 ||
    { tail -20 "$out/ipp.log" >&2; exit 1; }
# The webcam: nkos-uvc holds the UVC function's video node.
"$sdk/cc" -O2 -static -Wall -Wextra -Werror "$repo/firmware/services/nkos-uvc.c" -o "$out/native/nkos-uvc"
llvm-strip "$out/native/nkos-uvc"
# The computer agent: nkos-agent holds its USB interface.
"$sdk/cc" -O2 -static -Wall -Wextra -Werror "$repo/firmware/services/nkos-agent.c" -o "$out/native/nkos-agent"
llvm-strip "$out/native/nkos-agent"

# The libraries of the server, then the server with its helpers.
export NKOS_SOC=rv1106 NANOKVM_LLVM_SDK=$sdk CROSS=llvm- CFLAGS=-O2 PGO=none LTO=none \
    OPENSSL=$ssl ZLIB=$zlib CMAKE=$(command -v cmake) JOBS=$(nproc)
bash "$repo/server-cpp/build-libs.sh" "$out/server/src" "$out/server-out"
bash "$repo/server-cpp/build.sh" "$out/server/src" "$out/server-out"
# The server is linked against a stand-in: this libkvm.so has what it calls.
python3 "$repo/server-cpp/libkvm.py" check "$repo/soc/sg2002/support/additional/kvm/include/kvm_vision.h" \
    "$out/server-out/NanoKVM-Server" "$out/native/libkvm.so"
