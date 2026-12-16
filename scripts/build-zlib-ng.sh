#!/bin/bash
# build-zlib-ng.sh TREE OUTPUT: libz.so.1.3.2.zlib-ng (zlib-compatible) from a zlib-ng tree with
# soc/sg2002/zlib-ng/*.patch applied; the build directory is TREE/build.
#
# The environment:
#   CROSS        the toolchain prefix (.../riscv64-buildroot-linux-musl-)
#   CMAKE        cmake
#   CPU_FLAGS    the userspace CPU profile (scripts/nanokvm_cpu_profile.py userspace)
#   JOBS         parallel jobs
#   PGO          unset: optimize with the recorded execution profile (soc/sg2002/zlib-ng/profile) when there is one;
#                "generate": the instrumented library (counters under /var/tmp/nkos-pgo/zlib); "none": no profile
#   PGO_PROFILE  the profile archive instead of soc/sg2002/zlib-ng/profile/zlib.gcda.tar.xz
# OUTPUT gets libz.so.1.3.2.zlib-ng (stripped) and, with a profile, profile-fit.json.
#
# Its chunked copies use misaligned words, which the C906 handles in hardware (-mno-strict-align). The C906 has
# neither RVV 1.0 nor Zbc. Without XTheadVector, which GCC would use for inline copies, so that the many processes
# loading this library keep no vector state. Without the runtime CPU dispatch: on the C906 every function is the
# generic one, called directly.
#
# CMake names every source file by its absolute path, and GCC identifies a static function in the profile by a hash
# of its source file's path: built in another directory than the recording's instrumented library, every static
# function (compress_block, send_tree, the chunk copies...) found no counts and was compiled as never run. The
# compiler launcher server-cpp/relpath-cc.sh writes the paths below TREE relative to the build directory, so a
# profile fits wherever the tree lies.
set -euo pipefail
tree=$(realpath "$1") out=$2
here=$(cd "$(dirname "$0")/.." && pwd)
: "${CROSS:?}" "${CMAKE:?}" "${CPU_FLAGS:?}" "${JOBS:=4}"
mode=${PGO:-use}
profile=${PGO_PROFILE:-$here/soc/sg2002/zlib-ng/profile/zlib.gcda.tar.xz}
[ "$mode" = use ] && [ ! -f "$profile" ] && mode=none
mkdir -p "$out"
out=$(realpath "$out")
pgo= ldpgo=
case $mode in
generate)
    pgo="-fprofile-generate -fno-profile-values -fprofile-update=atomic -fprofile-dir=/var/tmp/nkos-pgo/zlib -fprofile-prefix-path=$tree/build"
    ldpgo=$pgo ;;
use)
    rm -rf "$out/profile"
    mkdir -p "$out/profile"
    tar -xJf "$profile" -C "$out/profile"
    pgo="-fprofile-use -fno-profile-values -fprofile-dir=$out/profile -fprofile-prefix-path=$tree/build -fprofile-correction -Wmissing-profile -Wno-error=missing-profile -Wno-error=coverage-mismatch" ;;
none) ;;
*) echo "PGO=$mode: generate, use or none" >&2; exit 2 ;;
esac
cpu=${CPU_FLAGS//_xtheadvector/}
NANOKVM_WERROR=0 "$CMAKE" -S "$tree" -B "$tree/build" -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=riscv64 \
    -DCMAKE_C_COMPILER="${CROSS}gcc" -DCMAKE_C_COMPILER_LAUNCHER="$here/server-cpp/relpath-cc.sh;$tree" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE=-DNDEBUG \
    -DCMAKE_C_FLAGS="$cpu -mno-strict-align -ffile-prefix-map=$tree=zlib-ng${pgo:+ $pgo}" \
    ${ldpgo:+-DCMAKE_SHARED_LINKER_FLAGS="$ldpgo"} \
    -DZLIB_COMPAT=ON -DWITH_RVV=OFF -DWITH_RISCV_ZBC=OFF -DWITH_RUNTIME_CPU_DETECTION=OFF \
    -DWITH_GTEST=OFF -DBUILD_TESTING=OFF > "$out/cmake.log"
"$CMAKE" --build "$tree/build" -j "$JOBS" > "$out/make.log" 2>&1 || { grep -E "error" "$out/make.log" | head -20 >&2; exit 1; }
"${CROSS}strip" --strip-unneeded --remove-section=.comment --remove-section=.note \
    -o "$out/libz.so.1.3.2.zlib-ng" "$tree/build/libz.so.1.3.2.zlib-ng"
if [ "$mode" = use ]; then
    shown=$profile
    [ "$profile" = "$here/soc/sg2002/zlib-ng/profile/zlib.gcda.tar.xz" ] && shown=soc/sg2002/zlib-ng/profile/zlib.gcda.tar.xz
    python3 "$here/pgo/profile_fit.py" zlib "$profile" "$shown" "$out/make.log" > "$out/profile-fit.json"
fi
