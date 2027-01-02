#!/bin/sh
# The Linux agent against a made-up /sys and /proc (and a df and an ip of
# the test's own): what it names the parts and readings, how it converts the
# kernel's units, what it says the computer is, and that the report is the
# JSON the NanoKVM reads. Run from anywhere: sh test.sh [SHELL].
set -eu
here=$(cd "$(dirname "$0")" && pwd)
shell=${1:-sh}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
sys=$tmp/sys
proc=$tmp/proc
mkdir -p "$sys/class/hwmon/hwmon0" "$sys/class/hwmon/hwmon1/device" "$sys/class/hwmon/hwmon2" \
    "$sys/class/hwmon/hwmon3/device" "$sys/class/tty" "$sys/class/net" "$proc/sys/kernel"
put() { printf '%s\n' "$2" > "$1"; }
put "$sys/class/hwmon/hwmon0/name" k10temp
put "$sys/class/hwmon/hwmon0/temp1_input" 45123
put "$sys/class/hwmon/hwmon0/temp1_label" Tctl
put "$sys/class/hwmon/hwmon1/name" nvme
put "$sys/class/hwmon/hwmon1/device/model" 'Fast "Disk" 1TB                '
put "$sys/class/hwmon/hwmon1/temp1_input" 38850
put "$sys/class/hwmon/hwmon1/temp1_label" Composite
put "$sys/class/hwmon/hwmon2/name" it8686
put "$sys/class/hwmon/hwmon2/fan1_input" 912
put "$sys/class/hwmon/hwmon2/in0_input" 1234
put "$sys/class/hwmon/hwmon2/in0_label" Vcore
put "$sys/class/hwmon/hwmon2/pwm1" 128
put "$sys/class/hwmon/hwmon2/temp2_input" -5500
put "$sys/class/hwmon/hwmon2/temp4_input" -55000
put "$sys/class/hwmon/hwmon2/power1_input" 65250000
put "$sys/class/hwmon/hwmon2/temp3_input" broken
# A second drive of the same model is told apart.
put "$sys/class/hwmon/hwmon3/name" nvme
put "$sys/class/hwmon/hwmon3/device/model" 'Fast "Disk" 1TB                '
put "$sys/class/hwmon/hwmon3/temp1_input" 40000
printf 'cpu  100 0 100 800 0 0 0 0 0 0\ncpu0 50 0 50 100 0 0 0 0 0 0\nintr 1\n' > "$proc/stat"
put "$proc/cpuinfo" 'model name	: Test CPU 9000'
printf 'MemTotal:       8388608 kB\nMemFree:        1000000 kB\nMemAvailable:   2097152 kB\nSwapCached:   0 kB\nSwapTotal:      4194304 kB\nSwapFree:       3145728 kB\n' > "$proc/meminfo"
put "$proc/sys/kernel/osrelease" 6.1.0-test
put "$proc/loadavg" '0.52 1.07 12.50 2/345 6789'
put "$proc/uptime" '3567600.07 100.00'
# The computer: a branded system on a board of another name, two cores of
# two threads each, a battery (and a mouse's, which is not the computer's).
mkdir -p "$sys/class/dmi/id" "$sys/class/power_supply/BAT0" "$sys/class/power_supply/hidpp_battery_0"
put "$sys/class/dmi/id/sys_vendor" 'Supermicro'
put "$sys/class/dmi/id/product_name" 'Super Server'
put "$sys/class/dmi/id/board_vendor" 'Supermicro'
put "$sys/class/dmi/id/board_name" 'X13SAE-F'
put "$sys/class/dmi/id/product_serial" 'To Be Filled By O.E.M.'
put "$sys/class/dmi/id/bios_version" '3.1'
put "$sys/class/dmi/id/bios_date" '03/12/2026'
for n in 0 1 2 3; do
    mkdir -p "$sys/devices/system/cpu/cpu$n/topology" "$sys/devices/system/cpu/cpu$n/cpufreq"
    put "$sys/devices/system/cpu/cpu$n/topology/core_cpus_list" "$((n % 2)),$((n % 2 + 2))"
    put "$sys/devices/system/cpu/cpu$n/cpufreq/scaling_cur_freq" $((2000000 + n * 400000))
