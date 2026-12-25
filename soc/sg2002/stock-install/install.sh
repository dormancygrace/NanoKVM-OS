#!/bin/sh
# Shared local entry point for the stock offline package and the SSH bootstrap.
set -eu
PATH=/usr/sbin:/usr/bin:/sbin:/bin
export PATH
fail() { echo "NanoKVM OS installation: $*" >&2; exit 1; }
usage() {
    echo "Usage: sh install.sh BUNDLE --check|--yes [--root-mib=N|max] [--data=erase|keep] [--data-mib=N|max] [--carry=network,ssh,usb,tailscale]"
    exit 2
}
[ "$#" -ge 2 ] || usage
bundle=$(cd "$1" && pwd) || fail "bundle directory is missing"
case "$2" in --check|--yes) mode=$2 ;; *) usage ;; esac
shift 2
# Without options: the standard migration. install-stock.py --manual asks for them.
data=erase
root_mib=
data_mib=
carry=network,ssh,usb,tailscale
for option in "$@"; do
    case "$option" in
        --data=erase|--data=keep) data=${option#*=} ;;
        --root-mib=*) root_mib=${option#*=} ;;
        --data-mib=*) data_mib=${option#*=} ;;
        --carry=*) carry=${option#*=} ;;
        *) usage ;;
    esac
done
# With partition 3 in place nothing else can use the rest of the old root.
[ -n "$root_mib" ] || case "$data" in keep) root_mib=max ;; *) root_mib=768 ;; esac
sectors() {
    case "$1" in
        max) echo max ;;
        ''|*[!0-9]*|0*|????????*) return 1 ;;
        *) echo $(($1 * 2048)) ;;
    esac
}
root_sectors=$(sectors "$root_mib") || fail "invalid root size: $root_mib"
if [ "$data" = keep ]; then
    [ -z "$data_mib" ] || fail "--data=keep leaves partition 3 as it is; a size needs --data=erase"
    data_sectors=keep
else
    data_sectors=$(sectors "${data_mib:-max}") || fail "invalid data size: $data_mib"
fi
for group in $(echo "$carry" | tr , ' '); do
    case "$group" in network|ssh|usb|tailscale) ;; *) fail "unknown settings group: $group" ;; esac
done
carries() { case ",$carry," in *",$1,"*) return 0 ;; esac; return 1; }
[ "$(id -u)" = 0 ] || fail "run as root"
[ "$(uname -m)" = riscv64 ] || fail "only SG2002 NanoKVM Cube/Lite/PCIe is supported"
[ ! -e /etc/alpine-release ] || fail "NanoKVM OS is already installed; use package updates"
[ -f /etc/kvm/hw ] && [ -f /kvmapp/version ] || fail "stock NanoKVM identity is missing"
case "$(cat /etc/kvm/hw)" in alpha|beta|pcie) ;; *) fail "unsupported stock board" ;; esac
# Older stock updaters never start this package's S95nanokvm.
stock_version=$(cat /kvmapp/version)
stock_version=${stock_version#v}
awk -v v="$stock_version" 'BEGIN { n = split(v, p, ".")
    exit !(v ~ /^[0-9]+\.[0-9]+\.[0-9]+$/ && n == 3 && (p[1] > 2 || (p[1] == 2 && (p[2] > 5 || (p[2] == 5 && p[3] >= 1))))) }' ||
    fail "stock 2.5.1 or newer is required (found ${stock_version:-unknown}); update the stock application first"
[ -r /proc/device-tree/compatible ] || fail "device tree is unavailable"
# The stock SG2002 SDK exposes the CV181x family name here. Board/application
# identity above and the card-layout checks below still restrict the target.
tr '\000' '\n' </proc/device-tree/compatible | grep -Eq '^(cvitek,cv181x|sophgo,sg2002|sophgo,cv181x|sipeed,licheerv-nano)$' ||
    fail "not an SG2002 device tree"
for cmd in sha256sum awk tar df sync cmp find mount umount; do
    command -v "$cmd" >/dev/null || fail "required command is missing: $cmd"
