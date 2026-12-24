#!/bin/bash
# build-sdk.sh CHIP OUT: the compilers and the CMake toolchain file of the server and its helpers in OUT/sdk, with the
# Alpine packages they build against in OUT/sysroot. The image installs the same packages.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
chip=$1 out=$2
arch=$(sed -n 's/^arch = "\(.*\)"$/\1/p' "$repo/soc/$chip/chip.toml")
sys=$out/sysroot sdk=$out/sdk
bash "$here/build-sysroot.sh" "$chip" server "$sys"
apk.static --root "$sys" info -v 2>/dev/null | sort > "$out/sysroot-packages.txt"

# The compilers and the CMake toolchain file server-cpp/build.sh takes.
mkdir -p "$sdk/resource"
# The compiler's own headers with Alpine's compiler-rt.
ln -sfn "$(clang -print-resource-dir)/include" "$sdk/resource/include"
ln -sfn "$sys/usr/lib/llvm23/lib/clang/23/lib" "$sdk/resource/lib"
source "$repo/soc/$chip/userspace-target.sh"
flags="${userspace_target[*]} --sysroot=$sys -resource-dir=$sdk/resource"
flags="$flags -rtlib=compiler-rt -unwindlib=libunwind -fuse-ld=lld -Wno-unused-command-line-argument"
# The C++ runtime is linked in, as on the SG2002: Alpine's libc++.a lacks
# libc++abi, so libc++ in this directory, searched first, is a linker script
# with all three archives.
mkdir -p "$sdk/lib"
printf 'GROUP(%s/usr/lib/libc++.a %s/usr/lib/libc++abi.a %s/usr/lib/libunwind.a)\n' "$sys" "$sys" "$sys" > "$sdk/lib/libc++.a"
# OpenSSL names libatomic on 32-bit targets. ARMv7-A has the instructions for 64-bit atomics: nothing needs it.
[ "$arch" != armv7 ] || (rm -f "$sdk/lib/libatomic.a" && llvm-ar rcs "$sdk/lib/libatomic.a")
flags="$flags -L$sdk/lib"
printf '#!/bin/sh\nexec %s %s "$@"\n' "$(command -v clang)" "$flags" > "$sdk/cc"
printf '#!/bin/sh\nexec %s %s -stdlib=libc++ -nostdinc++ -isystem %s "$@"\n' "$(command -v clang++)" "$flags" "$sys/usr/include/c++/v1" > "$sdk/cxx"
chmod 0755 "$sdk/cc" "$sdk/cxx"
cat > "$sdk/toolchain.cmake" <<CMAKE
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR ${arch/armv7/arm})
set(CMAKE_C_COMPILER $sdk/cc)
set(CMAKE_CXX_COMPILER $sdk/cxx)
set(CMAKE_ASM_COMPILER $sdk/cc)
set(CMAKE_AR $(command -v llvm-ar))
set(CMAKE_RANLIB $(command -v llvm-ranlib))
set(CMAKE_SYSROOT $sys)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
CMAKE
ln -sfn cc "$sdk/bb-clang"