done
mkdir -p "$sys/devices/system/cpu/cpufreq" "$sys/devices/system/cpu/cpuidle"
put "$sys/class/power_supply/BAT0/type" Battery
put "$sys/class/power_supply/BAT0/capacity" 87
put "$sys/class/power_supply/BAT0/model_name" 'DELL 1VX1H'
put "$sys/class/power_supply/hidpp_battery_0/type" Battery
put "$sys/class/power_supply/hidpp_battery_0/scope" Device
put "$sys/class/power_supply/hidpp_battery_0/capacity" 50
# Disks: the root, a second mount of its disk, a network share, an image.
{
    echo '/dev/nvme0n1p2 / ext4 rw,relatime 0 0'
    echo 'proc /proc proc rw 0 0'
    echo '/dev/nvme0n1p1 /boot/efi vfat rw 0 0'
    echo '/dev/nvme0n1p2 /mnt/again ext4 rw 0 0'
    echo '/dev/mapper/vg-data /srv/data xfs rw 0 0'
    echo 'nas:/export /mnt/nas nfs4 rw 0 0'
    echo '/dev/loop3 /snap/core/1 squashfs ro 0 0'
    echo 'tank/home /home zfs rw 0 0'
} > "$proc/mounts"
# Network: an adapter of the computer, the NanoKVM's own, a bridge.
for n in eno1 eno2 usb0 docker0 veth1 br0 wg0 tun0; do mkdir -p "$sys/class/net/$n/statistics"; done
mkdir "$sys/class/net/eno1/device" "$sys/class/net/eno2/device" "$sys/class/net/usb0/device"
# A bridge over a hardware adapter is the computer's network; a bridge over a
# container's pair, a VPN's adapter and a tunnel are not.
mkdir "$sys/class/net/br0/lower_eno2" "$sys/class/net/docker0/lower_veth1"
put "$sys/class/net/eno1/address" 3c:ec:ef:00:00:01
put "$sys/class/net/usb0/address" 48:da:35:6d:01:02
put "$sys/class/net/docker0/address" 02:42:00:00:00:01
put "$sys/class/net/eno1/statistics/rx_bytes" 1000000
put "$sys/class/net/eno1/statistics/tx_bytes" 500000
mkdir "$tmp/bin"
{
    echo '#!/bin/sh'
    echo '[ "$*" = "-P -k -- / /srv/data" ] || { echo "df $*" >&2; exit 1; }'
    echo "echo 'Filesystem     1024-blocks      Used Available Capacity Mounted on'"
    echo "echo '/dev/nvme0n1p2   104857600  26214400  78643200      25% /'"
    echo "echo '/dev/mapper/vg-data 2097152000 1572864000 524288000 75% /srv/data'"
} > "$tmp/bin/df"
{
    echo '#!/bin/sh'
    echo '[ "$*" = "-o addr show scope global" ] || exit 1'
    echo "echo '2: eno1    inet 192.168.10.31/24 brd 192.168.10.255 scope global dynamic eno1\\       valid_lft 100sec'"
    echo "echo '2: eno1    inet6 fd00::31/64 scope global \\       valid_lft forever preferred_lft forever'"
    echo "echo '3: usb0    inet 10.1.2.100/24 brd 10.1.2.255 scope global usb0\\       valid_lft forever'"
    echo "echo '4: docker0    inet 172.17.0.1/16 brd 172.17.255.255 scope global docker0\\       valid_lft forever'"
    echo "echo '5: wg0    inet 10.8.0.4 peer 10.8.0.1/32 scope global wg0\\       valid_lft forever'"
    echo "echo '6: tun0    inet 10.9.0.2/24 scope global tun0\\       valid_lft forever'"
    echo "echo '7: br0    inet 192.168.20.5/24 brd 192.168.20.255 scope global br0\\       valid_lft forever'"
} > "$tmp/bin/ip"
chmod +x "$tmp/bin/df" "$tmp/bin/ip"