done
# Verify before executing any payload program. This manifest travels inside the
# offline package, whose download is checked against the release SHA256SUMS.
for name in stock-layout recovery.sd boot.img.gz alpine-rootfs.tar.gz rootfs-kib target-version install.sh offline-run.sh \
    stock-oled oled-wide-prepare.bin oled-wide-restart.bin oled-narrow-prepare.bin oled-narrow-restart.bin; do
    [ -f "$bundle/$name" ] && [ ! -L "$bundle/$name" ] || fail "missing regular payload: $name"
    expected=$(awk -v wanted="$name" '$2==wanted && NF==2 {n++; hash=$1} END {if(n==1) print hash; else exit 1}' "$bundle/SHA256SUMS") ||
        fail "missing or duplicate checksum: $name"
    case "$expected" in *[!0-9a-f]*|'') fail "invalid checksum: $name" ;; esac
    [ "${#expected}" = 64 ] || fail "invalid checksum: $name"
    actual=$(sha256sum "$bundle/$name") || fail "cannot read payload: $name"
    [ "${actual%% *}" = "$expected" ] || fail "damaged installation bundle: $name"
done
mounted() {
    awk -v d="$1" -v p="$2" -v t="$3" -v mode="${4:-rw}" '
        $1==d && $2==p && $3==t && index("," $4 ",", "," mode ",") { found=1 }
        END { exit !found }' /proc/mounts
}
mounted /dev/mmcblk0p1 /boot vfat || fail "/boot must be the writable FAT partition 1"
data_readonly=0
if ! mounted /dev/mmcblk0p3 /data exfat; then
    mounted /dev/mmcblk0p3 /data exfat ro || fail "/dev/mmcblk0p3 must be mounted as exFAT at /data. Check the mount. If Ventoy or another format replaced exFAT, back up its files, eject and detach the USB disk, unmount any filesystems on partition 3, then reformat only partition 3 as exFAT and mount it at /data before retrying."
    data_readonly=1
fi
awk '$2=="/" && $3=="ext4" && ($1=="/dev/mmcblk0p2" || $1=="/dev/root") {found=1} END {exit !found}' /proc/mounts ||
    fail "the running root must be stock ext4 on partition 2"
case " $(cat /proc/cmdline) " in *' root=/dev/mmcblk0p2 '*) ;; *) fail "root boot device is not mmcblk0p2" ;; esac
# A mounted ISO or a raw data LUN can still be written by the USB host. Stock
# shares partition 3 itself by default; that disk is detached below, before
# staging writes there. Ask the operator to detach anything else; do not
# silently drop USB networking used for SSH.
data_luns=
for file in /sys/kernel/config/usb_gadget/*/functions/mass_storage.*/lun.*/file; do
    [ -e "$file" ] || continue
    medium=$(cat "$file") || fail "cannot inspect USB virtual media"
    case "$medium" in
        '') ;;
        /dev/mmcblk0p3)
            data_luns="$data_luns $file"
            ;;
        *) fail "detach every USB virtual disk/image before installation" ;;
    esac
done
# Stock keeps /data read-only while exporting the raw partition, including
# read-only shares attached from the stock UI.
# Do not override an unexplained read-only mount (for example, a filesystem error).
[ "$data_readonly" = 0 ] || [ -n "$data_luns" ] ||
    fail "/data is read-only without a USB data disk; check its filesystem first"
plan=$("$bundle/stock-layout" plan /dev/mmcblk0 "$root_sectors" "$data_sectors") || fail "unsupported SD layout"
# Only the compiled helper emits these eleven decimal integers, never shell code.
# shellcheck disable=SC2086 # split into its values
set -- $plan
[ "$#" = 11 ] || fail "invalid layout plan"
for part in 1 2 3; do
    [ "$(cat /sys/class/block/mmcblk0p$part/start)" = "$1" ] &&
    [ "$(cat /sys/class/block/mmcblk0p$part/size)" = "$2" ] || fail "kernel and MBR partition geometry differ"
    shift 2
