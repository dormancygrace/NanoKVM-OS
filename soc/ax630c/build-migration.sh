#!/bin/bash
# Build the package that replaces the stock system of a Pro (migration.md)
# from a finished slot B archive (build-slot-b.sh) and its rootfs.img, with the
# shadow file beside it (build-rootfs.sh).
# Usage: build-migration.sh OUT SLOT_B_TAR ROOTFS_IMG VERSION
#
# The stock web interface takes nanokvm_pro_VERSION.tar.gz as a manual
# application update: three Debian packages with their checksums. The first
# one carries the migration beside its preinst and restarts the device from
# there, before dpkg replaces a file of the stock system. The other two are
# never reached; dpkg refuses them.
set -euo pipefail
[[ $# == 4 ]] || { head -n5 "$0" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
source "$here/../../scripts/check.sh"
version=${4#v}
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+(-beta(\.[1-9][0-9]*)?)?$ ]] || { echo "Invalid version $4" >&2; exit 2; }
mkdir -p "$1"
out=$(realpath "$1")
tar=$(realpath -e "$2")
rootfs=$(realpath -e "$3")
stage=$(mktemp -d "$out/migration.XXXXXX")
trap 'rm -rf "$stage"' EXIT
export SOURCE_DATE_EPOCH=0

# dpkg extracts the control archive before it runs preinst, so everything
# the migration needs travels there, as plain files in one directory.
d=$stage/pikvm/DEBIAN
mkdir -p "$d"
tar -xf "$tar" -C "$stage"
slot=$stage/nanokvm-pro-slot-b
(cd "$slot" && sha256sum -c --quiet --strict SHA256SUMS)
cp "$slot"/{atf,uboot,dtb,kernel}.img "$slot"/{optee.template,axpack.py,slot-optee.py,stock-emmc.sh,package-state} "$d/"
cp "$here"/tools/migrate{.sh,-stage.py} "$d/"
cp "$here/../../firmware/alpine/first-settings" "$d/"
cp "${rootfs%/*}/shadow" "$d/shadow"
check_present 'The root file system has no root in shadow' '^root:' "$d/shadow"
bash "$here/tools/carrier.sh" "$rootfs" "$stage/root.img"
gzip -n < "$stage/root.img" > "$d/root.img.gz"
gzip -dc "$d/root.img.gz" | cmp - "$stage/root.img"
for f in "$stage/root.img" "$d/root.img.gz"; do
    echo "${f##*/} $(stat -c %s "$f") $(sha256sum < "$f" | cut -d' ' -f1)"
done > "$d/ROOTPART"
rm "$stage/root.img"
(cd "$d" && sha256sum -- * > "$stage/SHA256SUMS" && mv "$stage/SHA256SUMS" .)

cat > "$d/preinst" <<'PREINST'
#!/bin/sh
# The stock web interface shows the first lines of what dpkg prints.
log=/var/log/nanokvm-migration.log
if ! message=$(bash "$(dirname "$0")/migrate.sh" --install 2>&1 >> "$log"); then
    echo "$message" >> "$log"
    echo "$message" | tail -n 2 >&2
    exit 1
fi
# The restart ends this. dpkg must not go on to replace the stock files.
sleep 600
exit 1
PREINST
for name in kvmcomm nanokvm; do
    mkdir -p "$stage/$name/DEBIAN"
    printf '#!/bin/sh\necho "The migration to NanoKVM OS did not start." >&2\nexit 1\n' > "$stage/$name/DEBIAN/preinst"
done

name=nanokvm_pro_$version
p=$stage/$name
mkdir "$p"
for app in pikvm kvmcomm nanokvmpro; do
    package=${app/nanokvmpro/nanokvm}
    printf '%s\n' "Package: $package" "Version: $version" 'Architecture: arm64' 'Priority: optional' \
        'Maintainer: NanoKVM OS <https://github.com/dormancygrace/NanoKVM-OS>' \
        'Description: Migration of a NanoKVM Pro to NanoKVM OS' > "$stage/$package/DEBIAN/control"
    chmod -R u=rwX,go=rX "$stage/$package"
    chmod 0755 "$stage/$package/DEBIAN/preinst"
    dpkg-deb --root-owner-group -Zgzip -z1 --build "$stage/$package" "$p/${app}_${version}_arm64.deb" > /dev/null
done
python3 - "$p" "$version" <<'JSON'
import base64, hashlib, json, sys
from pathlib import Path
for deb in sorted(Path(sys.argv[1]).glob('*.deb')):
    data = deb.read_bytes()
    app = deb.name.split('_')[0]
    deb.with_name(f'{app}_{sys.argv[2]}.json').write_text(json.dumps({
        'version': sys.argv[2], 'name': deb.name, 'size': len(data),
        'sha512': base64.b64encode(hashlib.sha512(data).digest()).decode()}) + '\n')
JSON
tar -C "$stage" --owner=0 --group=0 --numeric-owner --sort=name --mtime=@0 -c "$name" | gzip -n1 > "$stage/$name.tar.gz"
(cd "$stage" && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256")
mv "$stage/$name.tar.gz" "$stage/$name.tar.gz.sha256" "$out/"