# shellcheck disable=SC2086 # the shell may be two words (busybox ash)
# (by path: a busybox shell would run its own df and ip before those of PATH)
export NANOKVM_SENSORS_DF="$tmp/bin/df" NANOKVM_SENSORS_IP="$tmp/bin/ip"
out=$(NANOKVM_SENSORS_SYS=$sys NANOKVM_SENSORS_PROC=$proc $shell "$here/nanokvm-sensors.sh" --once)
fail=0
want() {
    case "$out" in
        *"$1"*) ;;
        *) echo "missing: $1" >&2; fail=1 ;;
    esac
}
want '"agent":"nanokvm-sensors/'
want '{"hw":"Test CPU 9000 (k10temp)","type":"cpu","name":"Tctl","kind":"temperature","value":45.123}'
want '{"hw":"Fast \"Disk\" 1TB (nvme)","type":"storage","name":"Composite","kind":"temperature","value":38.850}'
want '{"hw":"Fast \"Disk\" 1TB (nvme) 3","type":"storage","name":"Temperature 1","kind":"temperature","value":40.000}'
want '{"hw":"it8686","type":"motherboard","name":"Fan 1","kind":"fan","value":912}'
want '"name":"Vcore","kind":"voltage","value":1.234}'
want '"name":"Fan control 1","kind":"control","value":50}'
want '"name":"Temperature 2","kind":"temperature","value":-5.500}'
want '"name":"Power 1","kind":"power","value":65.250}'
want '"name":"Memory used","kind":"load","value":75}'
want '"name":"Memory available","kind":"data","value":2.000}'
want '"name":"Swap used","kind":"load","value":25}'
want '"name":"Swap used","kind":"data","value":1.000}'
want '{"hw":"Test CPU 9000","type":"cpu","name":"Processor frequency","kind":"clock","value":2600}'
want '"name":"Load average, 1 min","kind":"factor","value":0.52}'
want '"name":"Load average, 15 min","kind":"factor","value":12.50}'
want '{"hw":"DELL 1VX1H (BAT0)","type":"battery","name":"Charge Level","kind":"level","value":87}'
want '{"hw":"/ (nvme0n1p2)","type":"storage","name":"Used Space","kind":"load","value":25.0}'
want '{"hw":"/ (nvme0n1p2)","type":"storage","name":"Free Space","kind":"data","value":75.000}'
want '{"hw":"/srv/data (vg-data)","type":"storage","name":"Total Space","kind":"data","value":2000.000}'
# What the computer is: the placeholder of a serial number is not one; the
# NanoKVM's own network, a container bridge's, a VPN's and a tunnel's are not
# the computer's addresses, a bridge's over a hardware adapter is.
want '"system":{"vendor":"Supermicro","model":"Super Server","board":"Supermicro X13SAE-F","bios":"3.1 (03/12/2026)","cpu":"Test CPU 9000","arch":"'
want '"cores":2,"threads":4,"memory":8589934592,"uptime":3567600,"addresses":["192.168.10.31","fd00::31","192.168.20.5"]}'
case "$out" in *hidpp*) echo "a mouse's battery got into the report" >&2; fail=1 ;; esac
case "$out" in *'/mnt/'*|*'/boot/efi'*|*'/home'*|*squashfs*) echo "a mount that is not a disk of the computer got into the report" >&2; fail=1 ;; esac
case "$out" in *'"serial"'*|*10.1.2.100*|*172.17.0.1*) echo "a placeholder or a foreign address got into the description" >&2; fail=1 ;; esac
case "$out" in *broken*|*'Temperature 3'*) echo "an unreadable value got into the report" >&2; fail=1 ;; esac
case "$out" in *'Temperature 4'*) echo "an unconnected temperature input got into the report" >&2; fail=1 ;; esac
if command -v python3 > /dev/null 2>&1; then
    printf '%s' "$out" | python3 -c 'import json, sys; r = json.load(sys.stdin); assert r["v"] == 1 and len(r["sensors"]) >= 10, r' ||
        { echo "the report is not the JSON expected" >&2; fail=1; }
fi
# The running agent: its second report has the processor's load since the
# first (half of the 200 ticks between them were idle; of the first
# processor's, a quarter) and the network's traffic of the two seconds
# between them. A curl of the test's own takes the reports.
cat > "$tmp/bin/curl" <<EOF
#!/bin/sh
cat >> "$tmp/posted"
printf '\n204'
EOF
chmod +x "$tmp/bin/curl"
: > "$tmp/posted"
# shellcheck disable=SC2086
PATH="$tmp/bin:$PATH" NANOKVM_SENSORS_SYS=$sys NANOKVM_SENSORS_PROC=$proc $shell "$here/nanokvm-sensors.sh" run \
    --network http://127.0.0.1:9 --interval 1 > /dev/null 2>&1 &
agent=$!
tries=0
while [ "$(wc -l < "$tmp/posted")" -lt 1 ] && [ "$tries" -lt 50 ]; do sleep 0.1; tries=$((tries + 1)); done
printf 'cpu  150 0 150 900 0 0 0 0 0 0\ncpu0 90 0 85 125 0 0 0 0 0 0\nintr 1\n' > "$proc/stat"
put "$proc/uptime" '3567602.07 100.00'
put "$sys/class/net/eno1/statistics/rx_bytes" 1300000
put "$sys/class/net/eno1/statistics/tx_bytes" 520000
while [ "$(wc -l < "$tmp/posted")" -lt 2 ] && [ "$tries" -lt 100 ]; do sleep 0.1; tries=$((tries + 1)); done
kill "$agent" 2>/dev/null
wait "$agent" 2>/dev/null || true
second=$(sed -n 2p "$tmp/posted")
for part in '"name":"Processor load","kind":"load","value":50.0}' \
    '{"hw":"Test CPU 9000","type":"cpu","name":"CPU Core #1","kind":"load","value":75.0}' \
    '{"hw":"eno1","type":"network","name":"Download Speed","kind":"throughput","value":150000}' \
    '{"hw":"eno1","type":"network","name":"Upload Speed","kind":"throughput","value":10000}' \
    '"uptime":3567602,'; do
    case "$second" in
        *"$part"*) ;;
        *) echo "the running agent's second report has no $part" >&2; fail=1 ;;
    esac
