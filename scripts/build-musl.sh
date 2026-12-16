#!/bin/bash
# build-musl.sh TREE OUTPUT: libc.so (ld-musl-riscv64.so.1) from a musl tree with platform/musl/*.patch and soc/sg2002/musl/*.patch applied.
#
# The environment:
#   CROSS        the toolchain prefix (.../riscv64-buildroot-linux-musl-)
#   JOBS         parallel jobs
#   PGO          unset: optimize with the recorded execution profile (soc/sg2002/musl/profile) when there is one;
#                "generate": the instrumented library that records one (pgo/README.md, component libs);
#                "none": no profile
#   PGO_PROFILE  the profile archive instead of soc/sg2002/musl/profile/musl.gcda.tar.xz
# OUTPUT gets ld-musl-riscv64.so.1 (stripped) and, with a profile, profile-fit.json.
#
# The rv64gc baseline and musl's own optimization profile (-O2, -O3 for malloc, string and internal code).
#
# Instrumented: every C object but those that run before relocations and the thread pointer exist (musl's own
# NOSSP list: the dynamic linker, crt, __libc_start_main, __init_tls, memcpy, memset) and __tls_get_addr, through
# which the counters' own thread-local accesses would recurse. Edge counters only (no value profiles): those keep
# state in TLS, and libc.so has no TLS block of its own. libgcov is linked into libc.so; each process writes its
# counters under /var/tmp/nkos-pgo/musl when it exits.
set -euo pipefail
tree=$(realpath "$1") out=$2
here=$(cd "$(dirname "$0")/.." && pwd)
: "${CROSS:?}" "${JOBS:=4}"
mode=${PGO:-use}
profile=${PGO_PROFILE:-$here/soc/sg2002/musl/profile/musl.gcda.tar.xz}
[ "$mode" = use ] && [ ! -f "$profile" ] && mode=none
mkdir -p "$out"
out=$(realpath "$out")

# The PGO flags reach the C objects through $(PGO), set in config.mak (a variable on make's command line would
# override the per-object exclusion below).
sed -i 's/^CC_CMD = $(CC) $(CFLAGS_ALL) -c/CC_CMD = $(CC) $(CFLAGS_ALL) $(PGO) -c/' "$tree/Makefile"
sed -i 's#^$(NOSSP_OBJS) $(NOSSP_OBJS:%.o=%.lo): CFLAGS_ALL += $(CFLAGS_NOSSP)$#&\n$(NOSSP_OBJS) $(NOSSP_OBJS:%.o=%.lo) obj/src/thread/__tls_get_addr.lo: PGO_EXCLUDED = 1#' "$tree/Makefile"
grep -q 'PGO_EXCLUDED = 1' "$tree/Makefile"
pgo=
case $mode in
generate)
    pgo="-fprofile-generate -fno-profile-values -fprofile-update=atomic -fprofile-dir=/var/tmp/nkos-pgo/musl -fprofile-prefix-path=$tree"
    sed -i "s#-Wl,-e,_dlstart -o \$@ \$(LOBJS) \$(LDSO_OBJS) \$(LIBCC)#-Wl,-e,_dlstart -o \$@ \$(LOBJS) \$(LDSO_OBJS) $("${CROSS}gcc" -print-file-name=libgcov.a) \$(LIBCC)#" "$tree/Makefile"
    grep -q 'libgcov.a' "$tree/Makefile" ;;
use)
    rm -rf "$out/profile"
    mkdir -p "$out/profile"
    tar -xJf "$profile" -C "$out/profile"
    # Code the profile never ran is optimized for size (as the server's): the hot paths stay fast and the library
    # smaller; partial training would keep the rest at -O2 and give up the memory saving (pgo/README.md).
    pgo="-fprofile-use -fno-profile-values -fprofile-dir=$out/profile -fprofile-prefix-path=$tree -fprofile-correction -Wmissing-profile -Wno-error=missing-profile -Wno-error=coverage-mismatch" ;;
none) ;;
*) echo "PGO=$mode: generate, use or none" >&2; exit 2 ;;
esac

(cd "$tree" && CROSS_COMPILE="$CROSS" CC="${CROSS}gcc" \
    CFLAGS="-march=rv64gc -mabi=lp64d -ffile-prefix-map=$tree=musl" \
    LDFLAGS="-Wl,-soname,libc.musl-riscv64.so.1" NANOKVM_WERROR=0 ./configure --host=riscv64-linux-musl --prefix=/usr > /dev/null &&
    printf 'PGO_ALL = %s\nPGO = $(if $(PGO_EXCLUDED),,$(PGO_ALL))\n' "$pgo" >> config.mak &&
    make -j "$JOBS" lib/libc.so > "$out/make.log" 2>&1) || { grep -E "error" "$out/make.log" | head -20 >&2; exit 1; }
"${CROSS}strip" --strip-unneeded --remove-section=.comment --remove-section=.note \
    -o "$out/ld-musl-riscv64.so.1" "$tree/lib/libc.so"
if [ "$mode" = use ]; then
    shown=$profile
    [ "$profile" = "$here/soc/sg2002/musl/profile/musl.gcda.tar.xz" ] && shown=soc/sg2002/musl/profile/musl.gcda.tar.xz
    python3 "$here/pgo/profile_fit.py" musl "$profile" "$shown" "$out/make.log" > "$out/profile-fit.json"
fi
