# build.sh NAME CLANG CPU
set -e
n=$1; mkdir -p /tmp/tb/$n; cd /tmp/tb/$n; P=/home/user/pro/server
printf '#!/bin/sh\nexec %s --target=aarch64-alpine-linux-musl -mcpu=ax630c %s --sysroot=%s/sysroot -resource-dir=%s/sdk/resource -rtlib=compiler-rt -unwindlib=none -fuse-ld=lld -Wno-unused-command-line-argument -L%s/sdk/lib "$@"\n' $2 "$3" $P $P $P > cc; chmod +x cc
sed "s#$P/sdk/cc#$PWD/cc#" $P/sdk/toolchain.cmake > tc.cmake
c="-G Ninja -DCMAKE_TOOLCHAIN_FILE=$PWD/tc.cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX=$PWD/i -DCMAKE_INSTALL_LIBDIR=lib"
{ cmake -S $P/zlib-src -B z $c -DZLIB_COMPAT=ON -DWITH_NEON=ON -DWITH_ARMV8=ON -DWITH_RUNTIME_CPU_DETECTION=OFF -DNEON_HAS_DOTPROD=OFF -DHAVE_ARMV8_PMULL_EOR3_INTRIN=OFF -DWITH_GTEST=OFF -DBUILD_TESTING=OFF; ninja -C z install
cmake -S $P/server/src/zstd/build/cmake -B zs $c -DZSTD_BUILD_SHARED=OFF -DZSTD_BUILD_PROGRAMS=OFF -DZSTD_BUILD_TESTS=OFF -DZSTD_LEGACY_SUPPORT=OFF -DZSTD_MULTITHREAD_SUPPORT=OFF; ninja -C zs install
cmake -S $P/server/src/libjpeg-turbo -B j $c -DENABLE_SHARED=OFF -DWITH_TURBOJPEG=OFF -DNEON_INTRINSICS=ON -DWITH_TOOLS=OFF -DWITH_TESTS=OFF; ninja -C j install
cmake -S /tmp/tb/src/opus -B o $c -DOPUS_BUILD_PROGRAMS=OFF -DOPUS_BUILD_TESTING=OFF; ninja -C o install; } > log 2>&1 || { tail -20 log; exit 1; }
./cc -O2 -static -Ii/include -Ii/include/opus ../bench.c i/lib/lib{jpeg,z,zstd,opus}.a -lm -o ../tune-$n
