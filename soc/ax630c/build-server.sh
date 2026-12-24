#!/bin/bash
# Build NanoKVM-Server and its helpers for the NanoKVM Pro (AX630C).
#
#   soc/ax630c/build-server.sh -o OUT
#
# The sources are those of the SG2002 build, fetched and checked by
# platform/build.sh into OUT/downloads. The libraries the server links
# against (libcurl, libc++) are Alpine 3.25's for aarch64,
# installed in OUT/sysroot with apk.static, and the image installs the same
# packages. libkvm is rootfs/kvm_pro.c, with Hantro encoders. The USB
# audio helper is the SG2002's, with the pinned libopus on the CPU; the USB
# printer's IPP helpers and the webcam's nkos-uvc are the SG2002's too.
# Needs clang, lld and the llvm tools of LLVM 23, cmake, ninja, Perl, patch, PyYAML, apk.static
# and the platform/build.sh prerequisites.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
usage() { sed -n 2,11p "$0"; exit 2; }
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
here_ax=$here
here=$repo/platform
dl=$out/downloads
img=$out/images  # used by web() from component-functions
export img
lock_files
fetch cups libwebsockets glaze rapidyaml libjpeg-turbo libspng xz zstd live555 curl transmission \
    libdatachannel libjuice libsrtp usrsctp plog alpine-aarch64 node pnpm tinyalsa opus zlib-ng openssl
prepare_server
# The web UI, as for the SG2002: OUT/images/web.
web
here=$here_ax

# The aarch64 sysroot. The keys are those of the pinned minirootfs.
sys=$out/sysroot keys=$out/apk-keys
read -r _ url _ < <(grep -E '^alpine-aarch64[[:space:]]' "$repo/platform/sources.lock")
rm -rf "$sys" "$keys"
mkdir -p "$keys"
tar -xzf "$dl/${url##*/}" -C "$keys" --strip-components=4 ./etc/apk/keys
source "$here/alpine.sh"
apk.static --arch aarch64 --root "$sys" --initdb --usermode --no-scripts --no-cache --keys-dir "$keys" \
    -X "$alpine_repo/main" -X "$alpine_repo/community" \
    add "${server_packages[@]}" > "$out/sysroot.log"
apk.static --root "$sys" info -v 2>/dev/null | sort > "$out/sysroot-packages.txt"

# The agents of Settings > Computer run on the managed computer, so the
# SG2002's published package has them for the Pro too. The signed index of the
# add-on repository names it by its hash.
rm -rf "$out/host-sensors" "$out/addon"
mkdir -p "$out/host-sensors" "$out/addon"/{root,apk}
apk.static --arch riscv64 --root "$out/addon/root" --no-cache --keys-dir "$repo/firmware/alpine/keys" \
    --repositories-file /dev/null -X "$(cat "$repo/firmware/alpine/etc/apk/repositories.d/nanokvm-addons.list")" \
    fetch --output "$out/addon/apk" nanokvm-host-sensors
apk=$(echo "$out"/addon/apk/nanokvm-host-sensors-[0-9]*.apk)
apk.static extract --allow-untrusted --destination "$out/host-sensors" "$apk"
test -s "$out/host-sensors/usr/share/nanokvm/host-sensors/nanokvm-sensors.exe"
apk=${apk##*/nanokvm-host-sensors-}
echo "${apk%.apk}" > "$out/host-sensors.version"

# The compilers and the CMake toolchain file server-cpp/build.sh takes.
sdk=$out/sdk
mkdir -p "$sdk/resource"
# The compiler's own headers with Alpine's aarch64 compiler-rt.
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
printf '#!/bin/sh\nexec clang %s "$@"\n' "$flags" > "$sdk/cc"
printf '#!/bin/sh\nexec clang++ %s -stdlib=libc++ -nostdinc++ -isystem %s "$@"\n' "$flags" "$sys/usr/include/c++/v1" > "$sdk/cxx"
chmod 0755 "$sdk/cc" "$sdk/cxx"
cat > "$sdk/toolchain.cmake" <<CMAKE
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER $sdk/cc)
set(CMAKE_CXX_COMPILER $sdk/cxx)
set(CMAKE_ASM_COMPILER $sdk/cc)
set(CMAKE_AR $(command -v llvm-ar))
set(CMAKE_RANLIB $(command -v llvm-ranlib))
set(CMAKE_SYSROOT $sys)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
CMAKE

mkdir -p "$out/native"
ln -sfn cc "$sdk/bb-clang"
bash "$here/build-openssl.sh" "$out" > "$out/openssl.log"
# Pro has CRC32 and NEON on both cores. Do not let configure tests on
# the build host select the optional DotProd and PMULL/EOR3 variants.
rm -rf "$out/zlib-src" "$out/zlib"
unpack_git zlib-ng . "$out/zlib-src"
cmake -S "$out/zlib-src" -B "$out/zlib" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$sdk/toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DZLIB_COMPAT=ON -DWITH_NEON=ON -DWITH_ARMV8=ON \
    -DWITH_RUNTIME_CPU_DETECTION=OFF -DNEON_HAS_DOTPROD=OFF -DHAVE_ARMV8_PMULL_EOR3_INTRIN=OFF \
    -DWITH_GTEST=OFF -DBUILD_TESTING=OFF > "$out/zlib.log"
