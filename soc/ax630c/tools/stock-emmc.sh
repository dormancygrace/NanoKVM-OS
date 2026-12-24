# shellcheck shell=bash
# Checks of a stock NanoKVM Pro running from slot A, and the write of the
# NanoKVM OS boot images to slot B: sourced by install-slot-b.sh and migrate.sh
# from the directory with the images. The caller defines fail() and has
# verified the files.
sys=/sys/block/mmcblk0

stock_system() {
    [[ $(tr -d '\0' </proc/device-tree/model) == NanoKVM-Pro ]] || fail "Unexpected board."
    grep -Fzxq 'axera,ax620e' /proc/device-tree/compatible || fail "Unexpected SoC."
    [[ -x /etc/init.d/S99checkboot && -d /etc/kvm && -d /kvmapp/server ]] || fail "Factory system required."
    [[ -d /run/systemd/system ]] || fail "Factory systemd required."
}
# The first file with data in /data below $1, or its image. Fails when it
# cannot look everywhere. The stock system keeps its own mark in /data.
user_files() {
    [[ ! -s $1/exfat.img ]] || { echo /exfat.img; return; }
    [[ -e $1/data || -L $1/data ]] || return 0
    find "$1/data/" -type f -size +0 ! -path "$1/data/.testfile" -print -quit
}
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
# Runs $1 for each slot B image; $temp holds BL32 rebuilt by slot-optee.py.
images() {
    "$1" 13 dtb_b 42496 2048 dtb.img
    "$1" 15 kernel_b 175616 131072 kernel.img
    "$1" 11 optee_b 38400 2048 "${temp:?}/optee.img"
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
# The layout and the running root; builds BL32 in $temp.
stock_layout() {
    slot_a
    partition 1 spl 0
    [[ $(cat "$sys/mmcblk0p1/size") == 1536 ]] || fail "Unexpected SPL size."
    python3 -B slot-optee.py optee.template "$temp/optee.img"
    partition 17 rootfs 568832
    [[ $(findmnt -rn -o MAJ:MIN -T /) == "$(cat "$sys/mmcblk0p17/dev")" ]] || fail "Wrong root device."
    [[ $(findmnt -rn -o FSTYPE -T /) == ext4 ]] || fail "Expected ext4."
    images target
}
select_slot_b() {
    local reg
    slot_a
    if ! /etc/init.d/S99checkboot systemB || ! reg=$(devmem 0x02390024 32) ||
       (( (reg & 0x3c) != 0x38 )); then
        /etc/init.d/S99checkboot systemA || true
        fail "Cannot confirm slot B. Verify factory slot A before reboot."
    fi
}
