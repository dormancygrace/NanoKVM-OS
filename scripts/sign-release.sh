#!/bin/bash
# Sign the APK repository of a release built with platform/build.sh -u:
#
#   scripts/sign-release.sh -o OUTPUT (-e ECKEY | -d)
#
# The Release workflow's sign job runs this and no build tool, as it holds
# the release key. OUTPUT/release/apk/recipes/ARCH has the packages of one chip
# (each has an OUTPUT of its own), signed with the throwaway build key,
# and both indexes.
#   - Reused packages (changed: false in packages.json) are files of an
#     earlier release and must verify with a published key.
#   - The changed ones get the release signature in place of the build key's.
#     Only the first gzip stream, the signature, changes, so their identity
#     (the control hash) stays; their size does not.
#   - Both indexes are made anew from the final files and signed.
#   - BUILD_OFFLINE_UPDATE=true also signs the incremental offline repository
#     for a public release and its SHA-256 manifest.
# apk and abuild-sign come from Alpine's x86_64 minirootfs, checked against
# platform/sources.lock, and Alpine's signed repository. -d signs with an EC
# test key in OUTPUT/keys, as platform/build.sh -d does.
set -euo pipefail
export PATH=/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin LC_ALL=C
umask 022
# Only the host-side reader of public release metadata needs the API token.
metadata_token=${GH_TOKEN:-}
unset GH_TOKEN
here=$(cd "$(dirname "$0")" && pwd)
repo=$(dirname "$here")
out=
eckey=
devkey=
while getopts o:e:d opt; do
    case $opt in
        o) out=$(realpath -m "$OPTARG") ;; e) eckey=$(realpath "$OPTARG") ;; d) devkey=1 ;;
        *) sed -n '2,/^set -euo/{ /^#/s/^# \{0,1\}//p; }' "$0" >&2; exit 2 ;;
    esac
done
[ -n "$out" ] && [ -n "$eckey$devkey" ] && { [ -z "$eckey" ] || [ -z "$devkey" ]; } || {
    echo "usage: $0 -o OUTPUT (-e ECKEY | -d)" >&2; exit 2; }
version=${NANOKVM_VERSION:-$(sed -n 's/^NANOKVM_VERSION=//p' "$repo/firmware/alpine/release.env")}
manifests=("$out"/release/apk/recipes/*/packages.json)
[ "${#manifests[@]}" = 1 ] && [ -f "${manifests[0]}" ] || { echo "$out/release/apk/recipes must have one packages.json" >&2; exit 1; }
dir=${manifests[0]%/packages.json}
# The chip whose packages these are (package-versions.py manifest).
chip_facts=$(python3 "$here/chips.py" shell "$(python3 -c 'import json, sys
print(json.load(open(sys.argv[1])).get("chip", "sg2002"))' "${manifests[0]}")")
eval "$chip_facts"
arch=$chip_arch addons=$repo/$chip_addons_list
[ "${dir##*/}" = "$arch" ] || { echo "$dir: the packages of this chip are for $arch" >&2; exit 1; }
bundle=$out/release/NanoKVM-OS-$version-${chip_infix}offline.tar
delta=(--chip "$chip_feed")
as_root() { if [ "$(id -u)" = 0 ]; then "$@"; else sudo "$@"; fi; }

# The key, checked as platform/build.sh checks it.
if [ -n "$eckey" ]; then
    "$here/check-release-key.sh" "$eckey"
else
    echo "Signing with a local EC test key: do not publish this repository" >&2
    mkdir -p "$out/keys"
    eckey=$(find "$out/keys" -maxdepth 1 -name 'nanokvm-test-ec-*.key' | LC_ALL=C sort | head -n 1)
    if [ -z "$eckey" ]; then
        tmp=$out/keys/new-ec
        openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out "$tmp.key" 2> /dev/null
        openssl pkey -in "$tmp.key" -pubout -out "$tmp.pub" 2> /dev/null
        eckey=$out/keys/nanokvm-test-ec-$(openssl pkey -pubin -in "$tmp.pub" -outform DER | sha256sum | cut -c1-8).key
        mv "$tmp.key" "$eckey"
        mv "$tmp.pub" "${eckey%.key}.pub"
    fi
    "$here/check-ec-key.sh" "$eckey" "${eckey%.key}.pub"
