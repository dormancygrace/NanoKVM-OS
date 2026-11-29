#!/bin/bash
# relpath-cc.sh ROOT COMPILER ARGUMENTS...: runs the compiler with every path below ROOT written relative to the
# current directory. build.sh sets it as CMake's compiler launcher with its output directory as ROOT, where
# links lead to every source tree. The compiler then names a source file the same way in every build directory.
root=$1
shift
args=()
for arg in "$@"; do
    case $arg in
        "$root"/*) arg=$(realpath -ms --relative-to=. "$arg") ;;
        -I"$root"/*) arg=-I$(realpath -ms --relative-to=. "${arg#-I}") ;;
    esac
    args+=("$arg")
done
exec "${args[@]}"
