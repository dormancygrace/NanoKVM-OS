#!/bin/sh
# Run before building or testing. Keep the lockfile on crates.io so that
# dependency tools can read a clean checkout without first running this script.
set -eu
cd "$(dirname "$0")"
version=0.2.7
sha256=18ef13beb3b3a8fc16fd7aea912ebd3d45dde00a9a5b968d0742297468065845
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
stamp="$version $sha256 $(cat patches/*.patch | sha256sum | cut -d' ' -f1)"
if [ "$(cat vendor/nusb/.prepared 2>/dev/null || true)" != "$stamp" ]; then
	work=$(mktemp -d)
	trap 'rm -rf "$work"' EXIT
	curl -fsSL --retry 5 -o "$work/nusb.crate" "https://static.crates.io/crates/nusb/nusb-$version.crate"
	echo "$sha256  $work/nusb.crate" | sha256sum -c - >/dev/null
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
