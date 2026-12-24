#!/bin/bash
# Run from a verified release archive on the stock NanoKVM Pro.
set -euo pipefail
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
umask 077
cd -- "$(dirname -- "$0")"
fail() { echo "Slot B installation stopped. $*" >&2; exit 1; }
mode=${1:---check}
case "$mode" in
    --check|--install) ;;
    *) fail "Use --check or --install." ;;
esac
(( $# <= 1 && EUID == 0 )) || fail "Run as root with a single option."
exec 9< /dev/mmcblk0
flock -n 9 || fail "The eMMC is busy."
sha256sum -c --strict SHA256SUMS
# shellcheck source=soc/ax630c/tools/stock-emmc.sh
source ./stock-emmc.sh
stock_system
[[ ! -e /nkos && ! -L /nkos ]] || fail "Existing /nkos found. This package is for first installation."
units=/etc/systemd/system
unit=nkos-slot-b.service
wants=$units/sysinit.target.wants
[[ -d $wants ]] || fail "Factory systemd required."
for path in "$units/$unit" "$wants/$unit"; do
    [[ ! -e $path && ! -L $path ]] || fail "Existing $path found."
done
stage=
temp=$(mktemp -d /run/nkos-install.XXXXXX)
cleanup() {
    rm -f "$temp/optee.img"
    rmdir "$temp"
    if [[ -n ${stage:-} ]]; then
        rm -f "$stage"
        rmdir /nkos 2>/dev/null || true
    fi
}
trap cleanup EXIT
stock_layout
[[ $(df -Pk / | awk 'NR == 2 {print $4}') -ge 1835008 ]] || fail "Free at least 1.75 GiB on /."
gzip -dc rootfs.img.gz | sha256sum | awk '{print $1 "  rootfs.img"}' | cmp - ROOTFS.sha256
echo "Factory slot A and slot B layout verified."
[[ $mode == --install ]] || exit 0
mkdir -m 0700 /nkos
stage=$(mktemp /nkos/rootfs.XXXXXX)
gzip -dc rootfs.img.gz >"$stage"
sync
[[ $(sha256sum "$stage" | cut -d" " -f1) == "$(cut -d" " -f1 ROOTFS.sha256)" ]] || fail "Root image readback failed."
images write_image
partition 17 rootfs 568832
mv "$stage" /nkos/rootfs.img
stage=
install -m 0700 start-slot-b.sh /nkos/start-slot-b.sh
install -m 0644 "$unit" "$units/$unit"
: >/nkos/boot-once
# The installer selects B directly. Count that first attempt too.
ln /nkos/boot-once /nkos/attempted
sync
ln -s "../$unit" "$wants/$unit"
sync
select_slot_b
echo "Slot B is ready. Run reboot to start it."