done
# From here on in sectors, also for "max".
root_sectors=$3
data_start=$4
data_sectors=$5
root_kib=$(cat "$bundle/rootfs-kib")
case "$root_kib" in ''|*[!0-9]*) fail "invalid root size" ;; esac
[ "$(( $3 / 2 ))" -ge "$((root_kib + 131072))" ] || fail "new root lacks 128 MiB of free headroom"
free_kib() { df -Pk "$1" | awk 'NR==2 {print $4}'; }
[ -f /boot/boot.sd ] && [ ! -L /boot/boot.sd ] || fail "stock boot image is missing"
# Recovery goes beside the stock boot image where there is room. The stock
# 16 MiB boot partition of a Cube has none: there the stock image, saved and
# compared on partition 3 first, is removed before recovery is written.
need_boot=$(( ($(wc -c <"$bundle/recovery.sd") + 1023) / 1024 + 1024 ))
stock_boot_kib=$(( ($(wc -c </boot/boot.sd) + 1023) / 1024 ))
replace_boot=0
if [ "$(free_kib /boot)" -lt "$need_boot" ]; then
    [ "$(( $(free_kib /boot) + stock_boot_kib ))" -ge "$need_boot" ] ||
        fail "/boot lacks space for recovery (need $need_boot KiB)"
    replace_boot=1
fi
need_data=$(( $(du -sk "$bundle" | awk '{print $1}') + ($(wc -c </boot/boot.sd) + 1023) / 1024 + 8192 ))
[ "$(free_kib /data)" -ge "$need_data" ] || fail "/data needs $need_data KiB free"
[ ! -e /boot/dbg.sd ] || fail "remove the existing debug boot override first"
stage=/data/.nanokvm-stock-install
[ ! -e "$stage" ] || fail "$stage already exists; inspect its status before starting another migration"
# Refuse an unsupported state before detaching the USB disk or creating
# the staging directory, which would prevent a retry. Recheck at copy time.
ts_state=/var/lib/tailscale/tailscaled.state
check_tailscale_state() {
    [ -f "$ts_state" ] && [ ! -L "$ts_state" ] && [ "$(wc -c <"$ts_state")" -le 1048576 ] ||
        fail "cannot carry over $ts_state; move it aside to migrate without Tailscale"
}
has_tailscale() { carries tailscale && { [ -e "$ts_state" ] || [ -L "$ts_state" ]; }; }
if has_tailscale; then check_tailscale_state; fi
echo "Ready: build a 64 MiB boot and $(( $3 / 2048 )) MiB root inside old partition 2."
# Space no partition uses is shown too, except what the old boot leaves.
row() { printf '  %-9s %11s %8s MiB\n' "$1" "$2" "$(( $3 / 2048 ))"; }
unused() { [ "$2" -lt 2048 ] || row unused "$1" "$2"; }
echo "New partitions:   sector     size"
row "1 boot" "$1" 131072
row "2 system" "$2" "$3"
unused "$(( $2 + $3 ))" "$(( data_start - $2 - $3 ))"
row "3 /data" "$data_start" "$data_sectors"
unused "$(( data_start + data_sectors ))" "$(( $(cat /sys/class/block/mmcblk0/size) - data_start - data_sectors ))"
[ "$(( data_start % 8192 ))" = 0 ] ||
    echo "Partition 3 does not start on a 4 MiB boundary. It cannot be moved with its files; only erasing it aligns it."
if [ "$data" = keep ]; then
    echo "Partition 3 (/data) and its files stay in place. Copy anything irreplaceable off first all the same."
else
    echo "ALL FILES ON PARTITION 3 (/data) WILL BE ERASED: the new system recreates it after the root. Copy them off first."
