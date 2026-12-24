#!/bin/bash
# Replace the stock system of a NanoKVM Pro with NanoKVM OS, partitions
# included (../migration.md). Run from the package on the stock system in slot A.
#
#   migrate.sh --check [--erase-data]     check the device, change nothing
#   migrate.sh --install [--erase-data]   prepare the migration and restart
#   migrate.sh --status                   what became of the last migration
#   migrate.sh --cancel                   drop a prepared migration
set -euo pipefail
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
umask 077
cd -- "$(dirname -- "$0")"
fail() { echo "Migration stopped. $*" >&2; exit 1; }
mode=${1:---check} erase=${2:-}
case "$mode" in
    --check | --install | --status | --cancel) ;;
    *) fail "Use --check, --install, --status or --cancel." ;;
esac
[[ $# -le 2 && ( -z $erase || $erase == --erase-data ) && $EUID == 0 ]] || fail "Run as root with a single option."
exec 9< /dev/mmcblk0
flock -n 9 || fail "The eMMC is busy."
sha256sum -c --strict --quiet SHA256SUMS || fail "The package is damaged."
# shellcheck source=soc/ax630c/tools/stock-emmc.sh
source ./stock-emmc.sh
stage() { python3 -B migrate-stage.py "$1" || exit 1; }
stock_system
partition 9 logo_b 24064
[[ $(cat "$sys/mmcblk0p9/size") == 12288 ]] || fail "Wrong size for logo_b."
# The mark in the slot register that a restart was asked for: nkos-migrate
# starts only with it. The set and clear aliases touch no other bit.
request() { devmem "$1" 32 0x2000000; }
cancel() {
    local found
    found=$(stage prepared) || exit 1
    [[ -n $found ]] || return 0
    request 0x0239002c
    stage clear
    /etc/init.d/S99checkboot systemA
}
case "$mode" in
    --status) stage status; exit ;;
    --cancel) cancel; echo "No migration is prepared. The stock system stays."; exit ;;
esac

temp=$(mktemp -d /run/nkos-migrate.XXXXXX)
prepared=
cleanup() {
    rm -rf "$temp"
    [[ -z $prepared ]] || (cancel) || echo "Run --cancel before you restart the device." >&2
}
trap cleanup EXIT
slot_a
# The new system takes the whole partition: only an empty /data passes unasked.
if [[ $erase != --erase-data ]]; then
    used=$(user_files '') || [[ -n $used ]] ||
        fail "Cannot read all of /data, which the migration erases. Run migrate.sh with --erase-data if nothing in it is needed."
    [[ -z $used ]] || fail "The migration erases all files, among them ${used%%$'\n'*}. Copy what you need and delete the images, or run migrate.sh with --erase-data."
fi
need=$(awk '{ kib += $2 / 1024 } END { printf "%d", kib + 65536 }' ROOTPART)
[[ $(df -Pk / | awk 'NR == 2 {print $4}') -ge $need ]] || fail "Free at least $((need / 1024)) MiB on /."
stock_layout
notes=$(stage settings)
echo "$notes"
echo "The device can be migrated. This erases the stock system and all files on it, with no way back but Sipeed's USB recovery."
[[ $mode == --install ]] || exit 0

prepared=1
stage stage
if [[ -e /nkos/boot-once ]]; then
    # A slot B installation shares the boot images that change now.
    rm -f /nkos/boot-once
fi
images write_image
sync
echo 3 > /proc/sys/vm/drop_caches
check_image() { cmp -n "$(stat -c%s "$5")" "$5" "/dev/mmcblk0p$1"; }
images check_image
slot_a
stage arm
request 0x02390028
select_slot_b
sync
systemctl --no-block reboot
prepared=
echo "The device restarts and finishes the migration. This takes a few minutes. Keep the power connected."
