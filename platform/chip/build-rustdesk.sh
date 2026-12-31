#!/bin/bash
# Build the RustDesk endpoint (addons/rustdesk) for a chip as a file tree for its
# package (stage-packages.sh).
#
#   build-rustdesk.sh CHIP SERVER             the output directory of build-server.sh
#   build-rustdesk.sh CHIP SERVER PGO-DIR     only the daemon that records an execution profile, and its load, in
#                                             PGO-DIR (pgo/README.md)
#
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
build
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
