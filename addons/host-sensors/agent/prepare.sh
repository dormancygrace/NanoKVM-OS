#!/bin/sh
# Run before building or testing. Keep the lockfile on crates.io so that
# dependency tools can read a clean checkout without first running this script.
set -eu
cd "$(dirname "$0")"
version=0.2.9
sha256=1de8b6d15f559f50760dad6c1b56fde4041f99dc96a08e55c2b41f44c7417ad9
tr -d '\r' < Cargo.toml | grep -Fxq "nusb = \"=$version\"" || {
	echo "Check the USB patches and update the nusb pin in prepare.sh" >&2
	exit 1
}
# Path overrides leave Cargo.lock intact. Both patches keep the crate's
# dependency graph unchanged. Do not overwrite a developer's own config.
config='.cargo/config.toml'
override='paths = ["vendor/nusb"]
[env]
NANOKVM_PATCHED_NUSB = "1"'
if [ -e .cargo/config ] || { [ -e "$config" ] && [ "$(cat "$config")" != "$override" ]; }; then
	echo "Expected the agent's nusb override in $config" >&2
	exit 1
fi
# macOS has another program for it.
sum256() {
	if command -v sha256sum >/dev/null 2>&1; then sha256sum; else shasum -a 256; fi | cut -d' ' -f1
}
stamp="$version $sha256 $(cat patches/*.patch | sum256)"
if [ "$(cat vendor/nusb/.prepared 2>/dev/null || true)" != "$stamp" ]; then
	work=$(mktemp -d)
	trap 'rm -rf "$work"' EXIT
	curl -fsSL --retry 5 -o "$work/nusb.crate" "https://static.crates.io/crates/nusb/nusb-$version.crate"
	[ "$(sum256 < "$work/nusb.crate")" = "$sha256" ] || {
		echo "nusb-$version.crate has another checksum" >&2
		exit 1
	}
	tar xzf "$work/nusb.crate" -C "$work"
	for change in patches/*.patch; do
		patch -s -p1 -d "$work/nusb-$version" < "$change"
	done
	echo "$stamp" > "$work/nusb-$version/.prepared"
	rm -rf vendor/nusb
	mkdir -p vendor
	mv "$work/nusb-$version" vendor/nusb
fi
if [ ! -f "$config" ] && [ ! -e .cargo/config ]; then
	mkdir -p .cargo
	(set -C; printf '%s\n' "$override" > "$config")
fi
