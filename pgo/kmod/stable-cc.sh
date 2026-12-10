#!/bin/bash
# pgo/kmod/stable-cc.sh COMPILER ARGUMENTS...: the compiler of the profiled kernel modules (pgo/kmod/pgo-flags.sh,
# kmod_stable_names). Kbuild compiles an external module in its own directory and names the kernel's headers by
# absolute paths (-I, -include); GCC identifies a static function in an execution profile, an inline function of a
# kernel header among them, by a hash of the name of the file it is defined in. In a module directory with the links
# .nk-ksrc (the kernel sources) and .nk-kbuild (the kernel build tree), those paths are written through the links,
# so a profile fits wherever the trees lie. Elsewhere the compiler runs as it is called.
if [ -L .nk-ksrc ] && [ -L .nk-kbuild ]; then
    ksrc=$(readlink .nk-ksrc)
    kbuild=$(readlink .nk-kbuild)
    args=()
    for arg in "$@"; do
        arg=${arg//"$kbuild"/.nk-kbuild}
        arg=${arg//"$ksrc"/.nk-ksrc}
        args+=("$arg")
    done
    set -- "${args[@]}"
fi
exec "$@"
