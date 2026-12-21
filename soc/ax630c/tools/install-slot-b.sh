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
[[ $(tr -d '\0' </proc/device-tree/model) == NanoKVM-Pro ]] || fail "Unexpected board."
grep -Fzxq 'axera,ax620e' /proc/device-tree/compatible || fail "Unexpected SoC."
[[ -x /etc/init.d/S99checkboot && -d /etc/kvm && -d /kvmapp/server ]] || fail "Factory system required."
[[ ! -e /nkos && ! -L /nkos ]] || fail "Existing /nkos found. This package is for first installation."
units=/etc/systemd/system
unit=nkos-slot-b.service
wants=$units/sysinit.target.wants
[[ -d /run/systemd/system && -d $wants ]] || fail "Factory systemd required."
for path in "$units/$unit" "$wants/$unit"; do
    [[ ! -e $path && ! -L $path ]] || fail "Existing $path found."
done
sys=/sys/block/mmcblk0
slot_a() {
    local reg
    reg=$(devmem 0x02390024 32)
    (( (reg & 0x1c) == 0x14 )) || fail "Boot and confirm factory slot A first."
}
partition() {
    local p=$sys/mmcblk0p$1
    [[ -b /dev/mmcblk0p$1 && $(cat "$p/start") == "$3" ]] || fail "Unexpected offset for $2."
    grep -Fxq "PARTNAME=$2" "$p/uevent" || fail "Unexpected partition $1."
}
target() {
    local p=$sys/mmcblk0p$1
    partition "$1" "$2" "$3"
    [[ $(cat "$p/size") == "$4" ]] || fail "Wrong size for $2."
    [[ $(stat -c%s "$5") -gt 1024 && $(stat -c%s "$5") -le $((512 * $4)) ]] || fail "Wrong image size for $2."
    local number holders
    number=$(cat "$p/dev")
    awk -v dev="$number" '$3 == dev {exit 1}' /proc/self/mountinfo || fail "Cannot confirm $2 is unmounted."
    holders=$(ls -A "$p/holders")
    [[ -z $holders ]] || fail "In use by another device."
}
images() {
    "$1" 13 dtb_b 42496 2048 dtb.img
    "$1" 15 kernel_b 175616 131072 kernel.img
    "$1" 11 optee_b 38400 2048 "$temp/optee.img"
    "$1" 6 uboot_b 6656 3072 uboot.img
    "$1" 4 atf_b 3072 512 atf.img
}
write_image() {
    local dev=/dev/mmcblk0p$1
    slot_a
    target "$@"
    dd if="$5" of="$dev" bs=1M conv=fsync,notrunc
    cmp -n "$(stat -c%s "$5")" "$5" "$dev"
    echo "Verified $2"
}
slot_a
partition 1 spl 0
[[ $(cat "$sys/mmcblk0p1/size") == 1536 ]] || fail "Unexpected SPL size."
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
python3 -B slot-optee.py optee.template "$temp/optee.img"
partition 17 rootfs 568832
[[ $(findmnt -rn -o MAJ:MIN -T /) == "$(cat "$sys/mmcblk0p17/dev")" ]] || fail "Wrong root device."
[[ $(findmnt -rn -o FSTYPE -T /) == ext4 ]] || fail "Expected ext4."
[[ $(df -Pk / | awk 'NR == 2 {print $4}') -ge 1310720 ]] || fail "Free at least 1.25 GiB on /."
images target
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
slot_a
if ! /etc/init.d/S99checkboot systemB || ! reg=$(devmem 0x02390024 32) ||
   (( (reg & 0x3c) != 0x38 )); then
    /etc/init.d/S99checkboot systemA || true
    fail "Cannot confirm slot B. Verify factory slot A before reboot."
fi
echo "Slot B is ready. Run reboot to start it."