fi
echo "The stock OS and installed applications will be replaced. Settings carried over: ${carry:-none}."
carries network || echo "Network settings start fresh: Ethernet with DHCP, no Wi-Fi, possibly another MAC and IP address."
carries ssh || echo "SSH starts turned off, with new host keys. Turn it on in the web interface."
echo "The web login becomes admin/admin and requires a new password. Keep power connected."
[ -z "$data_luns" ] || echo "Partition 3, shared as a USB disk, will be detached from the USB host."
[ "$mode" = --yes ] || exit 0
mkdir /run/nanokvm-stock-install.lock || fail "another installation is running"
# The OLED shows the preparation (stock-oled, gen-stock-oled.py) while the
# stock kvm_system, which draws it, is stopped. The screen never stops the
# installation.
case "$(cat /etc/kvm/hw)" in pcie) panel=narrow ;; *) panel=wide ;; esac
oled() { "$bundle/stock-oled" "$(cat /etc/kvm/hw)" "$bundle/oled-$panel-$1.bin" >/dev/null 2>&1 || true; }
screen_owner=$(pidof kvm_system 2>/dev/null) || screen_owner=
# kvm_system redraws only what changed in its own state, so after a failure
# it would leave Preparing up: stock's services restart for a full screen.
# Resumed first, it can take the INT of that stop.
resume_screen() {
    [ -n "$screen_owner" ] || return 0
    # shellcheck disable=SC2086 # pidof may list several PIDs
    kill -CONT $screen_owner 2>/dev/null || true
    screen_owner=
    [ ! -x /kvmapp/system/init.d/S95nanokvm ] || /kvmapp/system/init.d/S95nanokvm restart >/dev/null 2>&1 || true
}
trap 'resume_screen; rmdir /run/nanokvm-stock-install.lock 2>/dev/null || true' EXIT
# Ends a signalled installer through the EXIT trap too (a signal ignored
# when it started, as under nohup, stays ignored).
trap 'exit 1' HUP INT TERM
# shellcheck disable=SC2086 # pidof may list several PIDs
[ -z "$screen_owner" ] || kill -STOP $screen_owner 2>/dev/null || true
oled prepare
for file in $data_luns; do
    # An empty name ejects the medium; a host that locked it refuses.
    echo >"$file" 2>/dev/null && [ -z "$(cat "$file")" ] ||
        fail "the USB host keeps partition 3 in use; eject the NanoKVM disk on the host and try again"
    echo "Detached the USB disk ${file%/file}."
done
if [ -n "$data_luns" ]; then
    # The host may have changed exFAT metadata. A fresh mount drops the stale
    # view; remount,rw alone would retain it. Eject every data LUN first, while
    # leaving HID and USB networking connected.
    umount /data || fail "cannot release /data; the USB disk is already detached. Close files there, then reboot stock and retry"
    mount -t exfat -o rw,nosuid,nodev,noexec /dev/mmcblk0p3 /data ||
        fail "cannot mount /data writable after ejecting the USB disk"
fi
mounted /dev/mmcblk0p3 /data exfat || fail "/data is not writable after ejecting the USB disk"
# Recheck against the freshly mounted volume before creating any transaction.
[ "$(free_kib /data)" -ge "$need_data" ] || fail "/data needs $need_data KiB free"
[ ! -e "$stage" ] || fail "$stage already exists; inspect its status before starting another migration"
mkdir "$stage" || fail "cannot create staging directory"
# Keep failed preparation available for diagnosis; only this fixed directory is
# owned by the installer. Never erase somebody else's directory on a retry.
printf 'preparing\n' >"$stage/status"
for name in boot.img.gz alpine-rootfs.tar.gz recovery.sd; do
    cp "$bundle/$name" "$stage/$name" || fail "cannot stage $name"
    cmp "$bundle/$name" "$stage/$name" || fail "staged $name differs"
