#!/bin/sh
# Plan against the public base's installed packages. No APK payload, maintainer
# script or transaction hook ever runs in the signer.
set -eu
export LC_ALL=C
root=/work/offline-root
apk_target() {
    apk --arch riscv64 --root "$root" --keys-dir /work/offline-keys \
        --repositories-file /work/offline-repositories "$@"
}
if [ "$1" = plan ]; then
    mkdir -p /work/offline /work/fetched /work/offline-keys "$root/lib/apk/db" "$root/etc/apk" "$root/var/cache/apk"
    cp /usr/share/apk/keys/riscv64/*.pub /work/published/*.pub /work/release/*.pub /work/offline-keys/
    cp /work/delta/world "$root/etc/apk/world"
    cp /work/delta/installed "$root/lib/apk/db/installed"
    printf '%s\n' /work/repo/Packages.adb "$(cat /work/addons.list)" \
        https://dl-cdn.alpinelinux.org/alpine/v3.24/main \
        https://dl-cdn.alpinelinux.org/alpine/v3.24/community > /work/offline-repositories
    apk_target update
    # No global upgrade: already installed providers are eligible, including
    # those no longer present in Alpine's rolling stable package indexes.
    set -f
    # shellcheck disable=SC2046
    apk_target add --simulate $(cat /work/delta/roots) > /work/delta/plan
    exit
fi

# Only solver-selected coordinates reach the repository. Fetch uses the
# authenticated source indexes, including the index-only-signed add-ons.
cd /work/offline
while IFS='=' read -r name revision; do
    file=$name-$revision.apk
    if [ -f "/work/repo/$file" ]; then
        cp "/work/repo/$file" .
    else
        apk_target fetch --all-matches --output /work/fetched "$name"
        mv "/work/fetched/$file" .
    fi
done < /work/delta/fetch
apk --sign-key /work/keys/release.key --allow-untrusted mkndx \
    --description "NanoKVM OS $2 offline" --output Packages.adb ./*.apk
apk --keys-dir /work/release verify Packages.adb
apk --keys-dir /work/release adbdump --format=json Packages.adb > /work/delta/selected.json
# Exercise the device transaction using its installed NanoKVM targets and only the staged files.
set -f
# shellcheck disable=SC2046
set -- $(awk -F: '$1 == "P" && ($2 == "nanokvm" || $2 ~ /^nanokvm-/) {print $2}' /work/delta/installed)
[ "$#" -gt 0 ] || exit 1
apk --root "$root" --arch riscv64 --keys-dir /work/release --no-network --no-cache \
    --repositories-file=/dev/null --repository=/work/offline/Packages.adb \
    upgrade --no-self-upgrade --simulate "$@" > /work/delta/offline-plan
cp /work/delta/base-version .