fi
ecpub=${eckey%.key}.pub
pubname=${ecpub##*/}

# The repository must contain exactly the OS packages listed in packages.json.
mapfile -t reused < <(python3 -c 'import json, sys
for p in json.load(open(sys.argv[1]))["packages"].values():
    p["changed"] or print(p["apk"])' "$dir/packages.json")
mapfile -t changed < <(python3 -c 'import json, sys
for p in json.load(open(sys.argv[1]))["packages"].values():
    p["changed"] and print(p["apk"])' "$dir/packages.json")
core=("${reused[@]}" "${changed[@]}")
[ "$(cd "$dir" && find . -maxdepth 1 -name '*.apk' | sed 's|^\./||' | LC_ALL=C sort)" = \
  "$(printf '%s\n' "${core[@]}" | LC_ALL=C sort)" ] || {
    echo "$dir has other packages than packages.json" >&2; exit 1; }
# The signer: Alpine's x86_64 minirootfs with abuild, without mounts, so
# that its removal can never reach the host's /dev or /proc.
root=$out/signer
cleanup() { as_root rm -rf --one-file-system "$root"; }
trap cleanup EXIT
cleanup
"$here/alpine-signer.sh" "$root" abuild
# Host TMPDIR may be outside this root; abuild-sign creates temporary files.
signer() { as_root chroot "$root" /usr/bin/env TMPDIR=/tmp "$@"; }
as_root install -d -m 0700 "$root/work/keys"
as_root install -m 0600 "$eckey" "$root/work/keys/release.key"
as_root install -d "$root/work/published" "$root/work/release" "$root/work/repo" "$root/work/resign"
for pub in "$repo"/firmware/alpine/keys/*.pub; do as_root install -m 0644 "$pub" "$root/work/published/"; done
as_root install -m 0644 "$ecpub" "$root/work/release/$pubname"
as_root cp "$dir"/*.apk "$root/work/repo/"

# Reused packages carry a published signature; the changed ones get the
# release signature and must then verify with it alone.
[ "${#reused[@]}" -eq 0 ] || signer /sbin/apk --keys-dir /work/published verify "${reused[@]/#//work/repo/}"
# The packages are taken apart and put together as this user; only the
# control stream goes through the signer.
w=$(mktemp -d)
trap 'rm -rf "$w"; cleanup' EXIT
for apk in "${changed[@]}"; do
    python3 "$here/apk_resign.py" split "$dir/$apk" "$w"
    as_root install -m 0644 "$w/control.tar.gz" "$root/work/resign/control.tar.gz"
    signer abuild-sign -q -t RSA256 -k /work/keys/release.key -p "$pubname" /work/resign/control.tar.gz
    as_root cat "$root/work/resign/control.tar.gz" > "$w/control.tar.gz"
    python3 "$here/apk_resign.py" join "$w/$apk" "$w" "$pubname"
    as_root install -m 0644 "$w/$apk" "$root/work/repo/$apk"
    rm -f "$w"/*
done
[ "${#changed[@]}" -eq 0 ] || signer /sbin/apk --keys-dir /work/release verify "${changed[@]/#//work/repo/}"
# The indexes, from the final files: the v2 index of the core packages as
# abuild makes it, the v3 index of the same OS packages. Every signature was checked above.
signer /bin/sh -euc 'cd /work/repo
arch=$1; shift
/sbin/apk index --no-warnings --quiet --allow-untrusted --rewrite-arch "$arch" --description "recipes " \
    --output APKINDEX.tar.gz "$@"' sh "$arch" "${core[@]}"
signer abuild-sign -q -t RSA256 -k /work/keys/release.key -p "$pubname" /work/repo/APKINDEX.tar.gz
signer /bin/sh -euc 'cd /work/repo
version=$1; shift
/sbin/apk --sign-key /work/keys/release.key --allow-untrusted mkndx \
    --description "NanoKVM OS $version" --output Packages.adb "$@"' sh "$version" "${core[@]}"
signer /sbin/apk --keys-dir /work/release verify /work/repo/APKINDEX.tar.gz /work/repo/Packages.adb

# Public releases ship an offline delta from the preceding public version.
# Packages-only publications keep their existing Pages-only layout.
if [ "${BUILD_OFFLINE_UPDATE:-false}" = true ]; then
    GH_TOKEN="$metadata_token" python3 "$here/offline_delta.py" prepare "$version" "$out/release/installed-packages.txt" "$w/delta" "${delta[@]}"
fi
if [ -d "$w/delta" ]; then
    as_root cp -r "$w/delta" "$root/work/delta"
    as_root install -m 0644 "$addons" "$root/work/addons.list"
    echo "$arch" | as_root tee "$root/work/arch" > /dev/null
    as_root install -m 0755 "$here/build-offline-repository.sh" "$root/work/build-offline-repository.sh"
    signer /bin/sh /work/build-offline-repository.sh plan
    for base in "$w/delta/bases"/*; do
        as_root cat "$root/work/delta/bases/${base##*/}/plan" > "$base/plan"
    done
    python3 "$here/offline_delta.py" plan "$w/delta"
    as_root install -m 0644 "$w/delta/fetch" "$root/work/delta/fetch"
    signer /bin/sh /work/build-offline-repository.sh fetch "$version"
    for base in "$w/delta/bases"/*; do
        as_root cat "$root/work/delta/bases/${base##*/}/offline-plan" > "$base/offline-plan"
    done
    as_root cat "$root/work/delta/selected.json" > "$w/delta/selected.json"
    python3 "$here/offline_delta.py" finish "$w/delta"
    as_root install -m 0644 "$w/delta/installed-db" "$w/delta"/installed-db.* "$root/work/offline/"
    (
        cd "$root/work/offline"
        printf '%s\n' Packages.adb minimum-version installed-db installed-db.* *.apk | sort > "$w/files"
        [ "$(wc -l < "$w/files")" -le 4096 ] || { echo "Too many offline repository files" >&2; exit 1; }
        xargs -a "$w/files" sha256sum -- > "$w/SHA256SUMS"
        openssl dgst -sha256 -sign "$eckey" -out "$w/SHA256SUMS.sig" "$w/SHA256SUMS"
        tar --format=ustar --mtime=@0 --owner=0 --group=0 --numeric-owner --mode=0644 \
            -cf "$bundle.tmp" --verbatim-files-from -T "$w/files" -C "$w" SHA256SUMS SHA256SUMS.sig
        [ "$(stat -c %s "$bundle.tmp")" -le $((256 * 1024 * 1024)) ] || {
            echo "Offline update exceeds the 256 MiB upload limit" >&2; exit 1; }
        mv "$bundle.tmp" "$bundle"
    )
elif [ "${BUILD_OFFLINE_UPDATE:-false}" = true ]; then
    touch "$out/offline-no-baseline"
fi
as_root rm -rf "$root/work/keys"

# Back to OUTPUT, with packages.json for the new files and the release key's
# public half in place of the build key's.
for file in "${changed[@]}" APKINDEX.tar.gz Packages.adb; do
    as_root cat "$root/work/repo/$file" > "$dir/$file.new"
    mv "$dir/$file.new" "$dir/$file"
done
cp "$dir/packages.json" "$out/release/packages.json.build"
python3 "$here/package-versions.py" manifest --versions "$out/release/packages.json.build" --repo "$dir"
rm -f "$out/release/packages.json.build" "$out/release/apk"/*.pub
cp "$ecpub" "$out/release/apk/"
echo "Signed $dir with $pubname: ${#changed[@]} packages re-signed, ${#reused[@]} reused"