done
case "$second" in *usb0*|*docker0*) echo "an adapter that is not the computer's got into the report" >&2; fail=1 ;; esac
# The computer's log, while the NanoKVM's answers ask for it: a journalctl of
# the test's own has as many entries as the file "entries" says, and the
# NanoKVM goes on after the last entry it got. A day's newest 500 come first,
# 200 in a request; of too much at once the oldest are only counted.
cat > "$tmp/bin/journalctl" <<EOF
#!/bin/sh
after=0
last=
for arg in "\$@"; do
    case "\$arg" in
        --after-cursor=*) after=\${arg##*;i=} ;;
        1) last=1 ;;
    esac
done
n=\$(cat "$tmp/entries")
[ -n "\$last" ] && after=\$((n - 1))
awk -v i="\$after" -v n="\$n" 'BEGIN { while (++i <= n) printf "{\"__CURSOR\":\"s=ab;i=%d\",\"MESSAGE\":\"entry \\\\n %d\"}\\n", i, i }'
EOF
cat > "$tmp/bin/curl" <<EOF
#!/bin/sh
for url in "\$@"; do :; done
body=\$(cat)
case "\$url" in
    */api/host-logs)
        cursor=\$(printf '%s\n' "\$body" | sed -n '\$s/.*"\(s=ab;i=[0-9]*\)".*/\1/p')
        printf '%s %s %s\n' "\$(printf '%s\n' "\$body" | sed -n '1s/"cursor":"[^"]*",//p')" \
            "\$(printf '%s\n' "\$body" | grep -c MESSAGE)" "\$cursor" >> "$tmp/logged"
        printf '%s' "\$cursor" > "$tmp/cursor"
        ;;
esac
[ -e "$tmp/stop" ] && { printf '\n204'; exit; }
printf 'logs 4 %s\n\n200' "\$(cat "$tmp/cursor")"
EOF
chmod +x "$tmp/bin/journalctl"
echo 700 > "$tmp/entries"
: > "$tmp/cursor"
: > "$tmp/logged"
logged() {
    tries=0
    while [ "$(wc -l < "$tmp/logged")" -lt "$1" ] && [ "$tries" -lt 150 ]; do sleep 0.1; tries=$((tries + 1)); done
}
# shellcheck disable=SC2086
PATH="$tmp/bin:$PATH" NANOKVM_SENSORS_SYS=$sys NANOKVM_SENSORS_PROC=$proc $shell "$here/nanokvm-sensors.sh" run \
    --network http://127.0.0.1:9 --interval 1 > /dev/null 2>&1 &
agent=$!
logged 3
echo 4000 > "$tmp/entries"
logged 7
: > "$tmp/stop"
sleep 2
echo 4001 > "$tmp/entries"
sleep 2
kill "$agent" 2>/dev/null
wait "$agent" 2>/dev/null || true
state=
[ "$(id -u)" = 0 ] || state=limited
cat > "$tmp/expected" <<EOF
{"after":"","state":"$state","skipped":0} 200 s=ab;i=400
{"after":"s=ab;i=400","state":"$state","skipped":0} 200 s=ab;i=600
{"after":"s=ab;i=600","state":"$state","skipped":0} 100 s=ab;i=700
{"after":"s=ab;i=700","state":"$state","skipped":0} 200 s=ab;i=900
{"after":"s=ab;i=900","state":"$state","skipped":2600} 200 s=ab;i=3700
{"after":"s=ab;i=3700","state":"$state","skipped":0} 200 s=ab;i=3900
{"after":"s=ab;i=3900","state":"$state","skipped":0} 100 s=ab;i=4000
EOF
diff "$tmp/expected" "$tmp/logged" >&2 || { echo "the computer's log was not sent as expected" >&2; fail=1; }
# The agents share the add-on's version.
version=$(sed -n 's/^VERSION=//p' "$here/nanokvm-sensors.sh")
grep -q "\"version\": \"$version\"" "$here/../addon.json" || { echo "VERSION=$version is not the add-on's" >&2; fail=1; }
[ "$fail" = 0 ] && echo "linux agent: ok ($shell)"
exit "$fail"
