# shellcheck shell=sh
# shellcheck disable=SC2154 # the caller sets dev
# The boot images of the two slots, for nkos-migrate in the initramfs and
# nkos-slots in the running system. $dev is the partitions' name without the
# number. Slot A's images are in partitions 3, 5, 10, 12 and 14, slot B's in
# the partition behind each.
#
# U-Boot's header, the front of 5 and 6, is what a slot starts by: the first
# stage refuses a slot without it and starts the other one. It goes first and
# comes back last, so a slot with a mix of two systems never runs.

# Read back from the eMMC, not from the cache.
settle() { sync && echo 3 > /proc/sys/vm/drop_caches; }
# PARTITION KIB: zero the first KIB of it.
zero() { dd if=/dev/zero of="$dev$1" bs=1024 count="$2" conv=notrunc,fsync 2> /dev/null; }
same() { cmp -s "$dev$1" "$dev$2"; }
same_slots() { same 5 6 && same 3 4 && same 10 11 && same 12 13 && same 14 15; }

# TARGET [COMMAND]: make slot TARGET a copy of the other one. COMMAND changes
# what else belongs to the slot, while the slot cannot start.
copy_slot() {
    if [ "$1" = A ]; then from=1 to=0; else from=0 to=1; fi
    if same_slots; then
        ${2:-:} && sync
        return
    fi
    zero $((5 + to)) 4 && settle && ${2:-:} || return 1
    for part in 3 10 12 14; do
        dd if="$dev$((part + from))" of="$dev$((part + to))" bs=1048576 conv=notrunc,fsync 2> /dev/null || return 1
    done
    dd if="$dev$((5 + from))" of="$dev$((5 + to))" bs=4096 skip=1 seek=1 conv=notrunc,fsync 2> /dev/null && settle &&
        same 3 4 && same 10 11 && same 12 13 && same 14 15 || return 1
    dd if="$dev$((5 + from))" of="$dev$((5 + to))" bs=4096 count=1 conv=notrunc,fsync 2> /dev/null && settle && same 5 6
}