done
"$bundle/stock-layout" save /dev/mmcblk0 >"$stage/mbr.old" || fail "cannot save partition table"
cp /boot/boot.sd "$stage/stock-boot.sd" || fail "cannot retain stock boot for pre-format abort"
# Construct a small, explicit access-settings archive. Do not import stock app
# databases, executables, service configuration or arbitrary symlink targets.
umask 077
settings=$(mktemp -d /tmp/nanokvm-settings.XXXXXX)
trap 'rm -f "$settings.paths" "$settings.tailscale"; rm -rf "$settings"; resume_screen; rmdir /run/nanokvm-stock-install.lock 2>/dev/null || true' EXIT
paths=
! carries network || paths='etc/hostname etc/kvm/wifi.ssid etc/kvm/wifi.pass
boot/eth.nodhcp boot/wifi.nodhcp boot/wifi.ssid boot/wifi.pass boot/hostname boot/hostname.prefix boot/hostname.suffix
boot/eth.mac boot/eth.disabled boot/resolv.conf'
! carries ssh || paths="$paths root/.ssh/authorized_keys"
! carries usb || paths="$paths"' boot/usb.dev boot/usb.disk0
boot/usb.disk0.ro boot/usb.userdisk boot/usb.rndis0 boot/usb.ncm boot/usb.acm
boot/usb.audio boot/usb.printer boot/disable_hid boot/usb.disable_keyboard boot/usb.disable_relative boot/usb.disable_absolute
boot/usb.vid boot/usb.pid boot/usb.manufacturer boot/usb.product boot/usb.storage.vendor
boot/usb.storage.image boot/usb.storage.setup boot/usb.storage.user boot/usb.serialnumber boot/usb.notwakeup
boot/usb.internet boot/usb.host_access boot/rndis.nodhcpd boot/rndis.ipv4_prefix'
for path in $paths; do
    [ ! -L "/$path" ] || fail "settings symlink is unsupported: $path"
    [ -e "/$path" ] || continue
    [ -f "/$path" ] && [ "$(wc -c <"/$path")" -le 65536 ] || fail "invalid settings file: $path"
    mkdir -p "$settings/${path%/*}"
    cp -p "/$path" "$settings/$path"
done
for key in /etc/ssh/ssh_host_*; do
    carries ssh && [ -e "$key" ] || continue
    case "${key##*/}" in ssh_host_rsa_key|ssh_host_rsa_key.pub|ssh_host_ecdsa_key|ssh_host_ecdsa_key.pub|ssh_host_ed25519_key|ssh_host_ed25519_key.pub) ;; *) continue ;; esac
    [ -f "$key" ] && [ ! -L "$key" ] && [ "$(wc -c <"$key")" -le 65536 ] || fail "invalid SSH host key"
    mkdir -p "$settings/etc/ssh"
    cp -p "$key" "$settings/etc/ssh/"
done
# Tailscale: the node's state (its keys, login and preferences), so the device
# rejoins its tailnet as the same node. NanoKVM OS has no Tailscale until it is
# installed: when the node is connected now, the marker has the new system
# install and start it on its first boot.
if has_tailscale; then
    check_tailscale_state
    mkdir -p "$settings/var/lib/tailscale"
    cp -p "$ts_state" "$settings/var/lib/tailscale/"
    ts_backend=
    if pidof tailscaled >/dev/null 2>&1 && [ -x /usr/bin/tailscale ]; then
        # Stock BusyBox has no timeout applet: a watchdog ends a CLI that hangs.
        /usr/bin/tailscale status --json >"$settings.tailscale" 2>/dev/null &
        ts_cli=$!
        (sleep 10; kill "$ts_cli" 2>/dev/null) &
        ts_watchdog=$!
        wait "$ts_cli" || true
        kill "$ts_watchdog" 2>/dev/null || true
        ts_backend=$(sed -n 's/^[[:space:]]*"BackendState":[[:space:]]*"\([A-Za-z]*\)".*/\1/p' "$settings.tailscale" | head -n 1) || ts_backend=
        rm -f "$settings.tailscale"
    fi
    if [ "$ts_backend" = Running ]; then
        mkdir -p "$settings/etc/kvm"
        : >"$settings/etc/kvm/tailscale.restore"
    fi
fi
umask 077
# root.shadow and ssh-state are there only when SSH access is carried over.
transaction='mbr.old stock-boot.sd settings.tar options'
if carries ssh; then
    transaction="$transaction root.shadow ssh-state"
    awk -F: '$1=="root" {if (NF!=9 || ++n!=1) exit 1; print} END {if(n!=1) exit 1}' /etc/shadow >"$stage/root.shadow" || fail "cannot preserve root password"
    if [ -e /etc/kvm/ssh_stop ]; then echo off; else echo on; fi >"$stage/ssh-state"