cmake --build "$out/zlib" --target zlib-ng >> "$out/zlib.log"
# Retain the versioned entry points of the Alpine library we replace.
zlib_exports() {
    llvm-readelf -W --dyn-syms "$1" | awk '$4 == "FUNC" && $5 == "GLOBAL" && $7 != "UND" { print $8 }' | LC_ALL=C sort -u
}
zlib_exports "$sys/usr/lib/libz.so" > "$out/zlib/alpine.exports"
zlib_exports "$out/zlib/libz.so" > "$out/zlib/ng.exports"
LC_ALL=C comm -23 "$out/zlib/alpine.exports" "$out/zlib/ng.exports" > "$out/zlib/missing"
if [ -s "$out/zlib/missing" ]; then
    echo "zlib-ng is missing Alpine symbols" >&2
    cat "$out/zlib/missing" >&2
    exit 1
fi
# Capture through VIN and encode with JENC or VENC.
"$sdk/cc" -O2 -Wall -Wextra -Werror -fPIC -shared -Wl,-soname,libkvm.so -Wl,-z,defs -Wl,--exclude-libs,ALL \
    -I"$repo/soc/sg2002/support/additional/kvm/include" -o "$out/native/libkvm.so" "$here/rootfs/kvm_pro.c" "$here/rootfs/hantro.c" "$here/rootfs/transform.c"

# The native C runtime submits compiled models directly to /dev/npu.
. "$here/npu-source.sh"
"$sdk/cc" -O3 -Wall -Wextra -Werror -fPIC -shared -Wl,-soname,libaxnpu.so -Wl,-z,defs \
    "$out/npu/c_src/axnpu.c" -o "$out/native/libaxnpu.so"
"$sdk/cc" -O2 -Wall -Wextra -Werror -I"$out/npu/c_src" "$out/npu/tools/axrun.c" \
    -L"$out/native" -laxnpu -o "$out/native/axrun"
llvm-strip "$out/native/libaxnpu.so" "$out/native/axrun"
"$here/build-ocr.sh" "$out"
"$here/models/build.sh" "$out"

# The USB audio helper (/kvmapp/system/bin/usb-audio-capture): the SG2002
# encodes Opus on its small core, the AX630C has none, so the helper is built
# with NANOKVM_OPUS_CPU against libopus with its NEON code.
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
NANOKVM_LLVM_SDK=$sdk CROSS=llvm- CFLAGS=-O2 ZLIB=$out/zlib JOBS=$(nproc) \
    bash "$repo/server-cpp/build-ipp.sh" "$out/server/src/cups" "$out/ipp" > "$out/ipp.log" 2>&1 ||
    { tail -20 "$out/ipp.log" >&2; exit 1; }
# The webcam: nkos-uvc holds the UVC function's video node.
"$sdk/cc" -O2 -static -Wall -Wextra -Werror "$repo/firmware/services/nkos-uvc.c" -o "$out/native/nkos-uvc"
llvm-strip "$out/native/nkos-uvc"
# The computer agent: nkos-agent holds its USB interface.
"$sdk/cc" -O2 -static -Wall -Wextra -Werror "$repo/firmware/services/nkos-agent.c" -o "$out/native/nkos-agent"
llvm-strip "$out/native/nkos-agent"

# The board service, kvm_system, from the SG2002's sources, with the
# mini-display's status and knob menu (display/) in place of its OLED pages,
# and without its I2C, button and Wi-Fi setup parts (NKOS_PANEL_FB).
ks=$repo/soc/sg2002/support/kvm_system/main kb=$out/kvm_system
rm -rf "$kb" && mkdir -p "$kb"
inc=(-I"$ks/include" -I"$repo/soc/sg2002/support/additional/kvm/include" -I"$here/display")
for d in "$ks"/lib/*/; do inc+=(-I"$d"); done
objs=()
for s in $(find "$ks" -name '*.c' -o -name '*.cpp' | grep -v /oled_detect.cpp | sort) \
    "$repo/soc/sg2002/support/additional/kvm/src/vi_state_shared.cpp" "$here"/display/*.cpp; do
    o=$kb/$(basename "${s%.*}").o
    case $s in
    *.c) "$sdk/cc" -std=gnu11 -O2 -Wall -Wextra -ffunction-sections -fdata-sections -DNANOKVM_OS -DNKOS_PANEL_FB "${inc[@]}" -c "$s" -o "$o" ;;
    *) "$sdk/cxx" -std=gnu++17 -O2 -Wall -Wextra -ffunction-sections -fdata-sections -DNANOKVM_OS -DNKOS_PANEL_FB "${inc[@]}" -c "$s" -o "$o" ;;
    esac
    objs+=("$o")
done
"$sdk/cxx" "${objs[@]}" -static -pthread -Wl,--gc-sections -Wl,-z,defs -o "$kb/kvm_system"
if llvm-nm "$kb/kvm_system" | grep -q -i i2c; then echo "kvm_system: I2C code in the Pro build" >&2; exit 1; fi
llvm-strip "$kb/kvm_system"

NKOS_SOC=ax630c NANOKVM_LLVM_SDK=$sdk CROSS=llvm- CFLAGS=-O2 PGO=none LTO=none \
    OPENSSL=$out/openssl ZLIB=$out/zlib NATIVE=$out/native CMAKE=$(command -v cmake) JOBS=$(nproc) \
    bash "$repo/server-cpp/build.sh" "$out/server/src" "$out/server-out"
