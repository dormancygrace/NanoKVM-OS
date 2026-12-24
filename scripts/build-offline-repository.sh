#!/bin/sh
# Plan against the public base's installed packages. No APK payload, maintainer
# script or transaction hook ever runs in the signer.
set -eu
export LC_ALL=C
root=/work/offline-root
arch=$(cat /work/arch)
apk_target() {
    apk --arch "$arch" --root "$root" --keys-dir /work/offline-keys \
        --repositories-file /work/offline-repositories "$@"
}
if [ "$1" = plan ]; then
    mkdir -p /work/offline /work/fetched /work/offline-keys "$root/lib/apk/db" "$root/etc/apk" "$root/var/cache/apk"
    cp /usr/share/apk/keys/"$arch"/*.pub /work/published/*.pub /work/release/*.pub /work/offline-keys/
    printf '%s\n' /work/repo/Packages.adb "$(cat /work/addons.list)" \
        https://dl-cdn.alpinelinux.org/alpine/v3.25/main \
        https://dl-cdn.alpinelinux.org/alpine/v3.25/community > /work/offline-repositories
    # No global upgrade: already installed providers are eligible, including
    # those no longer present in Alpine's rolling stable package indexes.
    for base in /work/delta/bases/*; do
        cp "$base/world" "$root/etc/apk/world"
        cp "$base/installed" "$root/lib/apk/db/installed"
        if [ "$base" = /work/delta/bases/0 ]; then apk_target update; fi
        # shellcheck disable=SC2046
        apk_target add --simulate $(cat "$base/roots") > "$base/plan"
    done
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
        cp "/work/fetched/$file" .
    fi
done < /work/delta/fetch
apk --sign-key /work/keys/release.key --allow-untrusted mkndx \
    --description "NanoKVM OS $2 offline" --output Packages.adb ./*.apk
apk --keys-dir /work/release verify Packages.adb
apk --keys-dir /work/release adbdump --format=json Packages.adb > /work/delta/selected.json
# Exercise the device transaction using its installed NanoKVM targets and only the staged files.
for base in /work/delta/bases/*; do
    cp "$base/world" "$root/etc/apk/world"
    cp "$base/installed" "$root/lib/apk/db/installed"
    # shellcheck disable=SC2046
    set -- $(awk -F: '$1 == "P" && ($2 == "nanokvm" || $2 ~ /^nanokvm-/) {print $2}' "$base/installed")
    [ "$#" -gt 0 ] || exit 1
    apk --root "$root" --arch "$arch" --keys-dir /work/release --no-network --no-cache \
        --repositories-file=/dev/null --repository=/work/offline/Packages.adb \
        upgrade --no-self-upgrade --simulate "$@" > "$base/offline-plan"
done
cp /work/delta/minimum-version .