fi
# The owner's choices, for recovery: the root size in sectors, what happens to
# partition 3, its size, and the settings groups.
printf '%s %s %s %s\n' "$root_sectors" "$data" "$data_sectors" ",$carry," >"$stage/options"
# Only the recovery's OLED progress reads the board (checked above); it is
# no part of the transaction, and without it the screen stays as it is.
cp /etc/kvm/hw "$stage/board" || true
# Stock firmware drove the ATX lines on Alpha and Beta (a Lite reports beta);
# keep ATX power control on there, as an upgrade from an earlier NanoKVM OS
# does (nanokvm.post-upgrade). A new image otherwise turns it off.
case "$(cat /etc/kvm/hw 2>/dev/null || true)" in
    alpha | beta)
        mkdir -p "$settings/etc/kvm"
        printf 'on\n' >"$settings/etc/kvm/atx"
        ;;
esac
# NanoKVM OS derives the Ethernet MAC from more of the chip UID than stock
# firmware did. Keep the address this device runs with, and its DHCP
# reservations, as the override NanoKVM OS reads. Stock firmware takes an
# empty eth.mac for none: it is not carried over.
[ -s "$settings/boot/eth.mac" ] || rm -f "$settings/boot/eth.mac"
if carries network && [ ! -e "$settings/boot/eth.mac" ]; then
    eth_mac=$(cat /sys/class/net/eth0/address 2>/dev/null || true)
    case "$eth_mac" in
        ??:??:??:??:??:??)
            mkdir -p "$settings/boot"
            printf '%s\n' "$eth_mac" >"$settings/boot/eth.mac"
            ;;
    esac
fi
# Record regular files only; tar directory entries must not replace the new
# root's /etc and /root directory permissions with staging-directory modes.
(cd "$settings" && find . -type f) >"$settings.paths"
set --
while IFS= read -r path; do set -- "$@" "$path"; done <"$settings.paths"
if [ "$#" -gt 0 ]; then
    tar --numeric-owner -cf "$stage/settings.tar" -C "$settings" "$@" || fail "cannot package settings"
else
    dd if=/dev/zero of="$stage/settings.tar" bs=1024 count=1 2>/dev/null || fail "cannot create empty settings archive"
fi
# shellcheck disable=SC2086 # the names of the files
(cd "$stage" && sha256sum $transaction >transaction.sha256)
# A single complete activation record: recovery never reads half-prepared data.
printf 'prepared\n' >"$stage/status"
sync
(cd "$stage" && sha256sum -c transaction.sha256) || fail "staged settings failed readback"
[ "$("$bundle/stock-layout" state /dev/mmcblk0 "$stage/mbr.old" "$root_sectors")" = stock ] || fail "partition table changed"
restore_boot() {
    [ "$replace_boot" = 1 ] || return 0
    rm -f /boot/.nanokvm-recovery.new
    cp "$stage/stock-boot.sd" /boot/boot.sd && sync && cmp "$stage/stock-boot.sd" /boot/boot.sd ||
        echo "NanoKVM OS installation: restore /boot/boot.sd from $stage/stock-boot.sd before rebooting" >&2
}
if [ "$replace_boot" = 1 ]; then
    cmp /boot/boot.sd "$stage/stock-boot.sd" || fail "saved stock boot image differs"
    rm -f /boot/boot.sd || fail "cannot remove the stock boot image"
    sync
fi
cp "$stage/recovery.sd" /boot/.nanokvm-recovery.new || { restore_boot; fail "cannot write recovery"; }
sync
cmp "$stage/recovery.sd" /boot/.nanokvm-recovery.new || { restore_boot; fail "recovery readback failed"; }
mv -f /boot/.nanokvm-recovery.new /boot/boot.sd || { restore_boot; fail "cannot activate recovery"; }
sync
# A stopped kvm_system ignores the INT and TERM of stock shutdown, which
# would wait 25 s for it; it also must not redraw the last screen.
# shellcheck disable=SC2086 # pidof may list several PIDs
[ -z "$screen_owner" ] || kill -KILL $screen_owner 2>/dev/null || true
screen_owner=
oled restart
echo "Recovery activated. Rebooting; installation continues without the SSH connection."
reboot
