#!/bin/sh
# Makes vendor/nusb, the USB library with the two changes in patches/, from
# the crate file. Cargo.toml points there; run this once before cargo.
set -eu
cd "$(dirname "$0")"
version=0.2.7
sha256=18ef13beb3b3a8fc16fd7aea912ebd3d45dde00a9a5b968d0742297468065845
stamp="$version $(cat patches/*.patch | sha256sum | cut -d' ' -f1)"
[ "$(cat vendor/nusb/.prepared 2>/dev/null || true)" = "$stamp" ] && exit 0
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
