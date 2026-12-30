#!/bin/sh
# When nkos-data may format the data partition: mount_partition() with a file
# for the partition and stand-ins for mkfs, mount and sync. And where split()
# puts it.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
mkdir "$t/bin"
cat > "$t/bin/mkfs.exfat" <<'EOF'
#!/bin/sh
for data; do :; done
echo "mkfs with $(cat "$NKOS/data-state")" >> "$NKOS/log"
[ ! -e "$NKOS/cut" ] || { printf 'xxxEXFAT   half' > "$data"; exit 1; }
printf 'xxxEXFAT   new' > "$data"
EOF
cat > "$t/bin/mount" <<'EOF'
#!/bin/sh
grep -q '^xxxEXFAT   [on]' "$5"
EOF
printf '#!/bin/sh\n' > "$t/bin/sync"
chmod +x "$t/bin/"*
export PATH="$t/bin:$PATH" NKOS="$t/nkos"

# STATE VOLUME: STATE "-" is none, "?" one that cannot be read.
setup() {
    rm -rf "$NKOS" && mkdir "$NKOS"
    case $1 in -) ;; \?) mkdir "$NKOS/data-state" ;; *) echo "$1" > "$NKOS/data-state" ;; esac
    if [ "$2" = unreadable ]; then mkdir "$NKOS/p18"; else printf '%s' "$2" > "$NKOS/p18"; fi
}
boot() {
    setup "$2" "$3"
    again "$1"
}
again() {
    name=$1 rc=0
    # shellcheck disable=SC1091,SC2034
    (ewarn() { :; }; . "$here/rootfs/etc/init.d/nkos-data"
        nkos=$NKOS data=$NKOS/p18 data_check=$NKOS/check; mount_partition) 2> /dev/null || rc=$?
}
# STATUS LOG VOLUME STATE
expect() {
    got="$([ $rc = 0 ] && echo mounted || echo refused)|$(cat "$NKOS/log" 2> /dev/null || :)|$(cat "$NKOS/p18" 2> /dev/null || :)|$(cat "$NKOS/data-state" 2> /dev/null || :)"
    [ "$got" = "$1|$2|$3|$4" ] || { echo "$name: $got" >&2; exit 1; }
}
old='xxxEXFAT   old' new='xxxEXFAT   new' blank='................'
boot 'first boot' new "$blank"; expect mounted 'mkfs with formatting' "$new" ready
again 'second boot'; expect mounted 'mkfs with formatting' "$new" ready
boot 'new system over an old volume' new "$old"; expect mounted '' "$old" ready
boot 'new system that keeps the files' keep "$old"; expect mounted '' "$old" ready
boot 'the same, a damaged volume' keep xxxEXFAX; expect refused '' xxxEXFAX keep
boot 'restored system partition' - "$old"; expect mounted '' "$old" ready
boot 'restored system partition, no volume' - "$blank"; expect refused '' "$blank" ''
boot 'unreadable record' '?' "$old"; expect mounted '' "$old" ''
boot 'unreadable record, no volume' '?' "$blank"; expect refused '' "$blank" ''
boot 'unreadable partition' new unreadable; expect refused '' '' new
boot 'short partition' new abc; expect refused '' abc new
boot 'damaged volume' ready "$blank"; expect refused '' "$blank" ready
boot 'damaged old volume' new 'xxxEXFAT   half'; expect refused '' 'xxxEXFAT   half' new
setup new "$blank"; : > "$NKOS/cut"
again 'power cut while formatting'; expect refused 'mkfs with formatting' 'xxxEXFAT   half' formatting
rm "$NKOS/cut"
again 'after the power cut'; expect mounted "$(printf 'mkfs with formatting\nmkfs with formatting')" "$new" ready
setup new "$old"; mkdir "$NKOS/data-state.new"
again 'old volume, the record cannot be written'; expect mounted '' "$old" new
setup formatting "$blank"; mkdir "$NKOS/data-state.new"
again 'formatted, the record cannot be written'; expect refused 'mkfs with formatting' "$new" formatting
rmdir "$NKOS/data-state.new"
again 'and the next boot, of a volume nobody could write to'
expect mounted "$(printf 'mkfs with formatting\nmkfs with formatting')" "$new" ready
echo "$new, a file" > "$NKOS/p18"
again 'and the one after it'; expect mounted "$(printf 'mkfs with formatting\nmkfs with formatting')" "$new, a file" ready

# SECTORS MIB END: a disk of that size, what the image says ("-" is nothing) and where the data partition starts
split_at() {
    setup new "$blank"
    [ "$2" = - ] || echo "$2" > "$NKOS/system-mib"
    # shellcheck disable=SC1091,SC2034
    got=$(. "$here/rootfs/etc/init.d/nkos-data"
        nkos=$NKOS data=$NKOS/p18
        cat() { case $1 in */start) echo 568832 ;; */size) echo "$sectors" ;; *) command cat "$@" ;; esac; }
        resizepart() { echo "$3"; }
        addpart() { echo "$3 $4"; }
        sectors=$1 && split | tr '\n' ' ')
    [ "$got" = "$(($3 - 568832)) $3 $(($1 - $3)) " ] || { echo "split $1 $2: $got" >&2; exit 1; }
}
split_at 30535680 - 4759552  # 16 GB eMMC
split_at 61071360 - 8953856  # 32 GB eMMC
split_at 1855469 576 1744896 # 1 GB card
split_at 61071360 576 1744896
echo 'data partition: ok'
