#!/bin/bash
# relpath-cc.sh ROOT COMPILER ARGUMENTS...: runs the compiler with ROOT and every path below it written relative to the
# current directory, its own name included. A compile (-c) also gets the compiler's header directories from
# ROOT/deps/sysinclude.c or .c++ (one per line, in the compiler's order) in place of the built-in ones, when ROOT
# has that list. build.sh sets it as CMake's compiler and linker launcher with its output directory as ROOT, where
# links lead to every source tree and to the toolchain. The compiler then names a source file and a header, and
# records its options for the link-time compiler, the same way wherever the build and the toolchain lie.
# scripts/build-zlib-ng.sh sets it as the compiler launcher with the zlib-ng tree as ROOT (no list): the tree's own
# files are named the same way wherever the tree lies.
root=$1
shift
rel() { realpath -ms --relative-to=. "$1"; }
case $1 in *++) lang=c++ ;; *) lang=c ;; esac
args=()
compile=
for arg in "$@"; do
    case $arg in
        -c) compile=1 ;;
        "$root" | "$root"/*) arg=$(rel "$arg") ;;
        -I"$root" | -I"$root"/*) arg=-I$(rel "${arg#-I}") ;;
        --sysroot="$root"/*) arg=--sysroot=$(rel "${arg#--sysroot=}") ;;
    esac
    args+=("$arg")
done
if [ -n "$compile" ] && [ -f "$root/deps/sysinclude.$lang" ]; then
    # GCC replaces the name of a system header by its real path when that is shorter (how long depends on where
    # the toolchain lies): the names stay as given.
    args+=(-nostdinc -fno-canonical-system-headers)
    while read -r dir; do
        args+=(-isystem "$(rel "$dir")")
    done < "$root/deps/sysinclude.$lang"
fi
exec "${args[@]}"
