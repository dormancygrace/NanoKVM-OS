#!/bin/sh
# RUSTC_WRAPPER: cargo's --cap-lints allow for registry crates silences LLVM's warnings of functions without counts in
# the execution profile too: warn instead.
prev=
for a; do
    shift
    [ "$prev" = --cap-lints ] && [ "$a" = allow ] && a=warn
    set -- "$@" "$a"
    prev=$a
done
exec "$@"
