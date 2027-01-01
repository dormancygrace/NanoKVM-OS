#!/bin/bash
# build.sh CHIP SDK_OUT OUT PROFTEXT.XZ : OUT/{base,prof}/ with the four shared libraries, base = today's flags, prof = with the profile.
set -euo pipefail
CHIP=$1 sdk=$(realpath "$2") O=$(realpath -m "$3") prof=$(realpath "$4")
export PATH="$C906_ROOT/bin:$LLVM_ROOT/bin:$PATH"
cd "${REPO:?}"
repo=$PWD
mkdir -p "$O"
for v in base prof; do
    w=$O/work-$v; rm -rf "$w"; mkdir -p "$w"; export NK_OUT=$w
    unset NKOS_LIBS_PROFDATA CFLAGS CPPFLAGS
    case $CHIP in sg2002) z=$w/zlib-ng ;; ax630c) z=$w/server/zlib-src ;; esac
    if [ $v = prof ]; then
        xz -dc "$prof" | sed "s#@ZLIB@/#$z/#g" > "$w/libs.proftext"
        llvm-profdata merge "$w/libs.proftext" -o "$w/libs.profdata"
        export NKOS_LIBS_PROFDATA=$w/libs.profdata
    fi
    d=$O/$v; mkdir -p "$d"
    if [ $CHIP = sg2002 ]; then
        bash soc/sg2002/llvm/skeleton "$w"
        ln -s "$sdk"/{sysroot,res,bb-clang,cxx} "$w/"
        ( source soc/sg2002/llvm/env; eval "$(bash "$repo/platform/build.sh" -o "$B/boardbuild" component-functions)"; lock_files; fetch musl openssl zlib-ng )
        NK_DOWNLOADS=$NK_GIT_DOWNLOADS bash soc/sg2002/llvm/prepare --musl-only
        ( source soc/sg2002/llvm/env; cd "$B/musl-1.2.6"
          isa=$(python3 -c 'import json,sys;print(json.load(open(sys.argv[1]))["userspace_isa"])' "$W/soc/sg2002/cpu-profile.json"); isa=${isa/_xtheadvector/}
          export CC="$K/bin/clang --target=$A --sysroot=$R -fuse-ld=lld -Qunused-arguments" AR="$T/bin/llvm-ar" RANLIB="$T/bin/llvm-ranlib"
          export CFLAGS="-march=$isa -mabi=lp64d -mtune=thead-c906 -mno-strict-align -fno-vectorize -fno-slp-vectorize -ffile-prefix-map=$B/musl-1.2.6=musl"
          export LDFLAGS="-fuse-ld=lld -Wl,-soname,libc.musl-riscv64.so.1" LIBCC=$R/usr/lib/libclang_rt.builtins.a
          ./configure --host="$A" --prefix=/usr --disable-wrapper
          x=; [ $v = base ] || x="-fprofile-use=$NKOS_LIBS_PROFDATA -Wno-profile-instr-unprofiled -Wno-profile-instr-missing"
          make -j"$jobs" ${x:+CPPFLAGS="$x"} lib/libc.so ) > "$w/musl.log" 2>&1
        bash soc/sg2002/llvm/zlib > "$w/zlib.log" 2>&1
        bash soc/sg2002/llvm/tls > "$w/openssl.log" 2>&1
        llvm-strip --strip-unneeded "$w/musl-1.2.6/lib/libc.so" -o "$d/ld-musl-riscv64.so.1"
        i=$w/boardbuild/images/tools
        cp "$i/zlib-ng/libz.so.1.3.2.zlib-ng" "$i"/openssl/usr/lib/lib{crypto,ssl}.so.3 "$d/"
    else
        mkdir "$w/server"; ln -s "$sdk/server"/{sysroot,sdk} "$w/server/"
        export PATH="$sdk/server:$PATH"
        bash soc/ax630c/build-musl.sh "$w/server" > "$w/musl.out" 2>&1
        for s in zlib openssl; do bash platform/chip/build-$s.sh ax630c "$w/server" > "$w/$s.out" 2>&1; done
        cp "$w/server/musl/ld-musl-aarch64.so.1" "$w"/server/openssl/lib{crypto,ssl}.so.3 "$d/"
        cp -L "$w/server/zlib/libz.so.1" "$d/libz.so.1"
    fi
    echo "$CHIP $v: control flow changed: $(grep -rhoE 'hash mismatch|control flow change' "$w"/*.log "$w"/server/*.log 2>/dev/null | wc -l)"
done
sha256sum "$O"/{base,prof}/*; size "$O"/{base,prof}/* 2>/dev/null || llvm-size "$O"/{base,prof}/*
