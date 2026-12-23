#!/bin/bash
# Build the RustDesk endpoint (addons/rustdesk) for the Pro as a file tree
# that build-rootfs.sh packs into the image.
#
#   build-rustdesk.sh SERVER    the output directory of build-server.sh
#
# The SG2002's add-on (scripts/build-rustdesk-addon.py) is this source with the
# C906's instructions and a profile recorded there. Needs rustup or the
# compiler of addons/rustdesk/rust-toolchain.toml.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
server=$(realpath -e "${1:?provide the server output}")
source=$repo/addons/rustdesk
package=$repo/firmware/alpine/packages/nanokvm-rustdesk
target=aarch64-unknown-linux-musl
# Cargo names the settings of a target after it.
name=CARGO_TARGET_$(tr a-z- A-Z_ <<< "$target")
# The musl and libunwind of the sysroot, not rustup's older copies. The cores
# have no AES and SHA instructions.
export "${name}_LINKER=$server/sdk/cc" "CARGO_TARGET_DIR=$server/rustdesk-build"
export "${name}_RUSTFLAGS=-C link-self-contained=no -C target-cpu=cortex-a53 -C target-feature=+crt-static,-aes,-sha2 -L $server/sysroot/usr/lib"
cd "$source"
cargo build --color never --locked --release --target "$target" > "$server/rustdesk.log" 2>&1 ||
    { tail -n 50 "$server/rustdesk.log" >&2; exit 1; }
binary=$CARGO_TARGET_DIR/$target/release/nanokvm-rustdesk
llvm-readelf -h "$binary" | grep -q 'Machine:.*AArch64'
! llvm-readelf -l "$binary" | grep -q INTERP

p=$server/rustdesk
rm -rf "$p"
install -D -m 0755 "$binary" "$p/usr/bin/nanokvm-rustdesk"
install -D -m 0755 "$package/nanokvm-rustdesk.initd" "$p/etc/init.d/nanokvm-rustdesk"
install -D -m 0644 -t "$p/usr/share/licenses/nanokvm-rustdesk" LICENSE NOTICE
install -D -m 0644 -t "$p/usr/share/nanokvm-rustdesk" upstream.json
version=$(sed -n 's/^version = "\(.*\)"$/\1/p' Cargo.toml | head -n 1)-r0
commit=$(git -C "$repo" rev-parse HEAD)
printf '{"url": "https://github.com/dormancygrace/NanoKVM-OS/tree/%s/addons/rustdesk", "publication": "git-tree", "package_version": "%s", "build_profile": "release"}\n' \
    "$commit" "$version" > "$p/usr/share/nanokvm-rustdesk/source.json"
echo "$version" > "$server/rustdesk.version"
