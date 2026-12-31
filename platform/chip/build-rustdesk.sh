#!/bin/bash
# Build the RustDesk endpoint (addons/rustdesk) for a chip as a file tree for its
# package (stage-packages.sh).
#
#   build-rustdesk.sh CHIP SERVER             the output directory of build-server.sh
#   build-rustdesk.sh CHIP SERVER PGO-DIR     only the daemon that records an execution profile, and its load, in
#                                             PGO-DIR (pgo/README.md)
#
# The daemon is optimized with the execution profile recorded for the chip, soc/CHIP/profile/rustdesk, if there is one.
# The SG2002's add-on (scripts/build-rustdesk-addon.py) is this source with the
# C906's instructions and a profile recorded there. Needs rustup or the
# compiler of addons/rustdesk/rust-toolchain.toml.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
source "$repo/scripts/check.sh"
chip=$1 server=$(realpath -e "${2:?provide the server output}")
source "$repo/soc/$chip/build.conf"
source=$repo/addons/rustdesk
package=$repo/firmware/alpine/packages/nanokvm-rustdesk
target=${rust_target:?}
# Cargo names the settings of a target after it.
name=CARGO_TARGET_$(tr a-z- A-Z_ <<< "$target")
# The musl and libunwind of the sysroot, not rustup's older copies (rust-flags).
export "${name}_LINKER=$server/sdk/cc" "CARGO_TARGET_DIR=$server/rustdesk-build"
export "${name}_RUSTFLAGS=$(cat "$repo/soc/$chip/rust-flags") -L $server/sysroot/usr/lib"
pgo=
[ -z "${3:-}" ] || pgo=$(realpath -m -- "$3")
cd "$source"
# The compiler file there names the targets of the first chips.
! command -v rustup > /dev/null || rustup target add "$target"
build() {
    cargo build --color never --locked --release --target "$target" > "$server/rustdesk.log" 2>&1 ||
        { tail -n 50 "$server/rustdesk.log" >&2; exit 1; }
}
if [ -n "$pgo" ]; then
    export CARGO_TARGET_DIR=$server/rustdesk-pgo
    mkdir -p "$pgo"
    (cd pgo/load && build)
    cp "$CARGO_TARGET_DIR/$target/release/rdload" "$pgo/"
    declare "${name}_RUSTFLAGS+= -C profile-generate=/var/tmp/nanokvm-rustdesk-pgo"
    build
    cp "$CARGO_TARGET_DIR/$target/release/nanokvm-rustdesk" "$pgo/nanokvm-rustdesk-pgo-generate"
    exit
fi
profile=$repo/soc/$chip/profile/rustdesk/nanokvm-rustdesk.proftext.xz
if [ -f "$profile" ]; then
    # Rust's symbols hash the crates' versions, so an update of one renames functions that did not change: their
    # records get the new names and the daemon is built again, as scripts/build-rustdesk-addon.py does.
    rustlib=$(rustc --print sysroot)/lib/rustlib
    bin=$rustlib/$(rustc -vV | sed -n 's/^host: //p')/bin
    flags=${name}_RUSTFLAGS
    plain=${!flags}
    # cargo's --cap-lints allow silences LLVM's profile warnings.
    export RUSTC_WRAPPER=$repo/platform/chip/rustc-warnings.sh
    # Only a real build shows the warnings of registry crates: cargo repeats a finished one's for this crate alone.
    rm -rf "$CARGO_TARGET_DIR"
    with_profile() {
        xz -dcf "$1" > "$server/rustdesk.proftext"
        # A name of its own for each content: cargo builds again when the flags change, not when the file does.
        local use=$server/rustdesk-$(sha256sum < "$server/rustdesk.proftext" | cut -c1-16).profdata
        "$bin/llvm-profdata" merge -o "$use" "$server/rustdesk.proftext"
        declare -gx "$flags=$plain -C profile-use=$use -C llvm-args=-pgo-warn-missing-function"
        build
        without=$(grep -cE 'no profile data available for function|function control flow change detected' "$server/rustdesk.log" || true)
    }
    with_profile "$profile"
    if [ "$without" != 0 ]; then
        # Cargo lists the rlibs of this build again, without building: the directory may hold an older build's too.
        cargo build --locked --release --target "$target" --message-format=json > "$server/rustdesk.json" 2> /dev/null
        python3 "$repo/scripts/rust_profile_rename.py" "$profile" "$server/rustdesk.log" \
            "$server/rustdesk.renamed.proftext" --build "$bin" "$server/rustdesk.json" "$rustlib/$target/lib"
        # Without a renamed record it would be the same build, finished.
        cmp -s "$server/rustdesk.renamed.proftext" "$server/rustdesk.proftext" ||
            with_profile "$server/rustdesk.renamed.proftext"
    fi
    functions=$(grep -c '^# Func Hash:' "$server/rustdesk.proftext")
    echo "execution profile: $functions functions, $without of this build without counts"
    [ "$without" -le $((functions / 10)) ] ||
        { echo "$profile does not fit this build: record it again (pgo/README.md)" >&2; exit 1; }
else
    build
fi
binary=$CARGO_TARGET_DIR/$target/release/nanokvm-rustdesk
llvm-readelf -h "$binary" | check_present "$binary is not for ${rust_machine:?}" "Machine:.*$rust_machine"
llvm-readelf -l "$binary" | check_absent "$binary is not static" INTERP

p=$server/rustdesk
rm -rf "$p"
install -D -m 0755 "$binary" "$p/usr/bin/nanokvm-rustdesk"
install -D -m 0755 "$package/nanokvm-rustdesk.initd" "$p/etc/init.d/nanokvm-rustdesk"
install -D -m 0644 -t "$p/usr/share/licenses/nanokvm-rustdesk" LICENSE NOTICE
install -D -m 0644 -t "$p/usr/share/nanokvm-rustdesk" upstream.json
version=$(sed -n 's/^version = "\(.*\)"$/\1/p' Cargo.toml | head -n 1)
case ${rustdesk_revision:-} in
    "$version"-r*) echo "$rustdesk_revision" ;;
    *) echo "$version-r0" ;;
esac > "$server/rustdesk.version"
